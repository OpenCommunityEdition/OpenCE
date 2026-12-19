/* Native Metal implementation of the Xbox D3D8 CPU frontend.
 * Original XDK state, declarations, streams and instructions remain the inputs.
 * This development frontend fails on unsupported GPU operations; it never
 * silently drops a draw or substitutes scene-viewer geometry.
 */
#if defined(HALO_MACOS_NATIVE_METAL) && HALO_MACOS_NATIVE_METAL
#include "xgpu.h"
#include "../../linux/game/android_ce_texture_cache.h"
#include "../../linux/game/cache_file_formats.h"
#include "xgpu_msl.h"
#include "sdl_platform.h"
#include "../../linux/game/stats_log.h"
#include "halo_ui_pointer.h"
#include "port_config.h"
#include "metal_guest_transport.h"
#include "metal_packet_room.h"
#include "metal_vertex_fetch.h"
#include "metal_uniform_cache.h"
#include "metal_draw_state.h"
#include "metal_fixed_function.h"
#include "metal_mip_composite.h"
#include "metal_hud_mipmap.h"
#include "metal_render_scale.h"
#include "hud_hires.h"
#include "text_hires.h"
#include "metal_frame_timing.h"
#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <stdint.h>
#include <limits.h>

void d3d8_surface_initialize(D3DSurface *, D3DFORMAT, unsigned long, unsigned long);
void d3d8_surface_resize(D3DSurface *, D3DFORMAT, unsigned long, unsigned long);
_Static_assert(sizeof(DWORD) == sizeof(uint32_t), "native guest DWORD ABI");
#define SCREEN_HEIGHT 480
#define SCREEN_MAXIMUM_WIDTH 1920

/* the width the game draws, 0 until first asked, and how many pixels a
render target the size of the screen has per unit of it */
static long screen_width;
static float screen_scale[2] = { 1.0f, 1.0f };
static long ui_offset;
/* Accepted choices are committed only after a completed Present. Storage
 * scale stays fixed for every command in a frame. */
static uint32_t render_height;
static uint32_t native_storage_width, native_storage_height;
static BOOL render_settings_initialized;
static BOOL gpu_vertex_decode;
static BOOL geometry_cache_enabled, async_submit, cache_bindings;
static BOOL texture_cache_enabled, uniform_cache_enabled;
static uint32_t requested_render_height(void) {
    return !strcmp(config_string("display.resolution_scaling"), "original") ? SCREEN_HEIGHT : 0;
}
static uint32_t native_render_height(void) {
    if (!render_settings_initialized) {
        render_height=requested_render_height();
        render_settings_initialized=TRUE;
    }
    return render_height;
}
#define UI_OFFSET ((long)ui_offset)

static void screen_mode_choose(long *width, float scale[2])
{
#ifdef HALO_ANDROID
	/* display.screen_width, or 0 for the display's shape, which the app
	passes (port/android/host/host_main.c) */
	const char *display = getenv("HALO_DISPLAY_WIDTH");

	*width = config_integer("display.screen_width");
	if (*width <= 0)
		*width = display ? atol(display) : 640;
	if (*width < 640)
		*width = 640;
	if (*width > 1600)
		*width = 1600;
	*width &= ~1L;
	uint32_t height=native_render_height();
	/* Native backing is not knowable until SDL has created and synchronized
	   its window. This early selection chooses logical game units only. */
	if (!height && native_storage_width && native_storage_height) {
		scale[0]=(float)native_storage_width/(float)*width;
		scale[1]=(float)native_storage_height/SCREEN_HEIGHT;
	} else scale[0] = scale[1] = height ? (float)height / SCREEN_HEIGHT:1.0f;
#else
	long display_width, display_height;

	*width = 640;
	scale[0] = scale[1] = 1.0f;
	if (platform_screen_mode(&display_width, &display_height) && display_width > 0 && display_height > 0)
	{
		long wanted = (SCREEN_HEIGHT * display_width + display_height / 2) / display_height;

		*width = wanted < 640 ? 640 : wanted > SCREEN_MAXIMUM_WIDTH ? SCREEN_MAXIMUM_WIDTH : wanted & ~1L;
		scale[0] = (float)display_width / (float)*width;
		scale[1] = (float)display_height / (float)SCREEN_HEIGHT;
		/* a display narrower or wider than the game can be: the picture
		keeps its shape and the display blit letterboxes it */
		if (*width != wanted && *width != (wanted & ~1L))
			scale[0] = scale[1] = scale[0] < scale[1] ? scale[0] : scale[1];
	}
#endif
}

long halo_screen_width(void)
{
	if (!screen_width)
	{
		screen_mode_choose(&screen_width, screen_scale);
		if (native_render_height())
			platform_log("screen: %ldx%d drawn at %.0fx%.0f", screen_width, SCREEN_HEIGHT,
				screen_width * screen_scale[0], SCREEN_HEIGHT * screen_scale[1]);
		else platform_log("screen: %ldx%d logical; native backing awaits the SDL drawable",
			screen_width, SCREEN_HEIGHT);
	}
	return screen_width;
}

/* The atlas rasterizes at the same physical pixels per logical line as the
 * native attachment. Fixed-height presets and native drawable mode both keep
 * the game's text layout in its original 480-line coordinates. */
float halo_screen_pixel_scale(void)
{
	(void)halo_screen_width();
	return screen_scale[1];
}

void halo_screen_ui_offset(unsigned char centered)
{
	ui_offset = centered ? (halo_screen_width() - 640) / 2 : 0;
}

void halo_screen_ui_offset_view(long view_width)
{
	long width = halo_screen_width();

	/* (a quarter's pause menu and dialogs are 320 wide: the Xbox's) */
	ui_offset = view_width > 0 && view_width < width ? (view_width > 320 ? (view_width - 320) / 2 : 0) : (width - 640) / 2;
}

long halo_screen_ui_offset_current(void)
{
	return (long)ui_offset;
}

/* ---------- state the XDK header's inline functions read and write */

DWORD D3D__RenderState[D3DRS_MAX];
DWORD D3D__TextureState[D3DTSS_MAXSTAGES][D3DTSS_MAX];
WORD *D3D__IndexData;
BYTE D3D__StateBlockDirty[1024];


#define VERTEX_SHADER_SIGNATURE 0x76736864UL
#define VERTEX_PROGRAM_SLOTS 136
#define VISIBILITY_TEST_SLOTS 4096
#define VISIBILITY_ALL_SAMPLES 1000000
struct vertex_shader_object {
    struct vertex_shader_object *next;
    unsigned long signature, id;
    DWORD *instructions;
    unsigned long instruction_count;
    struct metal_vertex_declaration declaration;
};
struct native_resource {
    BOOL external, normalized;
    unsigned char channel_order;
    struct native_resource *next;
    struct native_resource *cache_next, *hud_cache_next;
    struct native_resource *hud_override;
    struct halo_metal_ref ref;
    DWORD data, format_word, size_word;
    struct xgpu_texture_description description;
    unsigned long generation, palette_hash, hud_generation;
    long hud_asset;
    uint64_t last_rendered, text_revision;
    /* Only rendered-mip destinations allocate this bounded, per-level cache. */
    struct halo_metal_mip_composite_copy *mip_copy_cache;
    /* Validated authored metadata is immutable for this Data/Format/Size key.
       Pixel generations and palette contents are still checked on every use. */
    struct xgpu_texture_mip_layout authored_layout;
    struct xgpu_texture_volume_mip_layout authored_volume_layout;
    uint32_t format, usage, storage_width, storage_height, scale_mode;
    BOOL mip_composite, volume, hud_checked, text_atlas, authored_layout_valid, authored_uploaded;
};
struct native_program {
    struct native_program *next;
    struct native_program *cache_next;
    struct halo_metal_ref ref;
    struct vertex_shader_object *vertex;
    uint32_t packed_mask, depth_contract, alpha_border_mask, volume_border_mask, compact_vertices, cache_hash;
    struct nv2a_pixel_shader_key key;
};
struct native_device {
    D3DPRESENT_PARAMETERS presentation;
    D3DSurface back_buffer, history_buffer, depth_buffer;
    D3DSurface *render_target, *depth_stencil;
    D3DVIEWPORT8 viewport;
    D3DMATRIX transforms[D3DTS_MAX];
    D3DBaseTexture *textures[4];
    D3DPalette *palettes[4];
    D3DSHADERCONSTANTMODE shader_constant_mode;
    struct vertex_shader_object *vertex_shader, *program_slots[VERTEX_PROGRAM_SLOTS];
    struct vertex_shader_object *vertex_shader_objects;
    unsigned long program_address, next_vertex_shader_id;
    float constants[192][4], viewport_scale[4], viewport_offset[4], attributes[16][4];
    struct {DWORD data; UINT stride;} streams[16];
    UINT base_vertex_index;
    BOOL immediate_active, ready, created, visibility_test_active, fixed_function_selected;
    D3DPRIMITIVETYPE immediate_type;
    float *immediate_vertices;
    unsigned long immediate_count, immediate_capacity, frame, draws;
    uint64_t resource_serial;
    uint64_t antialias_passes;
    BOOL antialiasing_enabled;
    struct halo_metal_ref query_scratch, query_slots[VISIBILITY_TEST_SLOTS];
    UINT query_results[VISIBILITY_TEST_SLOTS];
    double query_logical_pixels_per_sample[VISIBILITY_TEST_SLOTS];
    BOOL query_pending[VISIBILITY_TEST_SLOTS];
    uint64_t query_ended[VISIBILITY_TEST_SLOTS], query_counted[VISIBILITY_TEST_SLOTS];
};
static struct native_device device;
/* Distinct cache identity; no original programmable slot is overwritten. */
static struct vertex_shader_object fixed_function_vertex;
static struct halo_metal_guest_transport transport;
static struct metal_uniform_cache uniform_cache;
static BOOL packet_group_active;
static void resource_cache_reset(void);
static uint64_t sequence;
static uint32_t next_resource_id = 1, next_program_id = 1, next_query_id = 1;
static struct native_resource *resources;
#define NATIVE_RESOURCE_BUCKETS 4096u
#define NATIVE_HUD_BUCKETS 64u
#define NATIVE_TARGET_CACHE_SLOTS 64u
static struct native_resource *resource_buckets[NATIVE_RESOURCE_BUCKETS];
static struct native_resource *hud_resource_buckets[NATIVE_HUD_BUCKETS];
static BOOL resource_index_ready;
struct native_target_cache_key {
    uint32_t data, format, size, logical_width, render_height, native_width, native_height;
};
struct native_target_cache_entry {
    struct native_target_cache_key key;
    struct native_resource *resource;
    uint32_t storage_width, storage_height, scale_mode;
};
static struct native_target_cache_entry target_cache[NATIVE_TARGET_CACHE_SLOTS];
static struct {
    uint64_t target_hits, authored_hits, layout_hits, layout_plans, lookup_calls;
} texture_cache_statistics;
/* Keep the last completed indexed frame sampled at its original resolution
 * during the first resized frame. Its replacement is copied at Present. */
static struct native_resource *history_sample_override;
static struct native_resource *text_atlas_resource;
static struct native_program *programs;
#define NATIVE_PROGRAM_BUCKETS 2048u
static struct native_program *program_buckets[NATIVE_PROGRAM_BUCKETS], *last_program;
#define NATIVE_GEOMETRY_SLOTS 2048u
#define NATIVE_GEOMETRY_BUCKETS 4096u
#define NATIVE_GEOMETRY_BYTES (64u * 1024u * 1024u)
struct native_geometry {
    struct halo_metal_ref ref;
    struct vertex_shader_object *declaration;
    const WORD *source_indices;
    struct metal_vertex_index_plan plan;
    uint32_t primitive, first, count, base, vertex_bytes, index_bytes, source_index_bytes;
    void *vertices, *indices, *original_indices;
    uint32_t next, uploaded;
    uint64_t used;
};
static struct native_geometry geometry_slots[NATIVE_GEOMETRY_SLOTS];
static uint32_t geometry_buckets[NATIVE_GEOMETRY_BUCKETS];
static size_t geometry_bytes;
static uint64_t geometry_clock;
/* Original rasterizer.h verifies floating_point_zbuffer at byte0x3c in the
   linked ILP32 global. Character access reads that object's representation. */
extern struct rasterizer_globals_definition rasterizer_globals;
static uint32_t original_float_z_value(void) {
    return ((const unsigned char *)&rasterizer_globals)[0x3c];
}
static D3DDevice *device_pointer(void) { return (D3DDevice *)&device; }
Direct3D *WINAPI Direct3DCreate8(UINT sdk_version) {
    (void)sdk_version; return (Direct3D *)1;
}
static void constants_store(unsigned long first, const void *data, unsigned long count) {
    memcpy(device.constants[first],data,count * sizeof(device.constants[0]));
}
static void native_fail(const char *operation, int status) {
    platform_log("Native Metal: %s failed (%d), frame %lu, command %u: %s",
        operation,status,device.frame,transport.reply.failed_command,
        transport.error ? transport.error : "unsupported original renderer state");
    abort();
}
static void require_status(const char *operation, int status) {
    if (status) native_fail(operation,status);
}
/* Owned packets contain complete original commands in order.
 * The soft limit bounds transient per-frame storage; one larger valid command
 * may use the existing 64MiB hard capacity and is submitted when complete. */
#define NATIVE_BATCH_SOFT_BYTES (16u * 1024u * 1024u)
static uint32_t packet_expected_end;
static uint64_t submitted_batches, submitted_commands, submitted_bytes, submit_wall_ns;
static uint64_t statistics_batches, statistics_commands, statistics_bytes, statistics_wall_ns;
static uint32_t largest_statistics_batch;
static BOOL draw_diagnostics;
static BOOL visibility_checkpoint_pending;
struct native_draw_profile {
    uint64_t draws, expansion_ns, textures_ns, state_ns, program_ns, emit_ns, submit_ns;
    uint64_t compact_draws, compact_bytes, expanded_bytes, vertex_bytes;
    uint64_t geometry_hits, geometry_uploads, geometry_upload_bytes;
    uint64_t visibility_reads, visibility_readback_ns;
    uint64_t uniform_hits, uniform_definitions, uniform_saved_bytes;
};
static struct native_draw_profile draw_profile;
enum native_flush_reason {
    NATIVE_FLUSH_SOFT_BATCH_LIMIT,
    NATIVE_FLUSH_HARD_CAPACITY,
    NATIVE_FLUSH_COMMAND_LIMIT,
    NATIVE_FLUSH_VISIBILITY_COLLECT,
    NATIVE_FLUSH_VISIBILITY_READY,
    NATIVE_FLUSH_KICK_PUSH_BUFFER,
    NATIVE_FLUSH_INSERT_CALLBACK,
    NATIVE_FLUSH_PRESENT,
    NATIVE_FLUSH_SETTINGS,
    NATIVE_FLUSH_RESIZE,
    NATIVE_FLUSH_READBACK,
    NATIVE_FLUSH_EXIT,
    NATIVE_FLUSH_REASON_COUNT
};
struct native_flush_statistics {
    uint64_t packets, commands, bytes, wall_ns;
};
static struct native_flush_statistics flush_statistics[NATIVE_FLUSH_REASON_COUNT];
static const char *native_flush_reason_name(enum native_flush_reason reason) {
    static const char *const names[NATIVE_FLUSH_REASON_COUNT]={
        "SoftBatchLimit", "HardCapacity", "CommandLimit", "VisibilityCollect", "VisibilityReady",
        "KickPushBuffer", "InsertCallback", "Present", "Settings", "Resize",
        "Readback", "Exit"
    };
    return names[reason];
}
static void native_flush_statistics_log(unsigned long first,unsigned long last) {
    for (unsigned i=0;i<NATIVE_FLUSH_REASON_COUNT;i++) {
        const struct native_flush_statistics *s=&flush_statistics[i];
        if (s->packets)
            platform_log("Native flush totals: frames %lu-%lu, reason %s, packets %llu, commands %llu, bytes %llu, submit %llu ns",
                first,last,native_flush_reason_name((enum native_flush_reason)i),
                (unsigned long long)s->packets,(unsigned long long)s->commands,
                (unsigned long long)s->bytes,(unsigned long long)s->wall_ns);
    }
    memset(flush_statistics,0,sizeof(flush_statistics));
}
static uint64_t monotonic_ns(void) {
    struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);
    return (uint64_t)t.tv_sec*UINT64_C(1000000000)+(uint64_t)t.tv_nsec;
}
/* One guest-clock record spans the original main loop. It is diagnostic only:
 * markers never submit or wait for GPU work, and no logging occurs per draw. */
static struct {
    uint64_t mark[HALO_METAL_FRAME_LOOP_END+1];
    uint64_t first_draw,d3d_begin,statistics_begin,statistics_end,d3d_end;
    unsigned long loop_frame;
    BOOL active;
} frame_phases;
void halo_metal_frame_mark(enum halo_metal_frame_mark mark) {
    if (!draw_diagnostics || mark<HALO_METAL_FRAME_LOOP_START || mark>HALO_METAL_FRAME_LOOP_END) return;
    if (mark==HALO_METAL_FRAME_LOOP_START) {
        memset(&frame_phases,0,sizeof(frame_phases));
        frame_phases.active=TRUE;frame_phases.loop_frame=device.frame;
    }
    if (!frame_phases.active) return;
    frame_phases.mark[mark]=monotonic_ns();
    if (mark!=HALO_METAL_FRAME_LOOP_END || !frame_phases.d3d_end ||
        !frame_phases.mark[HALO_METAL_FRAME_PRESENT_BEGIN] || device.frame<=frame_phases.loop_frame) return;
#define PHASE(m) ((unsigned long long)frame_phases.mark[HALO_METAL_FRAME_##m])
    platform_log("Native frame phases: frame %lu, loop-start %llu ns, update-begin %llu ns, render-begin %llu ns, game-begin %llu ns, first-draw %llu ns, game-end %llu ns, render-end %llu ns, throttle-begin %llu ns, throttle-end %llu ns, present-begin %llu ns, d3d-begin %llu ns, statistics-begin %llu ns, statistics-end %llu ns, d3d-end %llu ns, present-end %llu ns, loop-end %llu ns",
        device.frame,PHASE(LOOP_START),PHASE(UPDATE_BEGIN),PHASE(RENDER_BEGIN),PHASE(GAME_RENDER_BEGIN),
        (unsigned long long)frame_phases.first_draw,PHASE(GAME_RENDER_END),PHASE(RENDER_END),
        PHASE(THROTTLE_BEGIN),PHASE(THROTTLE_END),PHASE(PRESENT_BEGIN),
        (unsigned long long)frame_phases.d3d_begin,(unsigned long long)frame_phases.statistics_begin,
        (unsigned long long)frame_phases.statistics_end,(unsigned long long)frame_phases.d3d_end,
        PHASE(PRESENT_END),PHASE(LOOP_END));
#undef PHASE
}
/* Guest-only draw phases exclude synchronous host submissions nested inside
   preparation/packet emission. GPU and completion timings remain separate. */
static void native_draw_phase(uint64_t *started,uint64_t *submitted,uint64_t *total) {
    uint64_t now=monotonic_ns(),wait=submit_wall_ns-*submitted;
    uint64_t elapsed=now>=*started ? now-*started:0;
    *total+=elapsed>wait ? elapsed-wait:0;
    draw_profile.submit_ns+=wait;
    *started=now;*submitted=submit_wall_ns;
}
/* Preserve rejected inputs only when the existing local diagnostic directory
   is configured. No command is retried or changed after rejection. */
static void native_failure_dump(const char *name,const void *data,size_t size) {
    const char *directory=config_string("debug.texture_dump_directory");
    if (!*directory || !data || !size) return;
    char path[1024];
    int length=snprintf(path,sizeof(path),"%s/native-failure-frame%lu-%s.bin",directory,device.frame,name);
    if (length<=0 || (size_t)length>=sizeof(path)) return;
    FILE *file=fopen(path,"wb");
    if (!file) return;
    size_t written=fwrite(data,1,size,file);
    int closed=fclose(file);
    platform_log("Native rejected input dump: %s bytes %lu/%lu close %d",path,
        (unsigned long)written,(unsigned long)size,closed);
}
static void native_failed_packet(void) {
    platform_log("Native rejected packet: sequence %llu commands %u bytes %u failed-index %u",
        (unsigned long long)transport.sequence,transport.command_count,transport.size,transport.reply.failed_command);
    uint32_t offset=sizeof(struct halo_metal_packet);
    for (uint32_t i=0;i<transport.command_count && i<=transport.reply.failed_command;i++) {
        if (offset>transport.size || transport.size-offset<sizeof(struct halo_metal_command)) break;
        struct halo_metal_command c;
        memcpy(&c,transport.bytes+offset,sizeof(c));
        platform_log("Native rejected packet record: index %u opcode %u offset %u extent %u",
            i,c.opcode,offset,c.byte_size);
        if (c.byte_size<sizeof(c) || c.byte_size>transport.size-offset) break;
        offset+=c.byte_size;
    }
    if (transport.bytes && transport.size<=transport.capacity)
        native_failure_dump("packet",transport.bytes,transport.size);
}
static void packet_flush(enum native_flush_reason reason) {
    if (!transport.recording) return;
    if (!transport.command_count || transport.size != packet_expected_end)
        native_fail("incomplete queued command",HALO_METAL_INVALID);
    uint32_t commands=transport.command_count,bytes=transport.size;
    uint64_t packet_sequence=transport.sequence;
    uint64_t started=monotonic_ns();
    int status=halo_metal_guest_submit(&transport);
    if (status) native_failed_packet();
    require_status("submit original commands",status);
    metal_uniform_cache_reset(&uniform_cache);
    uint64_t ended=monotonic_ns(),duration=ended-started;
    submit_wall_ns+=duration;
    submitted_batches++;submitted_commands+=commands;submitted_bytes+=bytes;
    if (bytes>largest_statistics_batch) largest_statistics_batch=bytes;
    packet_expected_end=0;
    if (config_boolean("debug.gpu_stats")) {
        struct native_flush_statistics *s=&flush_statistics[reason];
        s->packets++;s->commands+=commands;s->bytes+=bytes;s->wall_ns+=duration;
        // Zero-based submission frame precedes Present's frame increment.
        // Native timing records the frame after that increment (accepted
        // submission in async mode; host completion logs track GPU results);
        // sequence joins this reason/timing with the host's packet-stage log.
        platform_log("Native flush: frame %lu, sequence %llu, reason %s, commands %u, bytes %u, start %llu ns, end %llu ns, submit %llu ns",
            device.frame,(unsigned long long)packet_sequence,native_flush_reason_name(reason),commands,bytes,
            (unsigned long long)started,(unsigned long long)ended,(unsigned long long)duration);
    }
}
static void packet_begin(uint32_t fixed,const uint32_t *payloads,uint32_t count) {
    uint32_t empty_end=0,end=0;
    /* Validate an entire empty-packet command before submitting prior work. */
    require_status("reserve complete original command",halo_metal_packet_room(
        sizeof(struct halo_metal_packet),transport.capacity,fixed,payloads,count,&empty_end));
    if (transport.recording) {
        if (transport.size != packet_expected_end) native_fail("unsealed queued command",HALO_METAL_INVALID);
        int room=halo_metal_packet_room(transport.size,transport.capacity,fixed,payloads,count,&end);
        if (room || end>NATIVE_BATCH_SOFT_BYTES || transport.command_count>=65536u) {
            /* Uniform definitions and their referencing draw were reserved
             * together. A soft-limit crossing must not separate that group. */
            if (packet_group_active) {
                if (room || transport.command_count>=65536u)
                    native_fail("reserved uniform draw group",HALO_METAL_MEMORY);
            } else packet_flush(room ? NATIVE_FLUSH_HARD_CAPACITY:
                transport.command_count>=65536u ? NATIVE_FLUSH_COMMAND_LIMIT:NATIVE_FLUSH_SOFT_BATCH_LIMIT);
        }
    }
    if (!transport.recording) {
        if (sequence==UINT64_MAX) native_fail("packet sequence overflow",HALO_METAL_MEMORY);
        require_status("begin packet",halo_metal_guest_begin(&transport,++sequence));
        end=empty_end;
    }
    packet_expected_end=end;
}
static uint32_t command_append(const void *record,uint32_t size) {
    uint32_t offset=0;
    require_status("append command",halo_metal_guest_append_command(&transport,record,size,&offset));
    return offset;
}
static uint32_t payload_append(uint32_t command,uint32_t field,const void *bytes,uint32_t size) {
    uint32_t offset=0;
    require_status("copy payload",halo_metal_guest_append_payload(&transport,bytes,size,&offset));
    require_status("patch payload",halo_metal_guest_patch_u32(&transport,command,field,offset));
    return offset;
}
static void packet_finish(void) {
    if (!transport.recording || transport.size!=packet_expected_end)
        native_fail("complete original command reservation",HALO_METAL_INVALID);
    if (!packet_group_active && (transport.size>=NATIVE_BATCH_SOFT_BYTES || transport.command_count>=65536u))
        packet_flush(transport.command_count>=65536u ? NATIVE_FLUSH_COMMAND_LIMIT:NATIVE_FLUSH_SOFT_BATCH_LIMIT);
}
static int uniform_group_room(uint32_t start,BOOL vertex_missing,BOOL pixel_missing,
    const uint32_t *draw_payloads,uint32_t payload_count,uint32_t *end) {
    uint32_t cursor=start;
    const uint32_t sizes[]={sizeof(struct metal_draw_vertex_uniforms),sizeof(struct metal_draw_pixel_uniforms)};
    const BOOL missing[]={vertex_missing,pixel_missing};
    for (unsigned i=0;i<2;i++) if (missing[i]) {
        int status=halo_metal_packet_room(cursor,transport.capacity,sizeof(struct halo_metal_define_uniforms),
            &sizes[i],1,&cursor);
        if (status) return status;
    }
    return halo_metal_packet_room(cursor,transport.capacity,sizeof(struct halo_metal_draw_uniform_refs),
        draw_payloads,payload_count,end);
}
static uint32_t uniform_define(uint32_t kind,const void *bytes,uint32_t size,uint64_t hash) {
    struct halo_metal_define_uniforms command={{HALO_METAL_DEFINE_UNIFORMS,0},kind,0,size,0};
    packet_begin(sizeof(command),&size,1);
    uint32_t command_offset=command_append(&command,sizeof(command));
    uint32_t payload=payload_append(command_offset,offsetof(struct halo_metal_define_uniforms,data_offset),bytes,size);
    packet_finish();
    /* The cache retains offsets into this owned, sealed packet only. Exact
     * bytes are checked on reuse; the hash is never a freshness guarantee. */
    metal_uniform_cache_register(&uniform_cache,hash,kind,size,payload,transport.bytes,transport.size);
    if (draw_diagnostics) draw_profile.uniform_definitions++;
    return payload;
}
static void uniform_group_begin(const struct metal_draw_state_output *output,
    const uint32_t *payloads,uint32_t payload_count,uint32_t *vertex_offset,uint32_t *pixel_offset) {
    const uint32_t sizes[]={sizeof(output->vertex),sizeof(output->pixel)};
    const uint32_t kinds[]={HALO_METAL_UNIFORM_VERTEX,HALO_METAL_UNIFORM_PIXEL};
    const void *bytes[]={&output->vertex,&output->pixel};
    uint64_t hashes[]={metal_uniform_hash(bytes[0],sizes[0]),metal_uniform_hash(bytes[1],sizes[1])};
    uint32_t offsets[2]={0,0};
    for (unsigned i=0;i<2;i++) metal_uniform_cache_find(&uniform_cache,hashes[i],kinds[i],sizes[i],
        transport.bytes,transport.recording ? transport.size:0,bytes[i],&offsets[i]);
    uint32_t end=0;
    int room=uniform_group_room(transport.recording ? transport.size:sizeof(struct halo_metal_packet),
        !offsets[0],!offsets[1],payloads,payload_count,&end);
    uint32_t commands=1+!offsets[0]+!offsets[1];
    if (transport.recording && (room || end>NATIVE_BATCH_SOFT_BYTES ||
        commands>65536u-transport.command_count)) {
        packet_flush(room ? NATIVE_FLUSH_HARD_CAPACITY:
            commands>65536u-transport.command_count ? NATIVE_FLUSH_COMMAND_LIMIT:NATIVE_FLUSH_SOFT_BATCH_LIMIT);
        offsets[0]=offsets[1]=0;
        room=uniform_group_room(sizeof(struct halo_metal_packet),TRUE,TRUE,payloads,payload_count,&end);
    }
    require_status("reserve complete uniform draw group",room);
    packet_group_active=TRUE;
    for (unsigned i=0;i<2;i++) {
        if (!offsets[i]) offsets[i]=uniform_define(kinds[i],bytes[i],sizes[i],hashes[i]);
        else if (draw_diagnostics) {
            draw_profile.uniform_hits++;
            draw_profile.uniform_saved_bytes+=sizes[i];
        }
    }
    *vertex_offset=offsets[0];*pixel_offset=offsets[1];
}
static void native_synchronize(enum native_flush_reason reason) {
    if (!device.ready) return;
    if (async_submit) {
        /* A fence also drains already submitted work when no commands remain. */
        struct halo_metal_command command={HALO_METAL_FENCE,0};
        packet_begin(sizeof(command),NULL,0);
        command_append(&command,sizeof(command));packet_finish();
    }
    packet_flush(reason);
}
void halo_metal_flush_pending(void) {
    native_synchronize(NATIVE_FLUSH_EXIT);
}
static void color_to_vec4(D3DCOLOR color, float out[4]) {
    out[0]=((color>>16)&255)/255.0f; out[1]=((color>>8)&255)/255.0f;
    out[2]=(color&255)/255.0f; out[3]=((color>>24)&255)/255.0f;
}
#define VERTICAL_BLANK_NANOSECONDS (1000000000L / 60)

static pthread_mutex_t vertical_blank_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t vertical_blank_condition = PTHREAD_COND_INITIALIZER;
static D3DCALLBACK vertical_blank_callback;
static unsigned long vertical_blank_count;
static volatile unsigned int flip_count;
static unsigned long pending_flips;
static BOOL vertical_blank_thread_started = FALSE;

static void *vertical_blank_thread(void *unused)
{
	struct timespec next;

	(void)unused;
	clock_gettime(CLOCK_MONOTONIC, &next);
	for (;;)
	{
		D3DCALLBACK callback;

		next.tv_nsec += VERTICAL_BLANK_NANOSECONDS;
		if (next.tv_nsec >= 1000000000L)
		{
			next.tv_nsec -= 1000000000L;
			next.tv_sec++;
		}
		clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &next, NULL);

		pthread_mutex_lock(&vertical_blank_lock);
		vertical_blank_count++;
		/* a presented frame becomes visible at the next vertical blank */
		if (pending_flips)
		{
			pending_flips--;
			flip_count++;
		}
		callback = vertical_blank_callback;
		pthread_cond_broadcast(&vertical_blank_condition);
		pthread_mutex_unlock(&vertical_blank_lock);

		if (callback)
			callback(0);
	}
	return NULL;
}

static void vertical_blank_start(void)
{
	pthread_mutex_lock(&vertical_blank_lock);
	if (!vertical_blank_thread_started)
	{
		pthread_t thread;

		if (pthread_create(&thread, NULL, vertical_blank_thread, NULL) == 0)
		{
			pthread_detach(thread);
			vertical_blank_thread_started = TRUE;
		}
		else
		{
			platform_log("cannot start the vertical blank thread");
		}
	}
	pthread_mutex_unlock(&vertical_blank_lock);
}

/* replaces main/d3d_intimacy.cpp, which reads the counter out of the Xbox
Direct3D runtime's private device structure */
volatile unsigned int *d3d_find_flipcount(void)
{
	return &flip_count;
}

void WINAPI D3DDevice_SetVerticalBlankCallback(D3DCALLBACK callback)
{
	pthread_mutex_lock(&vertical_blank_lock);
	vertical_blank_callback = callback;
	pthread_mutex_unlock(&vertical_blank_lock);
	vertical_blank_start();
}

void WINAPI D3DDevice_BlockUntilVerticalBlank(void)
{
	unsigned long count;

	vertical_blank_start();
	pthread_mutex_lock(&vertical_blank_lock);
	count = vertical_blank_count;
	while (vertical_blank_count == count)
		pthread_cond_wait(&vertical_blank_condition, &vertical_blank_lock);
	pthread_mutex_unlock(&vertical_blank_lock);
}

static void viewport_update_constants(void)
{
	/* Direct3D's reserved constants c[-38] and c[-37] map clip space to
	the screen; zscale is the depth buffer's range */
	float zscale = 16777215.0f;
	unsigned long width, height;
	BOOL depth;

	if (device.depth_stencil)
	{
		struct xgpu_texture_description description;

		xgpu_texture_describe(device.depth_stencil->Format, device.depth_stencil->Size, &description);
		if (description.format == D3DFMT_D16 || description.format == D3DFMT_LIN_D16 ||
			description.format == D3DFMT_F16 || description.format == D3DFMT_LIN_F16)
		{
			zscale = 65535.0f;
		}
	}
	(void)width; (void)height; (void)depth;
	device.viewport_scale[0] = device.viewport.Width * 0.5f;
	device.viewport_scale[1] = -(float)device.viewport.Height * 0.5f;
	device.viewport_scale[2] = zscale * (device.viewport.MaxZ - device.viewport.MinZ);
	device.viewport_scale[3] = 0.0f;
	device.viewport_offset[0] = device.viewport.X + device.viewport.Width * 0.5f;
	device.viewport_offset[1] = device.viewport.Y + device.viewport.Height * 0.5f;
	device.viewport_offset[2] = zscale * device.viewport.MinZ;
	device.viewport_offset[3] = 0.0f;
	if (!(device.shader_constant_mode & D3DSCM_NORESERVEDCONSTANTS))
	{
		constants_store(XGPU_VERTEX_CONSTANT_BIAS - 38, device.viewport_scale, 1);
		constants_store(XGPU_VERTEX_CONSTANT_BIAS - 37, device.viewport_offset, 1);
	}
}
static void surface_dimensions(const D3DSurface *surface, unsigned long *width, unsigned long *height, BOOL *depth)
{
	struct xgpu_texture_description description;
	DWORD format;

	xgpu_texture_describe(surface->Format, surface->Size, &description);
	*width = description.width;
	*height = description.height;
	format = description.format;
	*depth = format == D3DFMT_D24S8 || format == D3DFMT_F24S8 || format == D3DFMT_D16 || format == D3DFMT_F16 ||
		format == D3DFMT_LIN_D24S8 || format == D3DFMT_LIN_F24S8 || format == D3DFMT_LIN_D16 || format == D3DFMT_LIN_F16;
}

static int native_storage_dimensions(uint32_t logical_width,
    struct halo_metal_render_dimensions *dimensions) {
    int pixel_width=0,pixel_height=0;
    platform_video_drawable_size(&pixel_width,&pixel_height);
    if (pixel_width<=0 || pixel_height<=0 ||
        pixel_width>(int)HALO_METAL_RENDER_MAX_DIMENSION ||
        pixel_height>(int)HALO_METAL_RENDER_MAX_DIMENSION)
        return HALO_METAL_INVALID;
    uint32_t width=(uint32_t)pixel_width,height=(uint32_t)pixel_height;
    uint64_t drawable_logical_width=((uint64_t)SCREEN_HEIGHT*width/height)&~UINT64_C(1);
    /* Explicit4:3/aspect requests and displays beyond the supported logical
       canvas keep their shape. Auto aspect on the startup display instead
       maps its even logical columns to the exact physical drawable edges. */
    if (config_integer("display.screen_width")>0 || drawable_logical_width!=logical_width) {
        struct halo_metal_render_dimensions logical={logical_width,SCREEN_HEIGHT,
            logical_width,SCREEN_HEIGHT,HALO_METAL_RENDER_SCALE_UNIFORM};
        struct halo_metal_render_rectangle box;
        int status=halo_metal_render_presentation_box(&logical,width,height,&box);
        if (status) return status;
        width=box.width;height=box.height;
    }
    const char *setting=config_string("display.resolution_scaling");
    uint32_t percent=!strcmp(setting,"75%") ? 75 : !strcmp(setting,"50%") ? 50 : !strcmp(setting,"25%") ? 25 : 100;
    width=(width*percent+50)/100;
    height=(height*percent+50)/100;
    return halo_metal_render_native_target_dimensions(
        logical_width,SCREEN_HEIGHT,logical_width,width,height,dimensions);
}
static void native_storage_initialize(void) {
    if (native_render_height() || (native_storage_width && native_storage_height)) return;
    uint32_t logical_width=(uint32_t)halo_screen_width();
    struct halo_metal_render_dimensions dimensions;
    require_status("native drawable dimensions",native_storage_dimensions(logical_width,&dimensions));
    native_storage_width=dimensions.storage_width;native_storage_height=dimensions.storage_height;
    screen_scale[0]=(float)native_storage_width/logical_width;
    screen_scale[1]=(float)native_storage_height/SCREEN_HEIGHT;
    int pixel_width=0,pixel_height=0;
    platform_video_drawable_size(&pixel_width,&pixel_height);
    platform_log("Native resolution: %ux%u storage, %ux%d logical, %dx%d drawable, startup aspect %s",
        native_storage_width,native_storage_height,logical_width,SCREEN_HEIGHT,pixel_width,pixel_height,
        native_storage_width==(uint32_t)pixel_width && native_storage_height==(uint32_t)pixel_height ? "native":"fitted");
}
static void native_initialize(void) {
    void *storage = aligned_alloc(16, HALO_METAL_MAX_PACKET);
    if (!storage) native_fail("allocate packet",HALO_METAL_MEMORY);
    require_status("setup transport",halo_metal_guest_setup(&transport,storage,HALO_METAL_MAX_PACKET));
    metal_uniform_cache_reset(&uniform_cache);
    resource_cache_reset();
    int fxaa=!strcmp(config_string("display.anti_aliasing"),"fxaa");
    gpu_vertex_decode=TRUE;
    geometry_cache_enabled=gpu_vertex_decode;
    async_submit=FALSE;
    cache_bindings=TRUE;
    texture_cache_enabled=TRUE;
    uniform_cache_enabled=TRUE;
    require_status("initialize native window",halo_metal_guest_initialize(&transport,
        platform_video_native_window(),
#ifdef HALO_IOS
        HALO_METAL_REQUEST_VISIBILITY_COUNTING |
#endif
        (fxaa ? HALO_METAL_ENABLE_FXAA:0) |
        (gpu_vertex_decode ? HALO_METAL_ENABLE_COMPACT_VERTICES:0) |
        (geometry_cache_enabled ? HALO_METAL_ENABLE_GEOMETRY_CACHE:0) |
        (async_submit ? HALO_METAL_ENABLE_ASYNC_SUBMIT:0) |
        (cache_bindings ? HALO_METAL_ENABLE_CACHE_BINDINGS:0) |
        (uniform_cache_enabled ? HALO_METAL_ENABLE_UNIFORM_SHARING:0),HALO_METAL_CAP_TARGETS | HALO_METAL_CAP_UPLOAD |
        HALO_METAL_CAP_CLEAR | HALO_METAL_CAP_DRAW | HALO_METAL_CAP_READBACK |
        HALO_METAL_CAP_VISIBILITY | (fxaa ? HALO_METAL_CAP_FXAA:0) |
        (gpu_vertex_decode ? HALO_METAL_CAP_COMPACT_VERTICES:0) |
        (geometry_cache_enabled ? HALO_METAL_CAP_GEOMETRY_CACHE:0) |
        (async_submit ? HALO_METAL_CAP_ASYNC_SUBMIT:0) |
        (cache_bindings ? HALO_METAL_CAP_CACHE_BINDINGS:0) |
        (uniform_cache_enabled ? HALO_METAL_CAP_UNIFORM_SHARING:0)));
#ifdef HALO_IOS
    platform_log("Native Metal visibility queries: %s",
        (transport.reply.capabilities & HALO_METAL_CAP_VISIBILITY_COUNTING) ? "counting" : "boolean");
#endif
    /* platform_video_initialize has already synchronized the Retina window.
       Never resolve native pixels before that point or from display points. */
    native_storage_initialize();
    stats_log_set_renderer(NULL, "Metal");
    draw_diagnostics=config_boolean("debug.gpu_stats");
    for (unsigned i=0;i<16;i++) device.attributes[i][3]=1.0f;
    memory_watch_initialize();
    device.antialiasing_enabled=fxaa;
    device.ready=TRUE;
}
void WINAPI Direct3D_SetPushBufferSize(DWORD size,DWORD segments) { (void)size; (void)segments; }
static int backbuffer_presentation_supported(const D3DPRESENT_PARAMETERS *parameters) {
    /* The original title zeroes BackBufferCount and MultiSampleType and uses
       DISCARD. This implements its indexed0/-1 loading route, not a general
       Xbox physical swap chain or extra positive back-buffer indices. */
    return parameters && parameters->BackBufferCount==0 &&
        parameters->SwapEffect==D3DSWAPEFFECT_DISCARD &&
        (parameters->MultiSampleType==0 || parameters->MultiSampleType==D3DMULTISAMPLE_NONE);
}
static void backbuffer_surfaces_initialize(unsigned long width,unsigned long height) {
#ifdef HALO_ANDROID
    d3d8_surface_initialize(&device.back_buffer,D3DFMT_LIN_A8R8G8B8,width,height);
    d3d8_surface_initialize(&device.history_buffer,D3DFMT_LIN_A8R8G8B8,width,height);
    d3d8_surface_initialize(&device.depth_buffer,D3DFMT_LIN_D24S8,width,height);
#else
    /* Keep both indexed headers and their Data aliases stable when F11
       changes metadata. The device owns each distinct allocation. */
    d3d8_surface_initialize(&device.back_buffer,D3DFMT_LIN_A8R8G8B8,SCREEN_MAXIMUM_WIDTH,height);
    d3d8_surface_initialize(&device.history_buffer,D3DFMT_LIN_A8R8G8B8,SCREEN_MAXIMUM_WIDTH,height);
    d3d8_surface_initialize(&device.depth_buffer,D3DFMT_LIN_D24S8,SCREEN_MAXIMUM_WIDTH,height);
    d3d8_surface_resize(&device.back_buffer,D3DFMT_LIN_A8R8G8B8,width,height);
    d3d8_surface_resize(&device.history_buffer,D3DFMT_LIN_A8R8G8B8,width,height);
    d3d8_surface_resize(&device.depth_buffer,D3DFMT_LIN_D24S8,width,height);
#endif
    if (!device.back_buffer.Data || !device.history_buffer.Data || !device.depth_buffer.Data)
        native_fail("allocate indexed back buffers",HALO_METAL_MEMORY);
}
HRESULT WINAPI Direct3D_CreateDevice(UINT adapter, D3DDEVTYPE device_type, void *unused, DWORD behavior_flags,
	D3DPRESENT_PARAMETERS *presentation_parameters, D3DDevice **returned_device)
{
	unsigned long width, height;
	int index;

	(void)adapter;
	(void)device_type;
	(void)unused;
	(void)behavior_flags;
	if (!device.created)
	{
		if (!backbuffer_presentation_supported(presentation_parameters))
		{
			platform_log("Native Metal: unsupported original back-buffer count, swap effect or multisampling");
			return E_FAIL;
		}
		memset(&device, 0, sizeof(device));
		if (presentation_parameters)
			device.presentation = *presentation_parameters;
		width = device.presentation.BackBufferWidth ? device.presentation.BackBufferWidth : 640;
		height = device.presentation.BackBufferHeight ? device.presentation.BackBufferHeight : 480;
		backbuffer_surfaces_initialize(width,height);
		device.render_target = &device.back_buffer;
		device.depth_stencil = &device.depth_buffer;
		for (index = 0; index < D3DTS_MAX; index++)
		{
			device.transforms[index]._11 = 1.0f;
			device.transforms[index]._22 = 1.0f;
			device.transforms[index]._33 = 1.0f;
			device.transforms[index]._44 = 1.0f;
		}
		device.viewport.Width = width;
		device.viewport.Height = height;
		device.viewport.MaxZ = 1.0f;
		device.next_vertex_shader_id = 1;
		D3D__RenderState[D3DRS_ZENABLE] = TRUE;
		D3D__RenderState[D3DRS_ZWRITEENABLE] = TRUE;
		D3D__RenderState[D3DRS_ZFUNC] = D3DCMP_LESSEQUAL;
		D3D__RenderState[D3DRS_COLORWRITEENABLE] = D3DCOLORWRITEENABLE_ALL;
		D3D__RenderState[D3DRS_SRCBLEND] = D3DBLEND_ONE;
		D3D__RenderState[D3DRS_DESTBLEND] = D3DBLEND_ZERO;
		D3D__RenderState[D3DRS_BLENDOP] = D3DBLENDOP_ADD;
		D3D__RenderState[D3DRS_CULLMODE] = D3DCULL_CCW;
		D3D__RenderState[D3DRS_FRONTFACE] = D3DFRONT_CW;
		D3D__RenderState[D3DRS_FILLMODE] = D3DFILL_SOLID;
		D3D__RenderState[D3DRS_ALPHAFUNC] = D3DCMP_ALWAYS;
		D3D__RenderState[D3DRS_STENCILFUNC] = D3DCMP_ALWAYS;
		D3D__RenderState[D3DRS_STENCILMASK] = 0xff;
		D3D__RenderState[D3DRS_STENCILWRITEMASK] = 0xff;
		D3D__RenderState[D3DRS_STENCILFAIL] = D3DSTENCILOP_KEEP;
		D3D__RenderState[D3DRS_STENCILZFAIL] = D3DSTENCILOP_KEEP;
		D3D__RenderState[D3DRS_STENCILPASS] = D3DSTENCILOP_KEEP;
		for (index = 0; index < D3DTSS_MAXSTAGES; index++)
		{
			D3D__TextureState[index][D3DTSS_ADDRESSU] = D3DTADDRESS_WRAP;
			D3D__TextureState[index][D3DTSS_ADDRESSV] = D3DTADDRESS_WRAP;
			D3D__TextureState[index][D3DTSS_ADDRESSW] = D3DTADDRESS_WRAP;
			D3D__TextureState[index][D3DTSS_MAGFILTER] = D3DTEXF_POINT;
			D3D__TextureState[index][D3DTSS_MINFILTER] = D3DTEXF_POINT;
			D3D__TextureState[index][D3DTSS_MAXANISOTROPY] = 1;
		}
		viewport_update_constants();

		if (!config_boolean("debug.null_renderer") && platform_video_initialize(width, height))
			native_initialize();
		else
			return E_FAIL;
		device.created = TRUE;
	}
	*returned_device = device_pointer();
	return S_OK;
}
ULONG WINAPI D3DDevice_Release(void)
{
	return 1;
}
void WINAPI D3DDevice_GetDeviceCaps(D3DCAPS8 *caps)
{
	memset(caps, 0, sizeof(*caps));
	caps->DeviceType = D3DDEVTYPE_HAL;
	caps->MaxTextureWidth = 4096;
	caps->MaxTextureHeight = 4096;
	caps->MaxVolumeExtent = 512;
	caps->MaxTextureRepeat = 8192;
	caps->MaxTextureAspectRatio = 4096;
	caps->MaxAnisotropy = 4;
	caps->MaxTextureBlendStages = 4;
	caps->MaxSimultaneousTextures = 4;
	caps->MaxActiveLights = 8;
	caps->MaxVertexBlendMatrices = 4;
	caps->MaxPointSize = 64.0f;
	caps->MaxPrimitiveCount = 0xfffff;
	caps->MaxVertexIndex = 0xffff;
	caps->MaxStreams = 16;
	caps->MaxStreamStride = 255;
	caps->VertexShaderVersion = D3DVS_VERSION(1, 1);
	caps->MaxVertexShaderConst = 192;
	caps->PixelShaderVersion = D3DPS_VERSION(1, 1);
	caps->MaxPixelShaderValue = 1.0f;
}
void WINAPI D3DDevice_GetBackBuffer(INT back_buffer, D3DBACKBUFFER_TYPE type, D3DSurface **result)
{
	if (!result) native_fail("indexed back buffer result",HALO_METAL_INVALID);
	if (type!=D3DBACKBUFFER_TYPE_MONO || (back_buffer!=0 && back_buffer!=-1))
		native_fail("indexed back buffer index or type",HALO_METAL_UNSUPPORTED);
	D3DSurface *surface=back_buffer==0 ? &device.back_buffer:&device.history_buffer;
	/* like Direct3D, the caller gets a reference it must release */
	surface->Common++;
	*result = surface;
}
HRESULT WINAPI D3DDevice_GetDepthStencilSurface(D3DSurface **result)
{
	*result = device.depth_stencil;
	if (!*result)
		return D3DERR_NOTFOUND;
	(*result)->Common++;
	return S_OK;
}
void WINAPI D3DDevice_SetViewport(CONST D3DVIEWPORT8 *viewport)
{
	device.viewport = *viewport;
	viewport_update_constants();
}
void WINAPI D3DDevice_SetTransform(D3DTRANSFORMSTATETYPE state, CONST D3DMATRIX *matrix)
{
	if ((unsigned long)state < D3DTS_MAX)
		device.transforms[state] = *matrix;
}
void WINAPI D3DDevice_GetTransform(D3DTRANSFORMSTATETYPE state, D3DMATRIX *matrix)
{
	if ((unsigned long)state < D3DTS_MAX)
		*matrix = device.transforms[state];
}
void WINAPI D3DDevice_SetShaderConstantMode(D3DSHADERCONSTANTMODE mode)
{
	device.shader_constant_mode = mode;
	viewport_update_constants();
}

void WINAPI D3DDevice_SetRenderTarget(D3DSurface *color,D3DSurface *depth) {
    if (color) device.render_target=color;
    device.depth_stencil=depth;
    if (device.render_target) {
        unsigned long w,h; BOOL is_depth;
        surface_dimensions(device.render_target,&w,&h,&is_depth);
        device.viewport.X=device.viewport.Y=0;
        device.viewport.Width=w; device.viewport.Height=h;
        device.viewport.MinZ=0; device.viewport.MaxZ=1;
    }
    viewport_update_constants();
}
void WINAPI D3DDevice_SetFlickerFilter(DWORD v) { (void)v; }
void WINAPI D3DDevice_SetSoftDisplayFilter(BOOL v) { (void)v; }
void D3DFASTCALL D3DDevice_SetRenderState_Simple(DWORD method, DWORD value)
{
	/* callers also store the value in D3D__RenderState themselves */
	(void)method;
	(void)value;
}

void D3DFASTCALL D3DDevice_SetRenderState_Deferred(D3DRENDERSTATETYPE state, DWORD value)
{
	if ((unsigned long)state < D3DRS_MAX)
		D3D__RenderState[state] = value;
}

void WINAPI D3DDevice_SetRenderState_ZBias(DWORD value);

void WINAPI D3DDevice_SetRenderStateNotInline(D3DRENDERSTATETYPE state, DWORD value)
{
	if (state == D3DRS_ZBIAS)
		D3DDevice_SetRenderState_ZBias(value);
	else if ((unsigned long)state < D3DRS_MAX)
		D3D__RenderState[state] = value;
}

/* As the Xbox's D3D8 does it: a z bias is a polygon offset of -bias depth
units plus -bias/4 times the polygon's depth slope, enabled for every fill
mode. Without the slope term, decals (biased by 8) fight with the surface
under them wherever it is seen at an angle. */
void WINAPI D3DDevice_SetRenderState_ZBias(DWORD value)
{
	float offset = -(float)value;
	float slope = offset * 0.25f;
	DWORD enable = value != 0;

	memcpy(&D3D__RenderState[D3DRS_POLYGONOFFSETZSLOPESCALE], &slope, sizeof(slope));
	memcpy(&D3D__RenderState[D3DRS_POLYGONOFFSETZOFFSET], &offset, sizeof(offset));
	D3D__RenderState[D3DRS_POINTOFFSETENABLE] = enable;
	D3D__RenderState[D3DRS_WIREFRAMEOFFSETENABLE] = enable;
	D3D__RenderState[D3DRS_SOLIDOFFSETENABLE] = enable;
	D3D__RenderState[D3DRS_ZBIAS] = value;
}

#define COMPLEX_RENDER_STATE(name, state) \
	void WINAPI D3DDevice_SetRenderState_##name(DWORD value) { D3D__RenderState[state] = value; }

COMPLEX_RENDER_STATE(PSTextureModes, D3DRS_PSTEXTUREMODES)
COMPLEX_RENDER_STATE(VertexBlend, D3DRS_VERTEXBLEND)
COMPLEX_RENDER_STATE(FogColor, D3DRS_FOGCOLOR)
COMPLEX_RENDER_STATE(FillMode, D3DRS_FILLMODE)
COMPLEX_RENDER_STATE(BackFillMode, D3DRS_BACKFILLMODE)
COMPLEX_RENDER_STATE(TwoSidedLighting, D3DRS_TWOSIDEDLIGHTING)
COMPLEX_RENDER_STATE(NormalizeNormals, D3DRS_NORMALIZENORMALS)
COMPLEX_RENDER_STATE(ZEnable, D3DRS_ZENABLE)
COMPLEX_RENDER_STATE(StencilEnable, D3DRS_STENCILENABLE)
COMPLEX_RENDER_STATE(StencilFail, D3DRS_STENCILFAIL)
COMPLEX_RENDER_STATE(FrontFace, D3DRS_FRONTFACE)
COMPLEX_RENDER_STATE(CullMode, D3DRS_CULLMODE)
COMPLEX_RENDER_STATE(TextureFactor, D3DRS_TEXTUREFACTOR)
COMPLEX_RENDER_STATE(LogicOp, D3DRS_LOGICOP)
COMPLEX_RENDER_STATE(EdgeAntiAlias, D3DRS_EDGEANTIALIAS)
COMPLEX_RENDER_STATE(MultiSampleAntiAlias, D3DRS_MULTISAMPLEANTIALIAS)
COMPLEX_RENDER_STATE(MultiSampleMask, D3DRS_MULTISAMPLEMASK)
COMPLEX_RENDER_STATE(MultiSampleType, D3DRS_MULTISAMPLETYPE)
COMPLEX_RENDER_STATE(ShadowFunc, D3DRS_SHADOWFUNC)
COMPLEX_RENDER_STATE(LineWidth, D3DRS_LINEWIDTH)
COMPLEX_RENDER_STATE(Dxt1NoiseEnable, D3DRS_DXT1NOISEENABLE)
COMPLEX_RENDER_STATE(YuvEnable, D3DRS_YUVENABLE)
COMPLEX_RENDER_STATE(OcclusionCullEnable, D3DRS_OCCLUSIONCULLENABLE)
COMPLEX_RENDER_STATE(StencilCullEnable, D3DRS_STENCILCULLENABLE)
COMPLEX_RENDER_STATE(RopZCmpAlwaysRead, D3DRS_ROPZCMPALWAYSREAD)
COMPLEX_RENDER_STATE(RopZRead, D3DRS_ROPZREAD)
COMPLEX_RENDER_STATE(DoNotCullUncompressed, D3DRS_DONOTCULLUNCOMPRESSED)

void D3DFASTCALL D3DDevice_SetTextureState_Deferred(DWORD stage, D3DTEXTURESTAGESTATETYPE type, DWORD value)
{
	if (stage < D3DTSS_MAXSTAGES && (unsigned long)type < D3DTSS_MAX)
		D3D__TextureState[stage][type] = value;
}

void WINAPI D3DDevice_SetTextureState_TexCoordIndex(DWORD stage, DWORD value)
{
	if (stage < D3DTSS_MAXSTAGES)
		D3D__TextureState[stage][D3DTSS_TEXCOORDINDEX] = value;
}

void WINAPI D3DDevice_SetTextureState_BorderColor(DWORD stage, DWORD value)
{
	if (stage < D3DTSS_MAXSTAGES)
		D3D__TextureState[stage][D3DTSS_BORDERCOLOR] = value;
}

void WINAPI D3DDevice_SetTextureState_ColorKeyColor(DWORD stage, DWORD value)
{
	if (stage < D3DTSS_MAXSTAGES)
		D3D__TextureState[stage][D3DTSS_COLORKEYCOLOR] = value;
}

void WINAPI D3DDevice_SetTextureState_BumpEnv(DWORD stage, D3DTEXTURESTAGESTATETYPE type, DWORD value)
{
	if (stage < D3DTSS_MAXSTAGES && (unsigned long)type < D3DTSS_MAX)
		D3D__TextureState[stage][type] = value;
}

void WINAPI D3DDevice_SetTexture(DWORD stage, D3DBaseTexture *texture)
{
	if (stage < D3DTSS_MAXSTAGES)
		device.textures[stage] = texture;
}

void WINAPI D3DDevice_SetPalette(DWORD stage, D3DPalette *palette)
{
	if (stage < D3DTSS_MAXSTAGES)
		device.palettes[stage] = palette;
}

void WINAPI D3DDevice_SetPixelShaderProgram(D3DPIXELSHADERDEF *definition)
{
	/* the definition's members are the pixel shader render states */
	if (!definition)
		return;
	memcpy(&D3D__RenderState[D3DRS_PSALPHAINPUTS0], definition->PSAlphaInputs, sizeof(definition->PSAlphaInputs));
	D3D__RenderState[D3DRS_PSFINALCOMBINERINPUTSABCD] = definition->PSFinalCombinerInputsABCD;
	D3D__RenderState[D3DRS_PSFINALCOMBINERINPUTSEFG] = definition->PSFinalCombinerInputsEFG;
	memcpy(&D3D__RenderState[D3DRS_PSCONSTANT0_0], definition->PSConstant0, sizeof(definition->PSConstant0));
	memcpy(&D3D__RenderState[D3DRS_PSCONSTANT1_0], definition->PSConstant1, sizeof(definition->PSConstant1));
	memcpy(&D3D__RenderState[D3DRS_PSALPHAOUTPUTS0], definition->PSAlphaOutputs, sizeof(definition->PSAlphaOutputs));
	memcpy(&D3D__RenderState[D3DRS_PSRGBINPUTS0], definition->PSRGBInputs, sizeof(definition->PSRGBInputs));
	D3D__RenderState[D3DRS_PSCOMPAREMODE] = definition->PSCompareMode;
	D3D__RenderState[D3DRS_PSFINALCOMBINERCONSTANT0] = definition->PSFinalCombinerConstant0;
	D3D__RenderState[D3DRS_PSFINALCOMBINERCONSTANT1] = definition->PSFinalCombinerConstant1;
	memcpy(&D3D__RenderState[D3DRS_PSRGBOUTPUTS0], definition->PSRGBOutputs, sizeof(definition->PSRGBOutputs));
	D3D__RenderState[D3DRS_PSCOMBINERCOUNT] = definition->PSCombinerCount;
	D3D__RenderState[D3DRS_PSTEXTUREMODES] = definition->PSTextureModes;
	D3D__RenderState[D3DRS_PSDOTMAPPING] = definition->PSDotMapping;
	D3D__RenderState[D3DRS_PSINPUTTEXTURE] = definition->PSInputTexture;
}


static struct vertex_shader_object *vertex_shader_from_handle(DWORD handle) {
    /* Literal zero is the original fixed pipeline selector. Unknown values
       (including FVF codes) must never be dereferenced as guest pointers. */
    for (struct vertex_shader_object *object=device.vertex_shader_objects;object;object=object->next)
        if ((DWORD)object==handle && object->signature==VERTEX_SHADER_SIGNATURE) return object;
    return NULL;
}
HRESULT WINAPI D3DDevice_CreateVertexShader(const DWORD *tokens,const DWORD *function,DWORD *handle,DWORD usage) {
    struct vertex_shader_object *object=calloc(1,sizeof(*object));
    size_t count=0;
    (void)usage;
    if (!object) return E_OUTOFMEMORY;
    if (!handle || !tokens) { free(object); return E_INVALIDARG; }
    /* Original declarations are terminated. Bound token and inline-constant
       counts before passing them to the backend-neutral parser. */
    while (count<1024) {
        DWORD token=tokens[count++];
        unsigned type=(token&D3DVSD_TOKENTYPEMASK)>>D3DVSD_TOKENTYPESHIFT;
        if (token==D3DVSD_END()) break;
        size_t skip=type==D3DVSD_TOKEN_CONSTMEM ? ((token&D3DVSD_CONSTCOUNTMASK)>>D3DVSD_CONSTCOUNTSHIFT)*4 :
            type==D3DVSD_TOKEN_EXT ? (token&D3DVSD_EXTCOUNTMASK)>>D3DVSD_EXTCOUNTSHIFT : 0;
        if (skip>1024-count) { free(object); return E_INVALIDARG; }
        count+=skip;
    }
    if (!count || tokens[count-1]!=D3DVSD_END() ||
        metal_vertex_declaration_parse((const uint32_t *)tokens,count,&object->declaration)) { free(object); return E_INVALIDARG; }
    object->signature=VERTEX_SHADER_SIGNATURE;
    object->id=device.next_vertex_shader_id++;
    if (function) {
        object->instruction_count=function[0]>>16;
        if (!object->instruction_count || object->instruction_count>136) { free(object); return E_INVALIDARG; }
        size_t bytes=object->instruction_count*4*sizeof(DWORD);
        object->instructions=malloc(bytes);
        if (!object->instructions) { free(object); return E_OUTOFMEMORY; }
        memcpy(object->instructions,function+1,bytes);
    }
    object->next=device.vertex_shader_objects;device.vertex_shader_objects=object;
    *handle=(DWORD)object; return S_OK;
}
void WINAPI D3DDevice_DeleteVertexShader(DWORD handle)
{
	/* programs stay cached; the object is small */
	(void)handle;
}
void WINAPI D3DDevice_SetVertexShader(DWORD handle)
{
	if (!handle) {
		device.fixed_function_selected=TRUE;
		return;
	}
	struct vertex_shader_object *object = vertex_shader_from_handle(handle);
	if (!object || !object->instructions)
		native_fail("unsupported original FVF or declaration-only vertex shader",HALO_METAL_UNSUPPORTED);
	device.vertex_shader = object;
	device.program_address = 0;
	device.program_slots[0] = object;
	device.fixed_function_selected=FALSE;
}
void WINAPI D3DDevice_LoadVertexShader(DWORD handle, DWORD address)
{
	if (address < VERTEX_PROGRAM_SLOTS)
		device.program_slots[address] = vertex_shader_from_handle(handle);
}
void WINAPI D3DDevice_SelectVertexShader(DWORD handle, DWORD address)
{
	struct vertex_shader_object *object = vertex_shader_from_handle(handle);
	if (handle && (!object || !object->instructions))
		native_fail("unsupported original vertex shader selection",HALO_METAL_UNSUPPORTED);
	if (object)
		device.vertex_shader = object;
	if (address < VERTEX_PROGRAM_SLOTS) {
		device.program_address = address;
		/* Original runtime reselects loaded slots with handle0 (runtime.c:281).
		 * This API's zero is not SetVertexShader(0)'s fixed-function selector. */
		device.fixed_function_selected=FALSE;
	}
}
void WINAPI D3DDevice_GetVertexShaderSize(DWORD handle, UINT *size)
{
	struct vertex_shader_object *object = vertex_shader_from_handle(handle);

	*size = object ? object->instruction_count : 0;
}
void WINAPI D3DDevice_SetVertexShaderConstant(INT reg, CONST void *constant_data, DWORD constant_count)
{
	long first = reg + XGPU_VERTEX_CONSTANT_BIAS;

	if (first < 0 || first >= XGPU_VERTEX_CONSTANT_COUNT)
		return;
	if (first + (long)constant_count > XGPU_VERTEX_CONSTANT_COUNT)
		constant_count = XGPU_VERTEX_CONSTANT_COUNT - first;
	constants_store((unsigned long)first, constant_data, constant_count);
}
static struct vertex_shader_object *current_program(void)
{
	struct vertex_shader_object *program = device.program_slots[device.program_address];

	return program ? program : device.vertex_shader;
}
void WINAPI D3DDevice_SetStreamSource(UINT stream_number, D3DVertexBuffer *stream_data, UINT stride)
{
	if (stream_number >= 16)
		return;
	device.streams[stream_number].data = stream_data ? stream_data->Data : 0;
	device.streams[stream_number].stride = stride;
}
void WINAPI D3DDevice_SetIndices(D3DIndexBuffer *index_data, UINT base_vertex_index)
{
	device.base_vertex_index = base_vertex_index;
	D3D__IndexData = index_data ? (WORD *)index_data->Data : NULL;
}
void WINAPI D3DDevice_Begin(D3DPRIMITIVETYPE primitive_type)
{
	device.immediate_active = TRUE;
	device.immediate_type = primitive_type;
	device.immediate_count = 0;
}
static void immediate_emit(void);
static void set_attribute(INT reg, float a, float b, float c, float d)
{
	BOOL emit = FALSE;

	if (reg == D3DVSDE_VERTEX)
	{
		reg = 0;
		emit = TRUE;
	}
	if (reg < 0 || reg >= XGPU_VERTEX_ATTRIBUTE_COUNT)
		return;
	device.attributes[reg][0] = a;
	device.attributes[reg][1] = b;
	device.attributes[reg][2] = c;
	device.attributes[reg][3] = d;
	/* like the hardware, writing register 0 completes a vertex */
	if (device.immediate_active && (emit || reg == 0))
		immediate_emit();
}
void WINAPI D3DDevice_SetVertexData2f(INT reg, FLOAT a, FLOAT b)
{
	set_attribute(reg, a, b, 0.0f, 1.0f);
}
void WINAPI D3DDevice_SetVertexData4f(INT reg, FLOAT a, FLOAT b, FLOAT c, FLOAT d)
{
	set_attribute(reg, a, b, c, d);
}
void WINAPI D3DDevice_SetVertexData2s(INT reg, SHORT a, SHORT b)
{
	set_attribute(reg, (float)a, (float)b, 0.0f, 1.0f);
}
void WINAPI D3DDevice_SetVertexData4ub(INT reg, BYTE a, BYTE b, BYTE c, BYTE d)
{
	set_attribute(reg, a / 255.0f, b / 255.0f, c / 255.0f, d / 255.0f);
}
void WINAPI D3DDevice_SetVertexDataColor(INT reg, D3DCOLOR color)
{
	float value[4];

	color_to_vec4(color, value);
	set_attribute(reg, value[0], value[1], value[2], value[3]);
}

/* Resource, draw and presentation implementation follows. */

static void physical_span(DWORD data, unsigned long bytes) {
    if (!data || data >= PLATFORM_CONTIGUOUS_SIZE || bytes > PLATFORM_CONTIGUOUS_SIZE-data)
        native_fail("guest physical resource range",HALO_METAL_INVALID);
}
static uint32_t texture_format(enum xgpu_texture_copy_format format) {
    switch (format) {
    case _xgpu_texture_copy_rgba8:return HALO_METAL_RGBA8;
    case _xgpu_texture_copy_bgra8:return HALO_METAL_BGRA8;
    case _xgpu_texture_copy_bc1:return HALO_METAL_BC1;
    case _xgpu_texture_copy_bc2:return HALO_METAL_BC2;
    case _xgpu_texture_copy_bc3:return HALO_METAL_BC3;
    default:native_fail("original texture format",HALO_METAL_UNSUPPORTED);return 0;
    }
}
static struct halo_metal_render_dimensions resource_dimensions(const struct native_resource *entry) {
    return (struct halo_metal_render_dimensions){entry->description.width,entry->description.height,
        entry->storage_width,entry->storage_height,entry->scale_mode};
}
static void native_raster_scale(const struct native_resource *target,struct halo_metal_draw_state *state) {
    struct halo_metal_render_dimensions dimensions=resource_dimensions(target);
    struct halo_metal_render_edges edges={(int64_t)state->viewport[0],(int64_t)state->viewport[1],
        (int64_t)state->viewport[0]+(int64_t)state->viewport[2],
        (int64_t)state->viewport[1]+(int64_t)state->viewport[3]};
    struct halo_metal_render_rectangle rectangle;
    require_status("scale native viewport",halo_metal_render_scale_rectangle(&dimensions,&edges,&rectangle));
    float scale_x=(float)dimensions.storage_width/dimensions.logical_width;
    float scale_y=(float)dimensions.storage_height/dimensions.logical_height;
    state->slope_depth_bias *= scale_x > scale_y ? scale_x : scale_y;
    state->viewport[0]=rectangle.x;state->viewport[1]=rectangle.y;
    state->viewport[2]=rectangle.width;state->viewport[3]=rectangle.height;
    edges=(struct halo_metal_render_edges){state->scissor[0],state->scissor[1],
        (int64_t)state->scissor[0]+state->scissor[2],(int64_t)state->scissor[1]+state->scissor[3]};
    require_status("scale native scissor",halo_metal_render_scale_rectangle(&dimensions,&edges,&rectangle));
    state->scissor[0]=rectangle.x;state->scissor[1]=rectangle.y;
    state->scissor[2]=rectangle.width;state->scissor[3]=rectangle.height;
}
static void resource_create(struct native_resource *entry) {
    struct halo_metal_create_ex command={0};
    if (!next_resource_id) native_fail("resource ID overflow",HALO_METAL_MEMORY);
    entry->ref.id=next_resource_id++; entry->ref.generation=1;
    command.command.opcode=HALO_METAL_CREATE_TEXTURE_EX;
    command.resource=entry->ref; command.format=entry->format;
    if (!entry->storage_width) entry->storage_width=entry->description.width;
    if (!entry->storage_height) entry->storage_height=entry->description.height;
    command.width=entry->storage_width; command.height=entry->storage_height;
    command.depth=entry->volume ? entry->description.depth:1;
    command.type=entry->volume ? HALO_METAL_TEXTURE_3D:
        entry->description.cube_map ? HALO_METAL_TEXTURE_CUBE:HALO_METAL_TEXTURE_2D;
    command.mip_levels=entry->description.levels;
    command.usage=entry->usage;
    packet_begin(sizeof(command),NULL,0);command_append(&command,sizeof(command));packet_finish();
}
static void resource_delete(struct native_resource *entry) {
    struct halo_metal_delete command={0};
    command.command.opcode=HALO_METAL_DELETE_TEXTURE;command.resource=entry->ref;
    packet_begin(sizeof(command),NULL,0);command_append(&command,sizeof(command));packet_finish();
}
static void target_storage_initialize(struct native_resource *entry) {
    /* Establish every plane before a subsequent partial write or load. */
    struct halo_metal_clear clear={0};
    clear.command.opcode=HALO_METAL_CLEAR;clear.width=entry->storage_width;clear.height=entry->storage_height;
    if (entry->format==HALO_METAL_DEPTH32_STENCIL8) {
        clear.depth_stencil=entry->ref;clear.planes=HALO_METAL_DEPTH|HALO_METAL_STENCIL;
    } else { clear.color=entry->ref;clear.planes=HALO_METAL_COLOR; }
    packet_begin(sizeof(clear),NULL,0);command_append(&clear,sizeof(clear));packet_finish();
}
static uint32_t resource_cache_bucket(uint32_t data) {
    data^=data>>16;data*=UINT32_C(0x7feb352d);data^=data>>15;
    return data&(NATIVE_RESOURCE_BUCKETS-1);
}
static uint32_t hud_resource_bucket(long asset) {
    return ((uint32_t)asset*UINT32_C(2654435761))&(NATIVE_HUD_BUCKETS-1);
}
static void resource_cache_reset(void) {
    memset(resource_buckets,0,sizeof(resource_buckets));
    memset(hud_resource_buckets,0,sizeof(hud_resource_buckets));
    memset(target_cache,0,sizeof(target_cache));
    resource_index_ready=FALSE;
}
static void resource_cache_rebuild(void) {
    memset(resource_buckets,0,sizeof(resource_buckets));
    memset(hud_resource_buckets,0,sizeof(hud_resource_buckets));
    for (struct native_resource *entry=resources;entry;entry=entry->next) {
        uint32_t bucket=resource_cache_bucket(entry->data);
        entry->cache_next=resource_buckets[bucket];resource_buckets[bucket]=entry;
        entry->hud_cache_next=NULL;
        if (entry->description.hires && !entry->text_atlas) {
            bucket=hud_resource_bucket(entry->hud_asset);
            entry->hud_cache_next=hud_resource_buckets[bucket];hud_resource_buckets[bucket]=entry;
        }
    }
    /* Reverse rebuilt chains to retain the original newest-first lookup and
       tie behavior. Subsequent insertions prepend to both lists normally. */
    for (uint32_t i=0;i<NATIVE_RESOURCE_BUCKETS;i++) {
        struct native_resource *entry=resource_buckets[i],*head=NULL;
        while (entry) { struct native_resource *next=entry->cache_next;entry->cache_next=head;head=entry;entry=next; }
        resource_buckets[i]=head;
    }
    for (uint32_t i=0;i<NATIVE_HUD_BUCKETS;i++) {
        struct native_resource *entry=hud_resource_buckets[i],*head=NULL;
        while (entry) { struct native_resource *next=entry->hud_cache_next;entry->hud_cache_next=head;head=entry;entry=next; }
        hud_resource_buckets[i]=head;
    }
    resource_index_ready=TRUE;
}
static void resource_insert(struct native_resource *entry) {
    entry->next=resources;resources=entry;
    if (!resource_index_ready) return;
    uint32_t bucket=resource_cache_bucket(entry->data);
    entry->cache_next=resource_buckets[bucket];resource_buckets[bucket]=entry;
    if (entry->description.hires && !entry->text_atlas) {
        bucket=hud_resource_bucket(entry->hud_asset);
        entry->hud_cache_next=hud_resource_buckets[bucket];hud_resource_buckets[bucket]=entry;
    }
}
static void resource_cache_remove(struct native_resource *entry) {
    if (resource_index_ready) {
        struct native_resource **link=&resource_buckets[resource_cache_bucket(entry->data)];
        while (*link && *link!=entry) link=&(*link)->cache_next;
        if (*link) *link=entry->cache_next;
        if (entry->description.hires && !entry->text_atlas) {
            link=&hud_resource_buckets[hud_resource_bucket(entry->hud_asset)];
            while (*link && *link!=entry) link=&(*link)->hud_cache_next;
            if (*link) *link=entry->hud_cache_next;
        }
    }
    /* Retirement is rare, and clearing the bounded memo avoids any dangling
       reference before the owner removes/frees its resource-list node. */
    memset(target_cache,0,sizeof(target_cache));
    entry->cache_next=entry->hud_cache_next=NULL;
}
static struct native_resource *resource_lookup_first(DWORD data) {
    struct native_resource *entry=resources;
    if (texture_cache_enabled) {
        if (!resource_index_ready) resource_cache_rebuild();
        entry=resource_buckets[resource_cache_bucket(data)];
    }
    if (draw_diagnostics) texture_cache_statistics.lookup_calls++;
    return entry;
}
static struct native_resource *resource_lookup_next(struct native_resource *entry) {
    entry=texture_cache_enabled ? entry->cache_next:entry->next;
    return entry;
}
static uint32_t target_cache_bucket(const struct native_target_cache_key *key) {
    uint32_t hash=key->data^key->format^key->size^key->logical_width^key->render_height;
    hash^=key->native_width*UINT32_C(2654435761)^key->native_height*UINT32_C(2246822519);
    return resource_cache_bucket(hash)&(NATIVE_TARGET_CACHE_SLOTS-1);
}
static struct native_resource *target_cache_find(const struct native_target_cache_key *key) {
    const struct native_target_cache_entry *cached=&target_cache[target_cache_bucket(key)];
    struct native_resource *entry=cached->resource;
    if (!entry || cached->key.data!=key->data || cached->key.format!=key->format ||
        cached->key.size!=key->size || cached->key.logical_width!=key->logical_width ||
        cached->key.render_height!=key->render_height || cached->key.native_width!=key->native_width ||
        cached->key.native_height!=key->native_height || entry->data!=key->data ||
        entry->format_word!=key->format || entry->size_word!=key->size ||
        entry->storage_width!=cached->storage_width || entry->storage_height!=cached->storage_height ||
        entry->scale_mode!=cached->scale_mode || !(entry->usage&HALO_METAL_RENDER_TARGET)) return NULL;
    if (draw_diagnostics) texture_cache_statistics.target_hits++;
    return entry;
}
static void target_cache_store(const struct native_target_cache_key *key,struct native_resource *entry) {
    target_cache[target_cache_bucket(key)]=(struct native_target_cache_entry){*key,entry,
        entry->storage_width,entry->storage_height,entry->scale_mode};
}
static struct native_resource *target_get(const D3DSurface *surface) {
    struct native_resource *entry;
    unsigned long width,height; BOOL depth;
    if (!surface || !surface->Data) native_fail("missing original render target",HALO_METAL_INVALID);
    struct native_target_cache_key cache_key;
    if (texture_cache_enabled) {
        cache_key=(struct native_target_cache_key){surface->Data,surface->Format,surface->Size,
            (uint32_t)halo_screen_width(),native_render_height(),native_storage_width,native_storage_height};
        entry=target_cache_find(&cache_key);
        if (entry) return entry;
    }
    surface_dimensions(surface,&width,&height,&depth);
    /* The secondary color target is sized from the screen's own storage. */
    BOOL secondary=!depth && width==HALO_METAL_RENDER_SECONDARY_WIDTH && height==HALO_METAL_RENDER_SECONDARY_HEIGHT;
    unsigned long scaled_width=secondary ? (unsigned long)halo_screen_width():width;
    unsigned long scaled_height=secondary ? HALO_METAL_RENDER_LOGICAL_HEIGHT:height;
    struct halo_metal_render_dimensions dimensions;
    if (native_render_height()) {
        require_status("native target dimensions",halo_metal_render_target_dimensions(scaled_width,scaled_height,
            halo_screen_width(),native_render_height(),&dimensions));
    } else {
        if (!native_storage_width || !native_storage_height)
            native_fail("native backing not initialized",HALO_METAL_INVALID);
        require_status("native target dimensions",halo_metal_render_native_target_dimensions(scaled_width,scaled_height,
            halo_screen_width(),native_storage_width,native_storage_height,&dimensions));
    }
    if (secondary)
        require_status("native secondary target dimensions",
            halo_metal_render_secondary_target_dimensions(&dimensions,&dimensions));
    for (entry=resource_lookup_first(surface->Data);entry;entry=resource_lookup_next(entry))
        if ((entry->usage&HALO_METAL_RENDER_TARGET) && entry->data==surface->Data &&
            entry->format_word==surface->Format && entry->size_word==surface->Size &&
            entry->storage_width==dimensions.storage_width && entry->storage_height==dimensions.storage_height &&
            entry->scale_mode==dimensions.scale_mode) {
                if (texture_cache_enabled) target_cache_store(&cache_key,entry);
                return entry;
            }
    entry=calloc(1,sizeof(*entry));
    if (!entry) native_fail("allocate render target",HALO_METAL_MEMORY);
    entry->data=surface->Data;entry->format_word=surface->Format;entry->size_word=surface->Size;
    xgpu_texture_describe(surface->Format,surface->Size,&entry->description);
    if (entry->description.cube_map || entry->description.depth!=1)
        native_fail("render target type",HALO_METAL_UNSUPPORTED);
    entry->description.levels=1;
    entry->storage_width=dimensions.storage_width;entry->storage_height=dimensions.storage_height;
    entry->scale_mode=dimensions.scale_mode;
    entry->format=depth ? HALO_METAL_DEPTH32_STENCIL8 : HALO_METAL_BGRA8;
    entry->usage=HALO_METAL_SHADER_READ|HALO_METAL_RENDER_TARGET;
    resource_create(entry);
    /* Fresh D3D attachment storage is undefined. Establish a deterministic
       zero allocation so untouched planes can safely be loaded by Metal.
       This uses no reference framebuffer or captured after-draw pixels. */
    target_storage_initialize(entry);
    resource_insert(entry);
    if (texture_cache_enabled) target_cache_store(&cache_key,entry);
    return entry;
}
static struct native_resource *rendered_alias(DWORD data) {
    struct native_resource *entry,*best=NULL;
    for (entry=resource_lookup_first(data);entry;entry=resource_lookup_next(entry))
        if (entry->data==data && (entry->usage&HALO_METAL_RENDER_TARGET) &&
            entry->format!=HALO_METAL_DEPTH32_STENCIL8 && (!best || entry->last_rendered>best->last_rendered)) best=entry;
    return best;
}
static uint64_t rendered_serial_next(void) {
    if (device.resource_serial==UINT64_MAX) native_fail("render content serial overflow",HALO_METAL_MEMORY);
    return ++device.resource_serial;
}
/* Presentation enhancement only: retain original draw state, visibility
   results, depth and stencil. The host filters an immutable copy of this
   player's world viewport; subsequent original HUD draws remain unfiltered. */
void halo_metal_antialias_before_hud(long left,long top,long right,long bottom) {
    if (!device.antialiasing_enabled || !device.ready) return;
    if (!(transport.reply.capabilities&HALO_METAL_CAP_FXAA))
        native_fail("pre-HUD anti-aliasing capability",HALO_METAL_UNSUPPORTED);
    if (device.visibility_test_active || !device.render_target)
        native_fail("pre-HUD anti-aliasing target state",HALO_METAL_INVALID);
    struct native_resource *target=target_get(device.render_target);
    if (target->format!=HALO_METAL_BGRA8 || left<0 || top<0 || right<left || bottom<top ||
        (uint64_t)right>target->description.width || (uint64_t)bottom>target->description.height)
        native_fail("pre-HUD anti-aliasing viewport",HALO_METAL_INVALID);
    if (left==right || top==bottom) return;
    struct halo_metal_render_dimensions dimensions=resource_dimensions(target);
    struct halo_metal_render_edges edges={left,top,right,bottom};
    struct halo_metal_render_rectangle rectangle;
    require_status("scale pre-HUD anti-aliasing viewport",
        halo_metal_render_scale_rectangle(&dimensions,&edges,&rectangle));
    if (!rectangle.width || !rectangle.height) return;
    if (device.antialias_passes==UINT64_MAX || device.resource_serial==UINT64_MAX)
        native_fail("pre-HUD anti-aliasing counter overflow",HALO_METAL_MEMORY);
    struct halo_metal_fxaa command={0};command.command.opcode=HALO_METAL_FXAA;
    command.source=target->ref;command.x=rectangle.x;command.y=rectangle.y;
    command.width=rectangle.width;command.height=rectangle.height;
    packet_begin(sizeof(command),NULL,0);command_append(&command,sizeof(command));packet_finish();
    target->last_rendered=rendered_serial_next();device.antialias_passes++;
}
static void backbuffer_color_copy(struct native_resource *source,
    struct native_resource *destination,uint32_t width,uint32_t height) {
    if (!(transport.reply.capabilities&HALO_METAL_CAP_COPY_SUBRESOURCE))
        native_fail("indexed back-buffer copy capability",HALO_METAL_UNSUPPORTED);
    if (!source || !destination || source->ref.id==destination->ref.id ||
        source->format!=HALO_METAL_BGRA8 || destination->format!=source->format ||
        !width || !height || width>source->storage_width || height>source->storage_height ||
        width>destination->storage_width || height>destination->storage_height)
        native_fail("indexed back-buffer copy extent",HALO_METAL_INVALID);
    struct halo_metal_copy_subresource command={0};
    command.command.opcode=HALO_METAL_COPY_SUBRESOURCE;
    command.source=source->ref;command.destination=destination->ref;
    command.width=width;command.height=height;command.planes=HALO_METAL_COLOR;
    packet_begin(sizeof(command),NULL,0);command_append(&command,sizeof(command));packet_finish();
    destination->last_rendered=rendered_serial_next();
}
static void backbuffer_history_advance(struct native_resource *back) {
    if (!(transport.reply.capabilities&HALO_METAL_CAP_COPY_SUBRESOURCE))
        native_fail("indexed back-buffer history capability",HALO_METAL_UNSUPPORTED);
    struct native_resource *history=target_get(&device.history_buffer);
    if (back->description.width!=history->description.width ||
        back->description.height!=history->description.height ||
        back->storage_width!=history->storage_width || back->storage_height!=history->storage_height ||
        back->scale_mode!=history->scale_mode)
        native_fail("indexed back-buffer history dimensions",HALO_METAL_INVALID);
    /* The source loading screen clears0 before requesting-1. History must
       therefore advance at every Present, including before its first use.
       No physical Xbox buffer rotation or display callback is inferred. */
    backbuffer_color_copy(back,history,back->storage_width,back->storage_height);
}
static void native_history_sample_retire(void) {
    if (!history_sample_override) return;
    struct native_resource **link=&resources;
    while (*link && *link!=history_sample_override) link=&(*link)->next;
    if (!*link) native_fail("previous resolution history ownership",HALO_METAL_INVALID);
    struct native_resource *previous=*link;
    resource_delete(previous);
    packet_flush(NATIVE_FLUSH_RESIZE);
    resource_cache_remove(previous);
    *link=previous->next;history_sample_override=NULL;
    free(previous->mip_copy_cache);free(previous);
}
static void native_resolution_commit(void) {
    if (!device.ready || device.immediate_active || device.visibility_test_active || history_sample_override) return;
    uint32_t height=requested_render_height();
    uint32_t logical_width=(uint32_t)halo_screen_width();
    struct halo_metal_render_dimensions dimensions;
    int status=height ? halo_metal_render_target_dimensions(logical_width,SCREEN_HEIGHT,
        logical_width,height,&dimensions):native_storage_dimensions(logical_width,&dimensions);
    /* A minimized drawable cannot provide Native backing yet. Keep rendering
       with the accepted previous storage until valid dimensions are available. */
    if (status) return;
    struct native_resource *back=target_get(&device.back_buffer);
    BOOL replace=back->storage_width!=dimensions.storage_width ||
        back->storage_height!=dimensions.storage_height || back->scale_mode!=dimensions.scale_mode;
    if (!replace && height==native_render_height()) return;
    if (replace) {
        packet_flush(NATIVE_FLUSH_RESIZE);
        history_sample_override=target_get(&device.history_buffer);
        struct halo_metal_render_dimensions secondary;
        require_status("native secondary target dimensions",
            halo_metal_render_secondary_target_dimensions(&dimensions,&secondary));
        for (struct native_resource *entry=resources;entry;entry=entry->next) {
            if (!(entry->usage&HALO_METAL_RENDER_TARGET) || entry==history_sample_override) continue;
            /* The secondary color target follows the screen's pixels per unit. */
            const struct halo_metal_render_dimensions *scaled=
                entry->description.width==logical_width && entry->description.height==SCREEN_HEIGHT ? &dimensions:
                entry->format==HALO_METAL_BGRA8 && entry->description.width==HALO_METAL_RENDER_SECONDARY_WIDTH &&
                    entry->description.height==HALO_METAL_RENDER_SECONDARY_HEIGHT ? &secondary:NULL;
            if (!scaled) continue;
            /* Retain every original alias signature, including color views of
               the depth-buffer address. Textures resolve before attachments. */
            resource_delete(entry);
            entry->storage_width=scaled->storage_width;entry->storage_height=scaled->storage_height;
            entry->scale_mode=scaled->scale_mode;entry->last_rendered=0;
            resource_create(entry);target_storage_initialize(entry);
        }
        packet_flush(NATIVE_FLUSH_RESIZE);
    }
    render_height=height;render_settings_initialized=TRUE;
    native_storage_width=height ? 0:dimensions.storage_width;
    native_storage_height=height ? 0:dimensions.storage_height;
    screen_scale[0]=(float)dimensions.storage_width/logical_width;
    screen_scale[1]=(float)dimensions.storage_height/SCREEN_HEIGHT;
    platform_log("Native resolution applied: %ux%u storage, %ux%d logical, height %u, frame %lu",
        dimensions.storage_width,dimensions.storage_height,logical_width,SCREEN_HEIGHT,height,device.frame);
}
#ifndef HALO_ANDROID
static void backbuffer_surfaces_resize(unsigned long width,unsigned long height) {
    unsigned long old_width,old_height;BOOL depth;
    surface_dimensions(&device.history_buffer,&old_width,&old_height,&depth);
    if (width==old_width && height==old_height) return;
    if (!width || width>SCREEN_MAXIMUM_WIDTH || height!=SCREEN_HEIGHT)
        native_fail("indexed back-buffer resize dimensions",HALO_METAL_UNSUPPORTED);
    if (!(transport.reply.capabilities&HALO_METAL_CAP_COPY_SUBRESOURCE))
        native_fail("indexed back-buffer resize capability",HALO_METAL_UNSUPPORTED);
    /* Finish old-size writes before changing metadata. Keep header/Data
       identities stable; transfer the exact common pixel rectangle only. */
    packet_flush(NATIVE_FLUSH_RESIZE);
    struct native_resource *previous=target_get(&device.history_buffer);
    d3d8_surface_resize(&device.back_buffer,D3DFMT_LIN_A8R8G8B8,width,height);
    d3d8_surface_resize(&device.history_buffer,D3DFMT_LIN_A8R8G8B8,width,height);
    d3d8_surface_resize(&device.depth_buffer,D3DFMT_LIN_D24S8,width,height);
    struct native_resource *history=target_get(&device.history_buffer);
    /* A cached backing for a previously used shape can contain old pixels.
       Explicit zero allocation for the resized image prevents exposing
       those bytes when growing again; no stretch or filtered copy occurs. */
    struct halo_metal_clear clear={0};
    clear.command.opcode=HALO_METAL_CLEAR;clear.color=history->ref;
    clear.planes=HALO_METAL_COLOR;clear.width=history->storage_width;clear.height=history->storage_height;
    packet_begin(sizeof(clear),NULL,0);command_append(&clear,sizeof(clear));packet_finish();
    history->last_rendered=rendered_serial_next();
    if ((uint64_t)previous->storage_height*history->description.height !=
        (uint64_t)history->storage_height*previous->description.height)
        native_fail("indexed back-buffer resize scale",HALO_METAL_UNSUPPORTED);
    struct halo_metal_render_dimensions dimensions=resource_dimensions(previous);
    struct halo_metal_render_edges edges={0,0,width<old_width ? width:old_width,
        height<old_height ? height:old_height};
    struct halo_metal_render_rectangle rectangle;
    require_status("indexed back-buffer resize rectangle",halo_metal_render_scale_rectangle(&dimensions,&edges,&rectangle));
    backbuffer_color_copy(previous,history,rectangle.width,rectangle.height);
}
#endif
static BOOL rendered_mip_copy_matches(const struct halo_metal_mip_composite_copy *cached,
    const struct halo_metal_mip_composite_copy *copy) {
    /* Compare fields, not padding. A resource/address reuse or one-level
       rewrite must copy again even when every other level is unchanged. */
    return cached->source.id==copy->source.id && cached->source.generation==copy->source.generation &&
        cached->source_content_version==copy->source_content_version &&
        cached->source_physical_data==copy->source_physical_data &&
        cached->source_mip==copy->source_mip && cached->source_slice==copy->source_slice &&
        cached->destination_mip==copy->destination_mip && cached->destination_slice==copy->destination_slice &&
        cached->width==copy->width && cached->height==copy->height;
}
static struct native_resource *rendered_mip_composite(DWORD data,
    const struct xgpu_texture_description *original) {
    struct halo_metal_mip_composite_request request={0};
    struct halo_metal_mip_composite_plan plan;
    unsigned long target_count=0;
    if (!(transport.reply.capabilities&HALO_METAL_CAP_COPY_SUBRESOURCE))
        native_fail("rendered mip copy capability",HALO_METAL_UNSUPPORTED);
    if (original->levels>HALO_METAL_MIP_COMPOSITE_MAX_LEVELS)
        native_fail("rendered mip level count",HALO_METAL_UNSUPPORTED);
    request.key=(struct halo_metal_mip_composite_key){data,original->width,original->height,original->levels};
    request.storage_format=HALO_METAL_BGRA8;
    for (unsigned long mip=0;mip<=original->levels;mip++)
        request.level_offsets[mip]=xgpu_texture_level_offset(original,mip);
    for (struct native_resource *entry=resources;entry;entry=entry->next)
        if ((entry->usage&HALO_METAL_RENDER_TARGET) && entry->format!=HALO_METAL_DEPTH32_STENCIL8) target_count++;
    if (target_count>HALO_METAL_MIP_COMPOSITE_MAX_TARGETS)
        native_fail("rendered mip target count",HALO_METAL_UNSUPPORTED);
    struct halo_metal_mip_composite_target *targets=calloc(target_count ? target_count:1,sizeof(*targets));
    if (!targets) native_fail("allocate rendered mip plan",HALO_METAL_MEMORY);
    unsigned long index=0;
    for (struct native_resource *entry=resources;entry;entry=entry->next) {
        if (!(entry->usage&HALO_METAL_RENDER_TARGET) || entry->format==HALO_METAL_DEPTH32_STENCIL8) continue;
        const struct xgpu_texture_description *d=&entry->description;
        targets[index++]=(struct halo_metal_mip_composite_target){entry->ref,entry->data,
            d->width,d->height,entry->storage_width,entry->storage_height,d->levels,HALO_METAL_TEXTURE_2D,entry->format,entry->usage,
            1,entry->last_rendered,entry->last_rendered};
    }
    int status=halo_metal_mip_composite_plan(&request,targets,target_count,&plan);
    free(targets);
    require_status("plan original rendered mip levels",status);
    struct native_resource *composite;
    for (composite=resources;composite;composite=composite->next)
        if (composite->mip_composite && composite->data==data &&
            composite->description.width==original->width && composite->description.height==original->height &&
            composite->description.levels==original->levels) break;
    if (!composite) {
        composite=calloc(1,sizeof(*composite));
        if (!composite) native_fail("allocate rendered mip composite",HALO_METAL_MEMORY);
        composite->mip_copy_cache=calloc(plan.copy_count,sizeof(*composite->mip_copy_cache));
        if (!composite->mip_copy_cache) native_fail("allocate rendered mip copy cache",HALO_METAL_MEMORY);
        composite->data=data;composite->description=*original;
        composite->format=plan.storage_format;composite->usage=HALO_METAL_SHADER_READ;composite->mip_composite=TRUE;
        resource_create(composite);resource_insert(composite);
        platform_log("Native rendered mip composite: Data %08lx %lux%lu levels %lu, independent original targets",
            data,original->width,original->height,original->levels);
    }
    /* The complete planner above still validates every original level, even
       on a cache hit. Copy changed authored levels in their original order
       before attachment binding; unchanged destination texels remain exact.
       A full-chain mip generator would overwrite independently rendered data. */
    for (uint32_t mip=0;mip<plan.copy_count;mip++) {
        const struct halo_metal_mip_composite_copy *copy=&plan.copies[mip];
        if (rendered_mip_copy_matches(&composite->mip_copy_cache[mip],copy)) continue;
        struct halo_metal_copy_subresource command={0};
        command.command.opcode=HALO_METAL_COPY_SUBRESOURCE;
        command.source=copy->source;command.destination=composite->ref;
        command.source_mip=copy->source_mip;command.source_slice=copy->source_slice;
        command.destination_mip=copy->destination_mip;command.destination_slice=copy->destination_slice;
        command.width=copy->width;command.height=copy->height;command.planes=HALO_METAL_COLOR;
        packet_begin(sizeof(command),NULL,0);command_append(&command,sizeof(command));packet_finish();
    }
    /* Publish freshness only after the ordered copy commands have all been
       appended. Synchronous packet failures terminate rendering; subsequent
       draws/clears change source versions before another binding is resolved. */
    memcpy(composite->mip_copy_cache,plan.copies,plan.copy_count*sizeof(*composite->mip_copy_cache));
    return composite;
}
static unsigned long palette_hash(const D3DCOLOR *palette) {
    unsigned long hash=2166136261UL;
    if (palette) for (unsigned i=0;i<256;i++) hash=(hash^palette[i])*16777619UL;
    return palette ? hash : 0;
}
/* One immutable native GPU texture per embedded HUD sheet, independent of the
 * map's source address. Each source still has to pass its tag/size/CRC check.
 * Only an enabled, matching HUD bitmap reaches this allocation/upload path. */
static struct native_resource *hud_texture_get(long asset,D3DBaseTexture *texture,unsigned long source_bytes) {
    struct native_resource *entry;
    if (texture_cache_enabled && !resource_index_ready) resource_cache_rebuild();
    for (entry=texture_cache_enabled ? hud_resource_buckets[hud_resource_bucket(asset)]:resources;
        entry;entry=texture_cache_enabled ? entry->hud_cache_next:entry->next)
        if (entry->description.hires && !entry->text_atlas && entry->hud_asset==asset) return entry;
    unsigned long width=0,height=0;
    unsigned char *pixels=metal_art_pixels(asset,&width,&height);
    if (!pixels) return NULL;
    if (!width || !height || width>8192 || height>8192) {
        platform_log("Native high-res HUD: invalid dimensions %lux%lu for asset %ld; original bitmap used",
            width,height,asset);
        free(pixels);return NULL;
    }
    uint32_t bytes=(uint32_t)(width*height*4),upload_end,payloads[]={bytes};
    require_status("largest high-res HUD mip reservation",halo_metal_packet_room(
        sizeof(struct halo_metal_packet),transport.capacity,sizeof(struct halo_metal_upload_ex),
        payloads,1,&upload_end));
    entry=calloc(1,sizeof(*entry));
    if (!entry) native_fail("allocate high-res HUD cache",HALO_METAL_MEMORY);
    entry->hud_asset=asset;
    entry->description=(struct xgpu_texture_description){.format=D3DFMT_A8R8G8B8,
        .width=width,.height=height,.depth=1,.levels=1,.hires=TRUE,
        .hires_coverage=hud_hires_override_coverage(asset)};
    for (unsigned long largest=width>height ? width:height;largest>1;largest>>=1)
        entry->description.levels++;
    entry->format=HALO_METAL_RGBA8;entry->usage=HALO_METAL_SHADER_READ;
    resource_create(entry);
    uint32_t mip_width=(uint32_t)width,mip_height=(uint32_t)height;
    for (uint32_t mip=0;mip<entry->description.levels;mip++) {
        struct halo_metal_upload_ex upload={0};
        upload.command.opcode=HALO_METAL_UPLOAD_EX;upload.resource=entry->ref;
        upload.mip=mip;upload.width=mip_width;upload.height=mip_height;upload.depth=1;
        upload.bytes_per_row=mip_width*4;upload.bytes_per_image=mip_width*mip_height*4;
        upload.data_size=upload.bytes_per_image;upload.plane=HALO_METAL_COLOR;
        uint32_t mip_payloads[]={upload.data_size};
        packet_begin(sizeof(upload),mip_payloads,1);uint32_t offset=command_append(&upload,sizeof(upload));
        payload_append(offset,offsetof(struct halo_metal_upload_ex,data_offset),pixels,upload.data_size);
        packet_finish();
        if (mip+1<entry->description.levels) {
            metal_hud_mip_reduce_rgba(pixels,mip_width,mip_height);
            mip_width=mip_width>1 ? mip_width/2:1;mip_height=mip_height>1 ? mip_height/2:1;
        }
    }
    free(pixels);resource_insert(entry);
    platform_log("Native high-res HUD: asset %ld uploaded %lux%lu, %lu mip levels",
        asset,width,height,entry->description.levels);
    return entry;
}
/* The registered text placeholder carries the game's logical atlas UVs, not
 * rasterized glyph pixels. Resolve it before any authored-memory access. Each
 * revision becomes immutable packet bytes before the draw that samples it;
 * ordered upload/draw commands also preserve earlier draws if the CPU atlas
 * is reset or gains more glyphs later in this same frame. */
static struct native_resource *text_texture_get(unsigned long data) {
    struct native_resource *entry=text_atlas_resource;
    struct text_hires_atlas_pixels atlas;
    if (!text_hires_atlas_pixels_since(data,entry ? entry->text_revision:0,&atlas)) return NULL;
    if (!atlas.rgba || !atlas.width || !atlas.height || !atlas.revision ||
        atlas.width>8192 || atlas.height>8192 || atlas.dirty_top>atlas.height ||
        atlas.dirty_bottom>atlas.height || (atlas.dirty_bottom && atlas.dirty_top>=atlas.dirty_bottom))
        native_fail("high-res text atlas metadata",HALO_METAL_INVALID);
    BOOL allocate=!entry || entry->description.width!=atlas.width || entry->description.height!=atlas.height;
    if (!allocate && entry->text_revision==atlas.revision) return entry;
    /* The first upload initializes the whole GPU image. Later uploads copy
     * only rows changed since this resource's revision, without consuming a
     * second backend's dirty state. Atlas resets stamp every row as changed. */
    uint32_t top=allocate ? 0:(uint32_t)atlas.dirty_top;
    uint32_t bottom=allocate ? (uint32_t)atlas.height:(uint32_t)atlas.dirty_bottom;
    uint32_t size=bottom>top ? (uint32_t)(atlas.width*(bottom-top)*4):0;
    uint32_t end,payloads[]={size};
    if (size) require_status("high-res text atlas reservation",halo_metal_packet_room(
        sizeof(struct halo_metal_packet),transport.capacity,sizeof(struct halo_metal_upload_ex),payloads,1,&end));
    if (allocate) {
        entry=calloc(1,sizeof(*entry));
        if (!entry) native_fail("allocate high-res text cache",HALO_METAL_MEMORY);
        entry->text_atlas=TRUE;entry->hud_asset=-1;
        entry->description=(struct xgpu_texture_description){.format=D3DFMT_A8R8G8B8,
            .width=atlas.width,.height=atlas.height,.depth=1,.levels=1,.hires=TRUE};
        /* Coverage is already the RGBA alpha channel, as with stock glyphs.
         * No HUD meter coverage transform or texture-channel swizzle applies. */
        entry->format=HALO_METAL_RGBA8;entry->usage=HALO_METAL_SHADER_READ;
        resource_create(entry);resource_insert(entry);
        text_atlas_resource=entry;
    }
    if (size) {
        struct halo_metal_upload_ex upload={0};
        upload.command.opcode=HALO_METAL_UPLOAD_EX;upload.resource=entry->ref;
        upload.y=top;upload.width=(uint32_t)atlas.width;upload.height=bottom-top;upload.depth=1;
        upload.bytes_per_row=upload.width*4;upload.bytes_per_image=size;
        upload.data_size=size;upload.plane=HALO_METAL_COLOR;
        packet_begin(sizeof(upload),payloads,1);uint32_t offset=command_append(&upload,sizeof(upload));
        payload_append(offset,offsetof(struct halo_metal_upload_ex,data_offset),
            atlas.rgba+(size_t)top*upload.bytes_per_row,size);
        packet_finish();
    }
    entry->text_revision=atlas.revision;
    if (allocate) platform_log("Native high-res text: atlas %lux%lu uploaded, %.3f pixels per logical unit",
        atlas.width,atlas.height,halo_screen_pixel_scale());
    return entry;
}
struct custom_edition_texels
{
	unsigned long address;
	unsigned char channel_order;
	int normalized;
};

static struct custom_edition_texels *custom_edition_texels;
static unsigned long custom_edition_texel_count;
static unsigned long custom_edition_texel_capacity;

static int custom_edition_hud_meter_active;

void halo_custom_edition_hud_meter(int active)
{
	custom_edition_hud_meter_active = active;
}

/* the order of the texels at address */
static unsigned char custom_edition_texels_order(unsigned long address)
{
	unsigned long index;

	for (index = 0; index < custom_edition_texel_count; index++)
	{
		if (custom_edition_texels[index].address == address)
			return custom_edition_texels[index].channel_order;
	}
	return _custom_edition_channels_xbox;
}

void halo_custom_edition_texels_register(const void *texels, unsigned char channel_order, int normalized)
{
	unsigned long address = (unsigned long)texels;
	unsigned long index;

	xgpu_texture_lookups_changed();
	if (channel_order >= NUMBER_OF_CUSTOM_EDITION_CHANNEL_ORDERS)
		channel_order = _custom_edition_channels_xbox;
	for (index = 0; index < custom_edition_texel_count && custom_edition_texels[index].address != address; index++)
	{
	}
	if (index < custom_edition_texel_count)
	{
		if (channel_order == _custom_edition_channels_xbox && !normalized)
			custom_edition_texels[index] = custom_edition_texels[--custom_edition_texel_count];
		else
		{
			custom_edition_texels[index].channel_order = channel_order;
			custom_edition_texels[index].normalized = normalized;
		}
	}
	else if (channel_order != _custom_edition_channels_xbox || normalized)
	{
		if (custom_edition_texel_count == custom_edition_texel_capacity)
		{
			unsigned long capacity = custom_edition_texel_capacity ? custom_edition_texel_capacity * 2 : 64;
			struct custom_edition_texels *grown = realloc(custom_edition_texels, capacity * sizeof(*grown));

			if (!grown)
			{
				platform_log("no memory to list the texels at %08lx: they are sampled in Halo PC's channel order",
					address);
				return;
			}
			custom_edition_texels = grown;
			custom_edition_texel_capacity = capacity;
		}
		custom_edition_texels[custom_edition_texel_count].address = address;
		custom_edition_texels[custom_edition_texel_count].channel_order = channel_order;
		custom_edition_texels[custom_edition_texel_count].normalized = normalized;
		custom_edition_texel_count++;
	}
}

/* Existing callers register only channel order; replacing an address also
clears the CE coordinate convention previously associated with its pixels. */
void halo_custom_edition_texels_channels(const void *texels, unsigned char channel_order)
{
	halo_custom_edition_texels_register(texels, channel_order, FALSE);
}

static int custom_edition_texels_normalized(unsigned long address)
{
	unsigned long index;

	for (index = 0; index < custom_edition_texel_count; index++)
	{
		if (custom_edition_texels[index].address == address)
			return custom_edition_texels[index].normalized;
	}
	return FALSE;
}

void halo_custom_edition_texels_forget(void)
{
	xgpu_texture_lookups_changed();
	custom_edition_hud_meter_active = 0;
	free(custom_edition_texels);
	custom_edition_texels = NULL;
	custom_edition_texel_count = 0;
	custom_edition_texel_capacity = 0;
}


static struct native_resource *texture_get(D3DBaseTexture *texture,D3DPalette *palette,unsigned stage) {
    long menu=metal_menu_find(texture->Data);
    if (menu>=0) {
        struct native_resource *art=hud_texture_get(-1-menu,texture,0);
        if (art) return art;
    }
    long placeholder=metal_placeholder_asset(texture->Data);
    if (placeholder>=0) {
        struct native_resource *sheet=hud_texture_get(placeholder,texture,0);
        if (sheet) return sheet;
    }
    struct native_resource *text=text_texture_get(texture->Data);
    if (text) return text;
    struct native_resource *entry=rendered_alias(texture->Data);
    /* Device-owned indexed history is GPU storage even before its first
       Present. Resolve/initialize it without uploading undefined CPU bytes
       or taking a new snapshot of the current drawing surface. */
    if (texture->Data==device.history_buffer.Data)
        entry=history_sample_override ? history_sample_override:target_get(&device.history_buffer);
    struct xgpu_texture_description original;
    if (entry) {
        xgpu_texture_describe(texture->Format,texture->Size,&original);
        if (!original.linear && !original.cube_map && original.depth==1 && original.levels>1 &&
            original.width==entry->description.width && original.height==entry->description.height)
            return rendered_mip_composite(texture->Data,&original);
        if (original.depth!=1) native_fail("rendered volume alias",HALO_METAL_UNSUPPORTED);
        return entry;
    }
    unsigned long external_size=0;
    const void *pixels=texture->Data==0xffffffffUL ?
        metal_mcc_pixels((const DWORD *)texture,&external_size) :
        android_ce_texture_pixels(texture,&external_size);
    BOOL external=pixels!=NULL;
    DWORD key=external ? (DWORD)texture : texture->Data;
    for (entry=resource_lookup_first(key);entry;entry=resource_lookup_next(entry))
        if (!(entry->usage&HALO_METAL_RENDER_TARGET) && !entry->mip_composite && !entry->description.hires && entry->data==key && entry->external==external &&
            entry->format_word==texture->Format && entry->size_word==texture->Size) break;
    if (texture_cache_enabled && entry) {
        original=entry->description;
        if (draw_diagnostics) texture_cache_statistics.authored_hits++;
    } else xgpu_texture_describe(texture->Format,texture->Size,&original);
    struct xgpu_texture_mip_layout layout;
    struct xgpu_texture_volume_mip_layout volume_layout;
    BOOL volume=((texture->Format&D3DFORMAT_DIMENSION_MASK)>>D3DFORMAT_DIMENSION_SHIFT)==3;
    int layout_status;
    if (volume && !(transport.reply.capabilities&HALO_METAL_CAP_VOLUME))
        native_fail("authored volume capability",HALO_METAL_UNSUPPORTED);
    if (texture_cache_enabled && entry && entry->authored_layout_valid) {
        layout=entry->authored_layout;
        if (volume) volume_layout=entry->authored_volume_layout;
        layout_status=0;
        if (draw_diagnostics) texture_cache_statistics.layout_hits++;
    } else if (volume) {
        if (draw_diagnostics) texture_cache_statistics.layout_plans++;
        layout_status=xgpu_texture_volume_mip_layout(texture->Format,texture->Size,0,0,
            _xgpu_texture_copy_bgra,&volume_layout);
        layout=volume_layout.mip;
    } else {
        if (draw_diagnostics) texture_cache_statistics.layout_plans++;
        layout_status=xgpu_texture_mip_layout(texture->Format,texture->Size,0,0,
            _xgpu_texture_copy_bgra,&layout);
    }
    if (layout_status) {
        platform_log("Native unsupported texture: stage %u Data %08lx Format %08lx Size %08lx; format %lu dimensions %lux%lux%lu levels %lu cube %lu linear %lu; PS modes %08lx",
            stage,texture->Data,texture->Format,texture->Size,original.format,
            original.width,original.height,original.depth,original.levels,
            (unsigned long)original.cube_map,(unsigned long)original.linear,
            D3D__RenderState[D3DRS_PSTEXTUREMODES]);
        const DWORD *state=D3D__TextureState[stage];
        platform_log("Native unsupported texture sampler: address %lu/%lu/%lu border %08lx filters %lu/%lu/%lu aniso %lu",
            state[D3DTSS_ADDRESSU],state[D3DTSS_ADDRESSV],state[D3DTSS_ADDRESSW],state[D3DTSS_BORDERCOLOR],
            state[D3DTSS_MINFILTER],state[D3DTSS_MAGFILTER],state[D3DTSS_MIPFILTER],state[D3DTSS_MAXANISOTROPY]);
        /* Preserve the actual failed volume bytes for diagnosis using the
           existing texture-dump setting. This is never a GPU fallback. */
        const char *dump_directory=config_string("debug.texture_dump_directory");
        if (*dump_directory && original.depth>1 && original.width<=512 && original.height<=512 &&
            original.depth<=512 && original.levels<=10 && !original.cube_map && !original.linear && !original.compressed) {
            unsigned long dump_bytes=xgpu_texture_face_size(&original);
            physical_span(texture->Data,dump_bytes);
            char dump_path[1024];
            int length=snprintf(dump_path,sizeof(dump_path),"%s/native-volume-%08lx-%08lx.bin",
                dump_directory,texture->Data,texture->Format);
            if (length>0 && (size_t)length<sizeof(dump_path)) {
                FILE *dump=fopen(dump_path,"wb");
                if (dump) {
                    size_t written=fwrite(PLATFORM_PHYSICAL_TO_VIRTUAL(texture->Data),1,dump_bytes,dump);
                    int close_status=fclose(dump);
                    platform_log("Native failed volume dump: %s bytes %lu/%lu close %d",dump_path,
                        (unsigned long)written,dump_bytes,close_status);
                }
            }
        }
        native_fail("original authored mip layout",layout_status);
    }
    uint32_t upload_end,largest_payload[]={layout.output_size};
    require_status("largest original mip reservation",halo_metal_packet_room(
        sizeof(struct halo_metal_packet),transport.capacity,sizeof(struct halo_metal_upload_ex),
        largest_payload,1,&upload_end));
    if (external) {
        if (layout.source_total_size>external_size) native_fail("registered texture bounds",HALO_METAL_UNSUPPORTED);
    } else {
        physical_span(texture->Data,layout.source_total_size);
        pixels=PLATFORM_PHYSICAL_TO_VIRTUAL(texture->Data);
    }
    const D3DCOLOR *colors=NULL;
    if (original.format==D3DFMT_P8 && palette && palette->Data) {
        physical_span(palette->Data,256*sizeof(D3DCOLOR));
        colors=PLATFORM_PHYSICAL_TO_VIRTUAL(palette->Data);
    }
    unsigned long hash=palette_hash(colors);
    unsigned long watched_address=(unsigned long)pixels;
    unsigned long generation=external ? 0:memory_watch_generation(watched_address,layout.source_total_size);
    BOOL fresh=entry==NULL;
    if (!entry) {
        entry=calloc(1,sizeof(*entry));
        if (!entry) native_fail("allocate texture cache",HALO_METAL_MEMORY);
        entry->data=key;entry->external=external;entry->format_word=texture->Format;entry->size_word=texture->Size;
        entry->description=original;
        entry->volume=volume;
        entry->format=texture_format(layout.format);entry->usage=HALO_METAL_SHADER_READ;
        resource_create(entry);resource_insert(entry);
    }
    if (texture_cache_enabled && !entry->authored_layout_valid) {
        entry->authored_layout=layout;
        if (volume) entry->authored_volume_layout=volume_layout;
        entry->authored_layout_valid=TRUE;
    }
    /* Protect before CRC validation as well as original uploads, so a later
     * source write invalidates this association on the next draw. A changed
     * or localized bitmap falls back to its authored pixels. */
    if (!entry->hud_checked || generation!=entry->hud_generation) {
        if (!external) memory_watch_protect(watched_address,layout.source_total_size);
        generation=external ? 0:memory_watch_generation(watched_address,layout.source_total_size);
        entry->hud_override=NULL;
        entry->channel_order=custom_edition_texels_order(watched_address);
        entry->normalized=original.linear && custom_edition_texels_normalized(watched_address);
        if (!volume && !original.cube_map && original.format!=D3DFMT_P8) {
            unsigned long level0_size=original.levels>1 ?
                xgpu_texture_level_offset(&original,1):xgpu_texture_face_size(&original);
            long asset=hud_hires_override_find(watched_address,original.width,original.height,level0_size);
            if (asset>=0) entry->hud_override=hud_texture_get(asset,texture,layout.source_total_size);
        }
        entry->hud_generation=generation;entry->hud_checked=TRUE;
    }
    if (entry->hud_override) return entry->hud_override;
    /* A bitmap whose HUD texture stood for it from the start has no pixels of
     * its own yet; they are uploaded when the texture no longer stands for it. */
    if (!fresh && entry->authored_uploaded && generation==entry->generation && hash==entry->palette_hash) return entry;
    /* Protect before copying; a racing guest write increments the generation,
       forcing another upload at the next use rather than being lost. */
    if (!external) memory_watch_protect(watched_address,layout.source_total_size);
    generation=external ? 0:memory_watch_generation(watched_address,layout.source_total_size);
    for (unsigned long face=0;face<layout.faces;face++) for (unsigned long mip=0;mip<original.levels;mip++) {
        if (volume) {
            require_status("authored volume mip layout",xgpu_texture_volume_mip_layout(texture->Format,texture->Size,
                face,mip,_xgpu_texture_copy_bgra,&volume_layout));
            layout=volume_layout.mip;
        } else require_status("authored mip layout",xgpu_texture_mip_layout(texture->Format,texture->Size,face,mip,
            _xgpu_texture_copy_bgra,&layout));
        void *bytes=malloc(layout.output_size);
        if (!bytes) native_fail("allocate authored mip copy",HALO_METAL_MEMORY);
        if (volume) require_status("copy original authored volume",xgpu_texture_volume_mip_copy(texture->Format,texture->Size,
            pixels,layout.source_total_size,colors,colors ? 256 : 0,
            face,mip,_xgpu_texture_copy_bgra,bytes,layout.output_size,&volume_layout));
        else require_status("copy original authored texture",xgpu_texture_mip_copy(texture->Format,texture->Size,
            pixels,layout.source_total_size,colors,colors ? 256 : 0,
            face,mip,_xgpu_texture_copy_bgra,bytes,layout.output_size,&layout));
        struct halo_metal_upload_ex upload={0};
        upload.command.opcode=HALO_METAL_UPLOAD_EX;upload.resource=entry->ref;
        upload.mip=mip;upload.slice=face;upload.width=layout.width;upload.height=layout.height;
        upload.depth=volume ? volume_layout.depth:1;upload.bytes_per_row=layout.output_row_pitch;
        upload.bytes_per_image=volume ? volume_layout.output_image_pitch:layout.output_size;
        upload.data_size=layout.output_size;upload.plane=HALO_METAL_COLOR;
        uint32_t payloads[]={layout.output_size};
        packet_begin(sizeof(upload),payloads,1);uint32_t offset=command_append(&upload,sizeof(upload));
        payload_append(offset,offsetof(struct halo_metal_upload_ex,data_offset),bytes,layout.output_size);
        packet_finish();free(bytes);
    }
    entry->generation=generation;entry->palette_hash=hash;entry->authored_uploaded=TRUE;
    return entry;
}
/* Between frames: an accepted Asset Quality is drawn from the next frame, so
 * every bitmap asks again whether a HUD texture stands for it. The textures
 * already made are kept. Adapted from OpenCE b9e393c00. */
void metal_menu_forget(long index) {
    struct native_resource **link=&resources;
    while (*link) {
        struct native_resource *entry=*link;
        if (entry->description.hires && !entry->text_atlas && entry->hud_asset==-1-index) {
            resource_delete(entry);
            *link=entry->next;
            resource_cache_remove(entry);
            free(entry);
            return;
        }
        link=&entry->next;
    }
}
void xgpu_texture_lookups_changed(void) {
    for (struct native_resource *entry=resources;entry;entry=entry->next) entry->hud_checked=FALSE;
}
static void hud_bindings_refresh(void) {
    static unsigned long seen;
    unsigned long changes=config_changes();
    if (changes==seen) return;
    seen=changes;
    for (struct native_resource *entry=resources;entry;entry=entry->next) entry->hud_checked=FALSE;
}
static BOOL program_matches(const struct native_program *entry,struct vertex_shader_object *vertex,uint32_t packed,
    const struct nv2a_pixel_shader_key *key,uint32_t alpha_border_mask,uint32_t volume_border_mask,uint32_t depth_contract,
    BOOL compact_vertices) {
    return entry->vertex==vertex && entry->packed_mask==packed && entry->alpha_border_mask==alpha_border_mask &&
        entry->depth_contract==depth_contract && entry->volume_border_mask==volume_border_mask &&
        entry->compact_vertices==(uint32_t)compact_vertices && !memcmp(&entry->key,key,sizeof(*key));
}
static uint32_t program_hash(struct vertex_shader_object *vertex,uint32_t packed,
    const struct nv2a_pixel_shader_key *key,uint32_t alpha_border_mask,uint32_t volume_border_mask,uint32_t depth_contract,
    BOOL compact_vertices) {
    _Static_assert(sizeof(*key)%sizeof(uint32_t)==0,"native program key words");
    const uint64_t identity=(uint64_t)(uintptr_t)vertex;
    const uint32_t words[]={(uint32_t)identity,(uint32_t)(identity>>32),packed,alpha_border_mask,
        volume_border_mask,depth_contract,(uint32_t)compact_vertices};
    uint32_t hash=UINT32_C(2166136261);
    for (size_t i=0;i<sizeof(words)/sizeof(words[0]);i++)
        hash=(hash^words[i])*UINT32_C(16777619);
    /* Match the complete key used by memcmp, including its initialized padding.
       memcpy reads each word without changing the key's aliasing contract. */
    for (size_t i=0;i<sizeof(*key);i+=sizeof(uint32_t)) {
        uint32_t word;memcpy(&word,(const unsigned char *)key+i,sizeof(word));
        hash=(hash^word)*UINT32_C(16777619);
    }
    /* Combiner flags occupy high word bits; mix them into the bucket index. */
    hash^=hash>>16;hash*=UINT32_C(0x7feb352d);
    hash^=hash>>15;hash*=UINT32_C(0x846ca68b);
    hash^=hash>>16;
    return hash;
}
static struct native_program *program_cache_find(struct vertex_shader_object *vertex,uint32_t packed,
    const struct nv2a_pixel_shader_key *key,uint32_t alpha_border_mask,uint32_t volume_border_mask,uint32_t depth_contract,
    BOOL compact_vertices) {
    if (last_program && program_matches(last_program,vertex,packed,key,alpha_border_mask,volume_border_mask,
        depth_contract,compact_vertices)) return last_program;
    uint32_t hash=program_hash(vertex,packed,key,alpha_border_mask,volume_border_mask,depth_contract,compact_vertices);
    for (struct native_program *entry=program_buckets[hash&(NATIVE_PROGRAM_BUCKETS-1)];entry;entry=entry->cache_next)
        if (entry->cache_hash==hash && program_matches(entry,vertex,packed,key,alpha_border_mask,volume_border_mask,
            depth_contract,compact_vertices)) { last_program=entry;return entry; }
    return NULL;
}
static void program_cache_insert(struct native_program *entry) {
    entry->cache_hash=program_hash(entry->vertex,entry->packed_mask,&entry->key,entry->alpha_border_mask,
        entry->volume_border_mask,entry->depth_contract,entry->compact_vertices);
    uint32_t bucket=entry->cache_hash&(NATIVE_PROGRAM_BUCKETS-1);
    entry->cache_next=program_buckets[bucket];program_buckets[bucket]=entry;
    /* Preserve process-lifetime ownership and original newest-first ordering. */
    entry->next=programs;programs=entry;last_program=entry;
}
static struct native_program *program_get(struct vertex_shader_object *vertex,uint32_t packed,
    const struct nv2a_pixel_shader_key *key, uint32_t alpha_border_mask,uint32_t volume_border_mask,uint32_t depth_contract,
    BOOL compact_vertices) {
    struct native_program *entry=program_cache_find(vertex,packed,key,alpha_border_mask,volume_border_mask,
        depth_contract,compact_vertices);
    if (entry) return entry;
    const BOOL diagnostics=config_boolean("debug.gpu_stats");
    const uint64_t translation_started=diagnostics ? monotonic_ns():0;
    char *vs=vertex==&fixed_function_vertex ? metal_fixed_function_vertex_to_msl():
        compact_vertices ? nv2a_vertex_shader_to_msl_compact(vertex->instructions,vertex->instruction_count,packed):
        nv2a_vertex_shader_to_msl(vertex->instructions,vertex->instruction_count,packed);
    struct nv2a_pixel_shader_msl_options options={volume_border_mask ? 3:2,
        depth_contract==METAL_DRAW_DEPTH_RAW_D24 ? XGPU_MSL_DEPTH_RAW_D24:XGPU_MSL_DEPTH_NONE,alpha_border_mask,volume_border_mask};
    char *ps=(alpha_border_mask || volume_border_mask || depth_contract) ?
        nv2a_pixel_shader_to_msl_with_options(key,&options):nv2a_pixel_shader_to_msl(key);
    if (!vs || !ps) {
        unsigned original_float_z=original_float_z_value();
        DWORD active_depth_format=device.depth_stencil ? device.depth_stencil->Format:0;
        DWORD active_depth_size=device.depth_stencil ? device.depth_stencil->Size:0;
        platform_log("Native unsupported NV2A program: vertex %u pixel %u instructions %lu packed %08x alpha-border %u; texture-modes %08lx samplers %u/%u/%u/%u combiner-count %08lx",
            vs!=NULL,ps!=NULL,vertex->instruction_count,packed,alpha_border_mask,key->texture_modes,
            key->sampler_type[0],key->sampler_type[1],key->sampler_type[2],key->sampler_type[3],
            key->combiner_state[D3DRS_PSCOMBINERCOUNT]);
        platform_log("Native failed program depth: original float-Z %u presentation AutoDepthStencilFormat %lu active Format %08lx Size %08lx; viewport %.9g/%.9g scale-Z %.9g offset-Z %.9g zsprite-c33 %.9g/%.9g/%.9g/%.9g c34 %.9g/%.9g/%.9g/%.9g",
            original_float_z,(unsigned long)device.presentation.AutoDepthStencilFormat,active_depth_format,active_depth_size,
            device.viewport.MinZ,device.viewport.MaxZ,device.viewport_scale[2],device.viewport_offset[2],
            device.constants[33][0],device.constants[33][1],device.constants[33][2],device.constants[33][3],
            device.constants[34][0],device.constants[34][1],device.constants[34][2],device.constants[34][3]);
        /* Failure-only original input preservation for the existing diagnostic
           setting. This does not supply replacement shader results. */
        const char *directory=config_string("debug.texture_dump_directory");
        if (*directory) {
            char path[1024];
            const DWORD metadata[]={1,original_float_z,(DWORD)device.presentation.AutoDepthStencilFormat,
                active_depth_format,active_depth_size,device.depth_stencil ? device.depth_stencil->Data:0};
            const void *data[6]={key,vertex->instructions,metadata,&device.viewport,device.viewport_scale,device.constants};
            const size_t sizes[6]={sizeof(*key),vertex->instruction_count*4*sizeof(DWORD),sizeof(metadata),
                sizeof(device.viewport),sizeof(device.viewport_scale)+sizeof(device.viewport_offset),sizeof(device.constants)};
            const char *names[6]={"pixel-key","vertex-words","original-depth-metadata","viewport","viewport-scale-offset","vertex-constants"};
            for (unsigned i=0;i<6;i++) {
                int length=snprintf(path,sizeof(path),"%s/native-program-frame%lu-%s.bin",directory,device.frame,names[i]);
                if (length<=0 || (size_t)length>=sizeof(path)) continue;
                FILE *file=fopen(path,"wb");
                if (!file) continue;
                size_t written=fwrite(data[i],1,sizes[i],file);
                int closed=fclose(file);
                platform_log("Native failed program dump: %s bytes %lu/%lu close %d",path,
                    (unsigned long)written,(unsigned long)sizes[i],closed);
            }
        }
        free(vs);free(ps);native_fail("translate original NV2A program",HALO_METAL_UNSUPPORTED);
    }
    entry=calloc(1,sizeof(*entry));
    if (!entry) native_fail("allocate native program",HALO_METAL_MEMORY);
    entry->vertex=vertex;entry->packed_mask=packed;entry->key=*key;entry->alpha_border_mask=alpha_border_mask;
    entry->depth_contract=depth_contract;
    entry->volume_border_mask=volume_border_mask;
    entry->compact_vertices=compact_vertices;
    entry->ref.id=next_program_id++;entry->ref.generation=1;
    struct halo_metal_program command={0};
    command.command.opcode=HALO_METAL_CREATE_PROGRAM;command.resource=entry->ref;
    command.vertex_compiler_contract=vertex==&fixed_function_vertex ? 0:1;
    /* Depth replacement and other finite guards require the safe
       floating-point contract. Keep it explicit in the program cache path. */
    command.fragment_compiler_contract=(depth_contract || strstr(ps,"isfinite")) ? 0:1;
    if (depth_contract && config_boolean("debug.gpu_stats"))
        platform_log("Native original D24 depth program %u: texture-modes %08lx alpha-border %u float-Z %u requested-format %lu target-format %08lx viewport %.9g/%.9g scale-Z %.9g offset-Z %.9g fragment-compiler %u",
            entry->ref.id,key->texture_modes,alpha_border_mask,original_float_z_value(),
            (unsigned long)device.presentation.AutoDepthStencilFormat,device.depth_stencil->Format,
            device.viewport.MinZ,device.viewport.MaxZ,device.viewport_scale[2],device.viewport_offset[2],
            command.fragment_compiler_contract);
    if (volume_border_mask && config_boolean("debug.gpu_stats"))
        platform_log("Native original volume border program %u: texture-modes %08lx volume-mask %u alpha-mask %u same-texture black/white sampler footprints",
            entry->ref.id,key->texture_modes,volume_border_mask,alpha_border_mask);
    command.vertex_source_size=strlen(vs);command.fragment_source_size=strlen(ps);
    const uint64_t translation_ns=diagnostics ? monotonic_ns()-translation_started:0;
    uint32_t payloads[]={command.vertex_source_size,command.fragment_source_size};
    packet_begin(sizeof(command),payloads,2);uint32_t offset=command_append(&command,sizeof(command));
    payload_append(offset,offsetof(struct halo_metal_program,vertex_source_offset),vs,command.vertex_source_size);
    payload_append(offset,offsetof(struct halo_metal_program,fragment_source_offset),ps,command.fragment_source_size);
    if (diagnostics)
        platform_log("Native program: frame %lu, sequence %llu, command-index %u, program %u, vertex-object %lu, vertex-handle %08lx, declaration-object %lu, loaded-slot %lu, instructions %lu, packed %08x, texture-modes %08lx, samplers %u/%u/%u/%u, alpha-border %u, volume-border %u, depth-contract %u, compilers %u/%u, sources %u/%u bytes, translation %llu ns",
            device.frame,(unsigned long long)transport.sequence,transport.command_count-1,entry->ref.id,vertex->id,
            vertex==&fixed_function_vertex ? 0:(unsigned long)(uintptr_t)vertex,
            device.vertex_shader ? device.vertex_shader->id:0,device.program_address,
            vertex->instruction_count,packed,key->texture_modes,
            key->sampler_type[0],key->sampler_type[1],key->sampler_type[2],key->sampler_type[3],
            alpha_border_mask,volume_border_mask,depth_contract,
            command.vertex_compiler_contract,command.fragment_compiler_contract,
            command.vertex_source_size,command.fragment_source_size,
            (unsigned long long)translation_ns);
    packet_finish();free(vs);free(ps);
    program_cache_insert(entry);return entry;
}
static uint32_t geometry_bucket(struct vertex_shader_object *declaration,const WORD *indices,
    const struct metal_vertex_index_plan *plan,uint32_t type,uint32_t count) {
    uintptr_t hash=((uintptr_t)declaration>>4)^((uintptr_t)indices>>2);
    hash^=(uintptr_t)plan->source_first*UINT32_C(2654435761);
    hash^=(uintptr_t)plan->source_count*UINT32_C(2246822519);
    hash^=(uintptr_t)type*UINT32_C(3266489917)^count;
    return (uint32_t)hash&(NATIVE_GEOMETRY_BUCKETS-1);
}
static size_t geometry_entry_bytes(const struct native_geometry *entry) {
    return (size_t)entry->vertex_bytes+entry->index_bytes+entry->source_index_bytes;
}
static void geometry_remove(struct native_geometry *entry) {
    uint32_t slot=(uint32_t)(entry-geometry_slots)+1;
    uint32_t bucket=geometry_bucket(entry->declaration,entry->source_indices,&entry->plan,entry->primitive,entry->count);
    uint32_t *link=&geometry_buckets[bucket];
    while (*link && *link!=slot) link=&geometry_slots[*link-1].next;
    if (*link!=slot) native_fail("geometry cache linkage",HALO_METAL_INVALID);
    if (entry->uploaded) {
        struct halo_metal_delete command={{HALO_METAL_DELETE_GEOMETRY,sizeof(command)},entry->ref};
        packet_begin(sizeof(command),NULL,0);command_append(&command,sizeof(command));packet_finish();
    }
    *link=entry->next;geometry_bytes-=geometry_entry_bytes(entry);
    free(entry->vertices);free(entry->indices);free(entry->original_indices);
    struct halo_metal_ref ref=entry->ref;
    memset(entry,0,sizeof(*entry));entry->ref=ref;
}
static struct native_geometry *geometry_find(D3DPRIMITIVETYPE type,uint32_t first,uint32_t count,
    const WORD *indices,uint32_t base,const struct metal_vertex_index_plan *plan,
    const struct metal_vertex_stream streams[16],uint32_t vertex_bytes) {
    if (geometry_clock==UINT64_MAX) return NULL;
    uint32_t slot=geometry_buckets[geometry_bucket(device.vertex_shader,indices,plan,type,count)];
    while (slot) {
        struct native_geometry *entry=&geometry_slots[slot-1];
        slot=entry->next;
        if (entry->declaration!=device.vertex_shader || entry->source_indices!=indices ||
            entry->primitive!=(uint32_t)type || entry->first!=first || entry->count!=count || entry->base!=base ||
            entry->vertex_bytes!=vertex_bytes || memcmp(&entry->plan,plan,sizeof(*plan))) continue;
        /* Identity is a lookup hint only. Verify actual source bytes on every
           draw, including a second draw in the same frame after a guest write.
           Metadata/fixed values and raw indices are part of the comparison. */
        int equal=metal_vertex_compact_matches(&device.vertex_shader->declaration,streams,device.attributes,
            plan->source_first,plan->source_count,entry->vertices,entry->vertex_bytes);
        if (equal<0) require_status("verify cached original streams",equal);
        if (equal && (!indices || metal_vertex_bytes_equal(indices,entry->original_indices,entry->source_index_bytes))) {
            entry->used=++geometry_clock;return entry;
        }
        geometry_remove(entry);return NULL;
    }
    return NULL;
}
static struct native_geometry *geometry_retain(D3DPRIMITIVETYPE type,uint32_t first,uint32_t count,
    const WORD *indices,uint32_t base,const struct metal_vertex_index_plan *plan,
    void *vertices,uint32_t vertex_bytes,void *rebased,uint32_t index_bytes,void *original) {
    size_t original_bytes=indices ? (size_t)count*2:0;
    size_t bytes=(size_t)vertex_bytes+index_bytes+original_bytes;
    // An inability to cache keeps the exact ordinary compact draw path.
    if (bytes>NATIVE_GEOMETRY_BYTES || geometry_clock==UINT64_MAX) return NULL;
    if (original_bytes && !original) return NULL;
    struct native_geometry *entry=NULL;
    for (;;) {
        struct native_geometry *oldest=NULL;
        for (uint32_t i=0;i<NATIVE_GEOMETRY_SLOTS;i++) {
            struct native_geometry *candidate=&geometry_slots[i];
            if (!candidate->vertices && candidate->ref.generation!=UINT32_MAX) {
                if (!entry) entry=candidate;
            } else if (candidate->vertices && (!oldest || candidate->used<oldest->used)) oldest=candidate;
        }
        if (entry && bytes<=NATIVE_GEOMETRY_BYTES-geometry_bytes) break;
        if (!oldest) return NULL;
        geometry_remove(oldest);
        if (oldest->ref.generation!=UINT32_MAX) entry=oldest;
    }
    uint32_t slot=(uint32_t)(entry-geometry_slots)+1;
    entry->ref.id=slot;entry->ref.generation++;
    entry->declaration=device.vertex_shader;entry->source_indices=indices;entry->plan=*plan;
    entry->primitive=type;entry->first=first;entry->count=count;entry->base=base;
    entry->vertices=vertices;entry->indices=rebased;entry->original_indices=original;
    entry->vertex_bytes=vertex_bytes;entry->index_bytes=index_bytes;entry->source_index_bytes=(uint32_t)original_bytes;
    entry->used=++geometry_clock;
    uint32_t bucket=geometry_bucket(entry->declaration,indices,plan,type,count);
    entry->next=geometry_buckets[bucket];geometry_buckets[bucket]=slot;geometry_bytes+=bytes;
    // The first draw uses its ordinary compact payload. Keep only a CPU
    // shadow until another draw verifies these exact bytes unchanged; dynamic
    // inputs that change every use never allocate private GPU buffers.
    return entry;
}
static void geometry_upload(struct native_geometry *entry) {
    if (entry->uploaded) native_fail("duplicate immutable geometry upload",HALO_METAL_INVALID);
    struct halo_metal_create_geometry command={{HALO_METAL_CREATE_GEOMETRY,sizeof(command)},entry->ref,
        entry->plan.source_count,entry->plan.index_count,device.vertex_shader->declaration.packed_mask,entry->vertex_bytes,0,0,{0,0}};
    uint32_t payloads[]={entry->vertex_bytes,entry->index_bytes};packet_begin(sizeof(command),payloads,2);
    uint32_t offset=command_append(&command,sizeof(command));
    payload_append(offset,offsetof(struct halo_metal_create_geometry,vertices_offset),entry->vertices,entry->vertex_bytes);
    payload_append(offset,offsetof(struct halo_metal_create_geometry,indices_offset),entry->indices,entry->index_bytes);
    packet_finish();entry->uploaded=TRUE;
}
static void draw_original(D3DPRIMITIVETYPE type,UINT first,UINT count,const WORD *indices,BOOL immediate) {
    if (!count || !device.ready) return;
    struct vertex_shader_object *vertex=device.fixed_function_selected ? &fixed_function_vertex:current_program();
    /* Match prepare_draw's pre-program startup path. A draw with no selected
       shader is rejected by the original frontend before any GPU operation. */
    if (!device.fixed_function_selected && (!vertex || !vertex->instructions || !device.vertex_shader)) return;
    if (device.fixed_function_selected && !immediate)
        native_fail("fixed-function stream/FVF draw is unsupported",HALO_METAL_UNSUPPORTED);
    uint64_t profile_started=draw_diagnostics ? monotonic_ns():0,profile_submitted=submit_wall_ns;
    if (draw_diagnostics && frame_phases.active && !frame_phases.first_draw)
        frame_phases.first_draw=profile_started;
    struct metal_vertex_index_plan plan;
    require_status("original primitive plan",metal_vertex_index_plan(type,indices,indices ? count*sizeof(WORD):0,
        count,first,indices ? device.base_vertex_index:0,&plan));
    if (plan.source_count>(HALO_METAL_MAX_PACKET-8192)/256 || !plan.index_count)
        native_fail("expanded original stream size",HALO_METAL_MEMORY);
    size_t expanded_bytes=(size_t)plan.source_count*256;
    size_t vertex_bytes=expanded_bytes,index_bytes=(size_t)plan.index_count*4;
    struct metal_vertex_stream streams[16]={0};
    BOOL compact_vertices=FALSE;
    if (!immediate) {
        for (unsigned i=0;i<16;i++) if (device.streams[i].data) {
            physical_span(device.streams[i].data,1);
            streams[i].pointer=PLATFORM_PHYSICAL_TO_VIRTUAL(device.streams[i].data);
            streams[i].byte_count=PLATFORM_CONTIGUOUS_SIZE-device.streams[i].data;
            streams[i].stride=device.streams[i].stride;
        }
        if (gpu_vertex_decode) {
            size_t compact_bytes;
            require_status("plan original compact streams",metal_vertex_compact_size(
                &device.vertex_shader->declaration,streams,plan.source_first,plan.source_count,&compact_bytes));
            /* Keep small draws on the comparison path when the metadata/span
               costs more than its expanded payload. Immediate data is already
               an owned register snapshot and needs no additional decoding. */
            if (compact_bytes<expanded_bytes) {
                vertex_bytes=compact_bytes;compact_vertices=TRUE;
            }
        }
    }
    /* Reject a command that cannot fit before resource/program preparation
       can submit any earlier batch. Both draw layouts begin payloads at448. */
    uint32_t draw_end,draw_payloads[]={vertex_bytes,index_bytes,
        sizeof(struct metal_draw_vertex_uniforms),sizeof(struct metal_draw_pixel_uniforms)};
    require_status("complete original draw reservation",halo_metal_packet_room(
        sizeof(struct halo_metal_packet),transport.capacity,compact_vertices ? sizeof(struct halo_metal_draw_compact):
        sizeof(struct halo_metal_draw_alpha_border),
        draw_payloads,4,&draw_end));
    /* Preserve acceptance of a single legacy draw near the hard limit: its
     * optional definition records may cost more than command-local uniforms. */
    BOOL shared_uniform_draw=uniform_cache_enabled &&
        !uniform_group_room(sizeof(struct halo_metal_packet),TRUE,TRUE,draw_payloads,2,&draw_end);
    struct native_geometry *geometry=compact_vertices && geometry_cache_enabled ?
        geometry_find(type,first,count,indices,indices ? device.base_vertex_index:0,&plan,streams,vertex_bytes):NULL;
    BOOL geometry_hit=geometry!=NULL;
    void *vertices=geometry ? geometry->vertices:malloc(vertex_bytes);
    void *rebased=geometry ? geometry->indices:malloc(index_bytes);
    void *original_indices=NULL;
    if (!geometry && compact_vertices && geometry_cache_enabled && indices) {
        original_indices=malloc((size_t)count*2);
        if (original_indices) memcpy(original_indices,indices,(size_t)count*2);
    }
    if (!vertices || !rebased) native_fail("original stream allocation",HALO_METAL_MEMORY);
    if (!geometry) require_status("original primitive indices",metal_vertex_indices(type,
        original_indices ? original_indices:indices,indices ? count*sizeof(WORD):0,
        count,first,indices ? device.base_vertex_index:0,rebased,index_bytes,&plan));
    uint32_t packed=immediate ? 0 : device.vertex_shader->declaration.packed_mask;
    if (geometry) { /* The verified immutable source snapshot is already owned. */ }
    else if (immediate) memcpy(vertices,device.immediate_vertices,vertex_bytes);
    else if (compact_vertices)
        require_status("snapshot original compact streams",metal_vertex_compact_pack(
            &device.vertex_shader->declaration,streams,device.attributes,plan.source_first,plan.source_count,
            vertices,vertex_bytes));
    else {
        require_status("fetch original registers",metal_vertex_fetch(&device.vertex_shader->declaration,streams,
            device.attributes,plan.source_first,plan.source_count,vertices,vertex_bytes));
    }
    if (draw_diagnostics) native_draw_phase(&profile_started,&profile_submitted,&draw_profile.expansion_ns);
    struct metal_draw_state_input input={0};
    struct metal_draw_state_output output;
    struct metal_draw_state_error error={0};
    struct nv2a_pixel_shader_key key;
    struct native_resource *bound[4]={0};
    input.render_state=(const uint32_t *)D3D__RenderState;
    input.texture_state=(const uint32_t (*)[32])D3D__TextureState;input.constants=device.constants;
    input.viewport_scale=device.viewport_scale;input.viewport_offset=device.viewport_offset;
    input.viewport[0]=device.viewport.X;input.viewport[1]=device.viewport.Y;
    input.viewport[2]=device.viewport.Width;input.viewport[3]=device.viewport.Height;
    input.viewport[4]=device.viewport.MinZ;input.viewport[5]=device.viewport.MaxZ;
    input.sample_count=1;input.screen_offset=UI_OFFSET;
    input.native_black_border=(transport.reply.capabilities&HALO_METAL_CAP_BLACK_BORDER)!=0;
    input.native_alpha_border=(transport.reply.capabilities&HALO_METAL_CAP_ALPHA_BORDER)!=0;
    input.native_volume=(transport.reply.capabilities&HALO_METAL_CAP_VOLUME)!=0;
    input.native_volume_border=(transport.reply.capabilities&HALO_METAL_CAP_VOLUME_BORDER)!=0;
    input.native_depth_contract=METAL_DRAW_DEPTH_RAW_D24;
    input.original_auto_depth_format=device.presentation.AutoDepthStencilFormat;
    input.depth_surface_format_word=device.depth_stencil ? device.depth_stencil->Format:0;
    input.floating_point_zbuffer=original_float_z_value();
    /* Match the original ordering: resolve render-to-texture aliases before
       binding the current attachments, because ripple composition may copy. */
    for (unsigned stage=0;stage<4;stage++) {
        unsigned mode=(D3D__RenderState[D3DRS_PSTEXTUREMODES]>>(stage*5))&31;
        D3DBaseTexture *texture=device.textures[stage];
        if (!texture || !texture->Data || mode==0 || mode==4 || mode==5 || mode==17) continue;
        bound[stage]=texture_get(texture,device.palettes[stage],stage);
        struct xgpu_texture_description original;
        xgpu_texture_describe(texture->Format,texture->Size,&original);
        struct xgpu_texture_description *d=&bound[stage]->description;
        input.textures[stage]=(struct metal_draw_texture){1,bound[stage]->volume ? _xgpu_sampler_3d:
            d->cube_map ? _xgpu_sampler_cube:_xgpu_sampler_2d,
            d->width,d->height,d->levels,original.linear && !bound[stage]->normalized,d->hires,d->hires_coverage};
        input.texture_depth[stage]=bound[stage]->volume ? d->depth:0;
    }
    struct native_resource *color=target_get(device.render_target);
    struct native_resource *depth=device.depth_stencil ? target_get(device.depth_stencil):NULL;
    input.target_width=color->description.width;input.target_height=color->description.height;
    input.has_depth=depth!=NULL;
    if (draw_diagnostics) native_draw_phase(&profile_started,&profile_submitted,&draw_profile.textures_ns);
    int status=metal_draw_state_pack(&input,&key,&output,&error);
    if (status) {
        platform_log("Native original draw state: %s stage %u state %u value %u",error.message,error.stage,error.state,error.value);
        const uint32_t metadata[]={1,packed,(uint32_t)vertex->instruction_count,
            (uint32_t)type,(uint32_t)plan.source_count,(uint32_t)plan.index_count};
        native_failure_dump("draw-metadata",metadata,sizeof(metadata));
        native_failure_dump("vertex-words",vertex->instructions,vertex->instruction_count*4*sizeof(DWORD));
        native_failure_dump("vertex-constants",device.constants,sizeof(device.constants));
        native_failure_dump("viewport",&device.viewport,sizeof(device.viewport));
        native_failure_dump("viewport-scale-offset",device.viewport_scale,sizeof(device.viewport_scale)+sizeof(device.viewport_offset));
        native_failure_dump("render-state",D3D__RenderState,sizeof(D3D__RenderState));
        native_failure_dump("texture-state",D3D__TextureState,sizeof(D3D__TextureState));
        for (unsigned stage=0;stage<4;stage++) {
            const struct metal_draw_texture *t=&input.textures[stage];
            const DWORD *s=D3D__TextureState[stage];
            platform_log("Native stage %u: mode %lu present %u type %u size %ux%u levels %u linear %u; address %lu/%lu/%lu border %08lx filters %lu/%lu/%lu aniso %lu",
                stage,(D3D__RenderState[D3DRS_PSTEXTUREMODES]>>(stage*5))&31,t->present,t->sampler_type,
                t->width,t->height,t->levels,t->linear,s[D3DTSS_ADDRESSU],s[D3DTSS_ADDRESSV],s[D3DTSS_ADDRESSW],
                s[D3DTSS_BORDERCOLOR],s[D3DTSS_MINFILTER],s[D3DTSS_MAGFILTER],s[D3DTSS_MIPFILTER],s[D3DTSS_MAXANISOTROPY]);
        }
        native_fail("pack original draw state",status);
    }
    for (unsigned stage=0;stage<4;stage++) if (bound[stage]) {
        unsigned char order=bound[stage]->channel_order;
        if (stage==0 && custom_edition_hud_meter_active && !bound[stage]->description.hires &&
            order==_custom_edition_channels_xbox) order=_custom_edition_channels_hud_meter;
        if (order==_custom_edition_channels_multipurpose) key.channel_order[stage]=1;
        if (order==_custom_edition_channels_hud_meter) key.channel_order[stage]=2;
    }
    long requested_anisotropy=config_integer("display.anisotropic_filtering");
    if (requested_anisotropy>16) requested_anisotropy=16;
    for (unsigned stage=0;requested_anisotropy>1 && stage<4;stage++) {
        const struct native_resource *resource=bound[stage];
        const struct metal_draw_texture *texture=&input.textures[stage];
        const DWORD *state=D3D__TextureState[stage];
        if (!resource || resource->mip_composite || (resource->usage&HALO_METAL_RENDER_TARGET) ||
            texture->sampler_type!=_xgpu_sampler_2d || texture->linear || texture->hires || texture->levels<=1 ||
            resource->description.format==D3DFMT_P8 || state[D3DTSS_MINFILTER]!=D3DTEXF_LINEAR ||
            state[D3DTSS_MIPFILTER]==D3DTEXF_NONE || state[D3DTSS_ADDRESSU]==D3DTADDRESS_BORDER ||
            state[D3DTSS_ADDRESSV]==D3DTADDRESS_BORDER || state[D3DTSS_ADDRESSW]==D3DTADDRESS_BORDER ||
            xgpu_texture_supplies_bump(stage,D3D__RenderState[D3DRS_PSTEXTUREMODES],D3D__RenderState[D3DRS_PSINPUTTEXTURE]))
            continue;
        output.samplers[stage].max_anisotropy=requested_anisotropy;
    }
    /* A linear Xbox bitmap uses pixel coordinates in its original dimensions.
     * The replacement's real dimensions validate its native mip chain, while
     * this normalization preserves the game's original atlas/layout UVs. */
    for (unsigned stage=0;stage<4;stage++) if (bound[stage] && bound[stage]->description.hires && input.textures[stage].linear) {
        struct xgpu_texture_description original;
        xgpu_texture_describe(device.textures[stage]->Format,device.textures[stage]->Size,&original);
        output.pixel.texture_scale[stage][0]=1.0f/(float)original.width;
        output.pixel.texture_scale[stage][1]=1.0f/(float)original.height;
    }
    /* Original constants and texture normalization stay logical. Only the
       raster viewport/scissor describe the larger Metal attachment. */
    native_raster_scale(color,&output.state);
    if (device.fixed_function_selected) {
        struct metal_fixed_function_input fixed={
            (const uint32_t *)D3D__RenderState,(const uint32_t (*)[32])D3D__TextureState,
            (const float *)&device.transforms[D3DTS_WORLD],(const float *)&device.transforms[D3DTS_VIEW],
            (const float *)&device.transforms[D3DTS_PROJECTION],&output.vertex,1};
        int fixed_status=metal_fixed_function_pack_unlit_immediate(&fixed,&output.vertex,&error);
        if (fixed_status) {
            platform_log("Native fixed-function draw state: %s stage %u state %u value %u",
                error.message,error.stage,error.state,error.value);
            native_fail("pack original fixed-function vertex state",fixed_status);
        }
    }
    if (draw_diagnostics) native_draw_phase(&profile_started,&profile_submitted,&draw_profile.state_ns);
    struct native_program *program=program_get(vertex,packed,&key,output.native_alpha_border_mask,output.native_volume_border_mask,
        output.depth_contract,compact_vertices);
    if (draw_diagnostics) native_draw_phase(&profile_started,&profile_submitted,&draw_profile.program_ns);
    struct halo_metal_draw draw={0};
    draw.command.opcode=HALO_METAL_DRAW;draw.program=program->ref;draw.color=color->ref;
    if (depth) draw.depth_stencil=depth->ref;
    for (unsigned stage=0;stage<4;stage++) if (bound[stage]) draw.textures[stage]=bound[stage]->ref;
    memcpy(draw.samplers,output.samplers,sizeof(draw.samplers));draw.state=output.state;
    draw.vertex_count=plan.source_count;draw.index_count=plan.index_count;
    draw.packed_mask=packed;draw.primitive=plan.wire_primitive;
    if (!geometry && compact_vertices && geometry_cache_enabled)
        geometry=geometry_retain(type,first,count,indices,indices ? device.base_vertex_index:0,&plan,
            vertices,vertex_bytes,rebased,index_bytes,original_indices);
    BOOL geometry_upload_now=geometry_hit && geometry && !geometry->uploaded;
    if (geometry_upload_now) geometry_upload(geometry);
    BOOL geometry_draw=geometry && geometry->uploaded;
    uint32_t payloads[]={vertex_bytes,index_bytes,sizeof(output.vertex),sizeof(output.pixel)};
    uint32_t uniform_payloads[]={sizeof(output.vertex),sizeof(output.pixel)};
    if (shared_uniform_draw) uniform_group_begin(&output,geometry_draw ? NULL:payloads,geometry_draw ? 0:2,
        &draw.vertex_uniforms_offset,&draw.pixel_uniforms_offset);
    packet_begin(shared_uniform_draw ? sizeof(struct halo_metal_draw_uniform_refs):
        geometry_draw ? sizeof(struct halo_metal_draw_geometry):compact_vertices ? sizeof(struct halo_metal_draw_compact):
        output.native_volume_border_mask ? sizeof(struct halo_metal_draw_volume_border):
        output.native_alpha_border_mask ? sizeof(struct halo_metal_draw_alpha_border):sizeof(draw),
        shared_uniform_draw ? (geometry_draw ? NULL:payloads):(geometry_draw ? uniform_payloads:payloads),
        shared_uniform_draw ? (geometry_draw ? 0:2):(geometry_draw ? 2:4));
    uint32_t offset;
    if (shared_uniform_draw) {
        struct halo_metal_draw_uniform_refs extended={0};
        extended.draw=draw;extended.draw.command.opcode=HALO_METAL_DRAW_UNIFORM_REFS;
        extended.input_kind=geometry_draw ? HALO_METAL_INPUT_GEOMETRY:
            compact_vertices ? HALO_METAL_INPUT_COMPACT:HALO_METAL_INPUT_EXPANDED;
        if (geometry_draw) extended.geometry=geometry->ref;
        else if (compact_vertices) extended.vertex_bytes=vertex_bytes;
        extended.volume_stage_mask=output.native_volume_border_mask;
        extended.alpha_stage_mask=output.native_alpha_border_mask;
        offset=command_append(&extended,sizeof(extended));
    } else if (geometry_draw) {
        struct halo_metal_draw_geometry extended={draw,geometry->ref,output.native_volume_border_mask,output.native_alpha_border_mask};
        extended.draw.command.opcode=HALO_METAL_DRAW_GEOMETRY;
        offset=command_append(&extended,sizeof(extended));
    } else if (compact_vertices) {
        struct halo_metal_draw_compact extended={draw,vertex_bytes,output.native_volume_border_mask,output.native_alpha_border_mask,0};
        extended.draw.command.opcode=HALO_METAL_DRAW_COMPACT;
        offset=command_append(&extended,sizeof(extended));
    } else if (output.native_volume_border_mask) {
        struct halo_metal_draw_volume_border extended={draw,output.native_volume_border_mask,output.native_alpha_border_mask};
        extended.draw.command.opcode=HALO_METAL_DRAW_VOLUME_BORDER;
        offset=command_append(&extended,sizeof(extended));
    } else if (output.native_alpha_border_mask) {
        struct halo_metal_draw_alpha_border extended={draw,output.native_alpha_border_mask,0};
        extended.draw.command.opcode=HALO_METAL_DRAW_ALPHA_BORDER;
        offset=command_append(&extended,sizeof(extended));
    } else offset=command_append(&draw,sizeof(draw));
    if (!geometry_draw) {
        payload_append(offset,offsetof(struct halo_metal_draw,vertices_offset),vertices,vertex_bytes);
        payload_append(offset,offsetof(struct halo_metal_draw,indices_offset),rebased,index_bytes);
    }
    if (!shared_uniform_draw) {
        payload_append(offset,offsetof(struct halo_metal_draw,vertex_uniforms_offset),&output.vertex,sizeof(output.vertex));
        payload_append(offset,offsetof(struct halo_metal_draw,pixel_uniforms_offset),&output.pixel,sizeof(output.pixel));
    } else packet_group_active=FALSE;
    packet_finish();
    if (!geometry) { free(vertices);free(rebased);free(original_indices); }
    device.draws++;
    color->last_rendered=rendered_serial_next();
    if (depth) depth->last_rendered=device.resource_serial;
    if (draw_diagnostics) {
        native_draw_phase(&profile_started,&profile_submitted,&draw_profile.emit_ns);
        draw_profile.draws++;
        draw_profile.expanded_bytes+=expanded_bytes;
        draw_profile.vertex_bytes+=geometry_draw && !geometry_upload_now ? 0:vertex_bytes;
        if (compact_vertices) { draw_profile.compact_draws++;draw_profile.compact_bytes+=vertex_bytes; }
        if (geometry_hit) draw_profile.geometry_hits++;
        if (geometry_upload_now) { draw_profile.geometry_uploads++;draw_profile.geometry_upload_bytes+=vertex_bytes+index_bytes; }
    }
}
void WINAPI D3DDevice_DrawVertices(D3DPRIMITIVETYPE type,UINT first,UINT count) {
    draw_original(type,first,count,NULL,FALSE);
}
void WINAPI D3DDevice_DrawIndexedVertices(D3DPRIMITIVETYPE type,UINT count,const WORD *indices) {
    if (!indices && count) native_fail("missing original indices",HALO_METAL_INVALID);
    draw_original(type,0,count,indices,FALSE);
}
static void immediate_emit(void) {
    if (device.immediate_count==device.immediate_capacity) {
        unsigned long capacity=device.immediate_capacity ? device.immediate_capacity*2:256;
        if (capacity>(HALO_METAL_MAX_PACKET-8192)/256) native_fail("immediate vertex capacity",HALO_METAL_MEMORY);
        float *vertices=realloc(device.immediate_vertices,capacity*256);
        if (!vertices) native_fail("immediate vertex allocation",HALO_METAL_MEMORY);
        device.immediate_vertices=vertices;device.immediate_capacity=capacity;
    }
    memcpy(device.immediate_vertices+device.immediate_count*64,device.attributes,256);
    device.immediate_count++;
}
void WINAPI D3DDevice_End(void) {
    device.immediate_active=FALSE;
    draw_original(device.immediate_type,0,device.immediate_count,NULL,TRUE);
}

BOOL WINAPI D3DDevice_IsBusy(void) { return FALSE; }
void WINAPI D3DDevice_KickPushBuffer(void) { if (device.ready) packet_flush(NATIVE_FLUSH_KICK_PUSH_BUFFER); }
void WINAPI D3DDevice_InsertCallback(D3DCALLBACKTYPE type,D3DCALLBACK callback,DWORD context) {
    (void)type; if (callback) { native_synchronize(NATIVE_FLUSH_INSERT_CALLBACK);callback(context); }
}
static struct halo_metal_ref query_create(void) {
    struct halo_metal_create_visibility command={0};
    command.command.opcode=HALO_METAL_CREATE_VISIBILITY;
    command.resource=(struct halo_metal_ref){next_query_id++,1};
    command.mode=(transport.reply.capabilities & HALO_METAL_CAP_VISIBILITY_COUNTING) ?
        HALO_METAL_VISIBILITY_COUNTING : HALO_METAL_VISIBILITY_BOOLEAN;
    packet_begin(sizeof(command),NULL,0);command_append(&command,sizeof(command));packet_finish();
    return command.resource;
}
static void query_collect(unsigned index) {
    if (!device.query_pending[index]) return;
    uint64_t result=0;
    packet_flush(NATIVE_FLUSH_VISIBILITY_COLLECT);
    uint64_t started=draw_diagnostics ? monotonic_ns():0;
    require_status("read original visibility result",halo_metal_guest_readback(&transport,
        device.query_slots[index],HALO_METAL_VISIBILITY,&result,sizeof(result)));
    if (draw_diagnostics) {
        draw_profile.visibility_reads++;
        draw_profile.visibility_readback_ns+=monotonic_ns()-started;
    }
    if (transport.reply.capabilities & HALO_METAL_CAP_VISIBILITY_COUNTING) {
        double pixels = result * device.query_logical_pixels_per_sample[index];
        device.query_results[index] = pixels >= UINT_MAX ? UINT_MAX : (UINT)(pixels + 0.5);
    } else {
        device.query_results[index] = result ? VISIBILITY_ALL_SAMPLES : 0;
    }
    device.query_counted[index]=device.query_ended[index];
    device.query_pending[index]=FALSE;
}
void WINAPI D3DDevice_BeginVisibilityTest(void) {
    if (!device.ready || device.visibility_test_active) return;
    if (!device.query_scratch.id) device.query_scratch=query_create();
    struct halo_metal_visibility command={{HALO_METAL_BEGIN_VISIBILITY,0},device.query_scratch};
    packet_begin(sizeof(command),NULL,0);command_append(&command,sizeof(command));packet_finish();
    device.visibility_test_active=TRUE;
}
HRESULT WINAPI D3DDevice_EndVisibilityTest(DWORD index) {
    if (!device.ready || !device.visibility_test_active) return S_OK;
    index%=VISIBILITY_TEST_SLOTS;
    query_collect(index);
    if (transport.reply.capabilities & HALO_METAL_CAP_VISIBILITY_COUNTING) {
        /* Xbox reports game pixels. Our single-sample attachments count storage
           pixels; the backing size can change before this slot is collected. */
        struct halo_metal_render_dimensions dims = resource_dimensions(target_get(device.render_target));
        device.query_logical_pixels_per_sample[index] = ((double)dims.logical_width * dims.logical_height) /
            ((double)dims.storage_width * dims.storage_height);
    }
    struct halo_metal_visibility command={{HALO_METAL_END_VISIBILITY,0},device.query_scratch};
    packet_begin(sizeof(command),NULL,0);command_append(&command,sizeof(command));packet_finish();
    struct halo_metal_ref previous=device.query_slots[index];
    device.query_slots[index]=device.query_scratch;device.query_scratch=previous;
    device.query_ended[index]++;
    device.query_pending[index]=TRUE;device.visibility_test_active=FALSE;
    if (async_submit) visibility_checkpoint_pending=TRUE;
    return S_OK;
}
/* The original query group already ends its render passes. Submit it before
 * the remaining world/HUD work, preserving command order and exact results.
 * The next frame may then wait for this prefix without waiting for its tail. */
void halo_metal_visibility_checkpoint(void) {
    if (!async_submit || !device.ready || !visibility_checkpoint_pending || device.visibility_test_active) return;
    visibility_checkpoint_pending=FALSE;
    if (transport.recording) packet_flush(NATIVE_FLUSH_VISIBILITY_READY);
}
HRESULT WINAPI D3DDevice_GetVisibilityTestResult(DWORD index,UINT *result,ULONGLONG *timestamp) {
    if (timestamp) *timestamp=0;
    index%=VISIBILITY_TEST_SLOTS;
    if (device.ready) query_collect(index);
    if (result) *result=device.ready ? device.query_results[index]:0;
    return S_OK;
}
void WINAPI D3DDevice_Clear(DWORD count,const D3DRECT *rectangles,DWORD flags,D3DCOLOR color,float z,DWORD stencil) {
    if (!device.ready) return;
    struct native_resource *target=target_get(device.render_target);
    struct native_resource *depth=device.depth_stencil ? target_get(device.depth_stencil):NULL;
    struct halo_metal_clear_channels command={0};
    command.clear.command.opcode=HALO_METAL_CLEAR_CHANNELS;
    command.color_write_mask=(flags&D3DCLEAR_TARGET_R ? 1:0)|(flags&D3DCLEAR_TARGET_G ? 2:0)|
        (flags&D3DCLEAR_TARGET_B ? 4:0)|(flags&D3DCLEAR_TARGET_A ? 8:0);
    if (command.color_write_mask) { command.clear.color=target->ref;command.clear.planes|=HALO_METAL_COLOR; }
    if (depth && (flags&D3DCLEAR_ZBUFFER)) command.clear.planes|=HALO_METAL_DEPTH;
    if (depth && (flags&D3DCLEAR_STENCIL)) command.clear.planes|=HALO_METAL_STENCIL;
    if (command.clear.planes&6) command.clear.depth_stencil=depth->ref;
    if (!command.clear.planes) return;
    color_to_vec4(color,command.clear.rgba);command.clear.depth=z;command.clear.stencil=stencil&255;
    BOOL with_rectangles=count && rectangles;
    unsigned actual_count=with_rectangles ? count:1;
    for (unsigned i=0;i<actual_count;i++) {
        int64_t left=device.viewport.X,top=device.viewport.Y;
        int64_t right=left+device.viewport.Width,bottom=top+device.viewport.Height;
        if (with_rectangles) {
            if (rectangles[i].x1>left) left=rectangles[i].x1;
            if (rectangles[i].y1>top) top=rectangles[i].y1;
            if (rectangles[i].x2<right) right=rectangles[i].x2;
            if (rectangles[i].y2<bottom) bottom=rectangles[i].y2;
            left+=UI_OFFSET;right+=UI_OFFSET;
        }
        if (left<0) left=0;if (top<0) top=0;
        if (right>(int64_t)target->description.width) right=target->description.width;
        if (bottom>(int64_t)target->description.height) bottom=target->description.height;
        if (left>=right || top>=bottom) continue;
        struct halo_metal_render_dimensions dimensions=resource_dimensions(target);
        struct halo_metal_render_edges edges={left,top,right,bottom};
        struct halo_metal_render_rectangle rectangle;
        require_status("scale native clear",halo_metal_render_scale_rectangle(&dimensions,&edges,&rectangle));
        if (!rectangle.width || !rectangle.height) continue;
        command.clear.x=rectangle.x;command.clear.y=rectangle.y;
        command.clear.width=rectangle.width;command.clear.height=rectangle.height;
        packet_begin(sizeof(command),NULL,0);command_append(&command,sizeof(command));packet_finish();
        if (command.clear.planes&HALO_METAL_COLOR) target->last_rendered=rendered_serial_next();
        if (depth && (command.clear.planes&6)) depth->last_rendered=rendered_serial_next();
    }
}
int halo_metal_apply_video_settings(void) {
    if (!device.ready || !(transport.reply.capabilities&HALO_METAL_CAP_PRESENT_SCALED)) return 0;
    packet_flush(NATIVE_FLUSH_SETTINGS);
    struct halo_metal_display_settings command={0};command.command.opcode=HALO_METAL_DISPLAY_SETTINGS;
    command.display_flags=config_boolean("display.vsync") ? HALO_METAL_DISPLAY_VSYNC:0;
    packet_begin(sizeof(command),NULL,0);command_append(&command,sizeof(command));packet_finish();packet_flush(NATIVE_FLUSH_SETTINGS);return 1;
}
#ifdef HALO_IOS
/* The UIKit overlay sends gamepad events for both menu and gameplay controls. */
int halo_ui_pointer_update(int menus_active, struct halo_ui_pointer *pointer) {
    (void)menus_active;
    (void)pointer;
    return 0;
}
#else
static void ui_point_from_window_on(float wx,float wy,int centered,short *x,short *y) {
    int ww,wh,pw,ph;
    *x=*y=-1;
    if (!device.created || !device.ready) return;
    struct native_resource *back=target_get(&device.back_buffer);
    struct halo_metal_render_dimensions dimensions=resource_dimensions(back);
    struct halo_metal_render_point point;
    platform_video_window_size(&ww,&wh);platform_video_drawable_size(&pw,&ph);
    if (ww<=0 || wh<=0 || pw<=0 || ph<=0) return;
    if (halo_metal_render_window_point(&dimensions,ww,wh,pw,ph,wx,wy,
        centered ? (halo_screen_width()-640)/2:0,&point) || point.x<SHRT_MIN || point.x>SHRT_MAX ||
        point.y<SHRT_MIN || point.y>SHRT_MAX) return;
    *x=point.x;*y=point.y;
}
int halo_scoreboard_pointer_update(int offered, struct halo_ui_pointer *pointer)
{
	struct platform_ui_pointer state;

	memset(pointer, 0, sizeof(*pointer));
	if (!platform_scoreboard_pointer(offered != 0, &state) || !device.ready)
		return 0;
	ui_point_from_window_on(state.x, state.y, FALSE, &pointer->x, &pointer->y);
	ui_point_from_window_on(state.click_x, state.click_y, FALSE, &pointer->click_x, &pointer->click_y);
	pointer->moved = state.moved != FALSE;
	pointer->left_clicks = (unsigned char)(state.left_clicks < 255 ? state.left_clicks : 255);
	return 1;
}
int halo_ui_pointer_update(int menus_active,struct halo_ui_pointer *pointer) {
    struct platform_ui_pointer state;
    platform_ui_pointer_set_active(menus_active!=0);
    if (!menus_active || !device.ready || !platform_ui_pointer_read(&state)) return 0;
    memset(pointer,0,sizeof(*pointer));
    ui_point_from_window_on(state.x,state.y,TRUE,&pointer->x,&pointer->y);
    ui_point_from_window_on(state.click_x,state.click_y,TRUE,&pointer->click_x,&pointer->click_y);
    pointer->moved=state.moved!=FALSE;
    pointer->left_clicks=state.left_clicks<255 ? state.left_clicks:255;
    pointer->right_clicks=state.right_clicks<255 ? state.right_clicks:255;
    pointer->wheel_steps=state.wheel_steps<-8 ? -8:state.wheel_steps>8 ? 8:state.wheel_steps;
    return 1;
}
#endif
float halo_screen_line_scale(void) { return halo_screen_pixel_scale(); }
float halo_screen_scale(void) {
    halo_screen_width();
    return screen_scale[0] > screen_scale[1] ? screen_scale[0] : screen_scale[1];
}
enum
{
	_model_detail_stock,
	_model_detail_native,
	_model_detail_highest,
};

static int model_detail = -1;
static unsigned long model_detail_read_at;

static int model_detail_setting(void)
{
	if (model_detail < 0 || model_detail_read_at != config_changes())
	{
		const char *setting = config_string("display.model_detail");
		int value = !strcmp(setting, "native") ? _model_detail_native :
			!strcmp(setting, "highest") ? _model_detail_highest : _model_detail_stock;

		model_detail_read_at = config_changes();
		if (value != model_detail)
		{
			if (value == _model_detail_stock && strcmp(setting, "stock"))
				platform_log("model detail: \"%s\" is unknown, so stock", setting);
			else
				platform_log("model detail: %s", setting);
		}
		model_detail = value;
	}
	return model_detail;
}

int halo_model_detail_stock(void)
{
	return model_detail_setting() == _model_detail_stock;
}

float halo_model_detail_scale(int level)
{
	float display_scale;

	model_detail_setting();
	if (model_detail == _model_detail_stock)
		return 1.0f;
	if (model_detail == _model_detail_highest && level)
		return 1.0e6f;
	display_scale = halo_screen_line_scale();
	return display_scale > 1.0f ? display_scale : 1.0f;
}


/* Stock shadows use one pair of original 128x128 targets. The game performs
 * its own convolution when there is no larger backend blur pass. */
long halo_shadow_resolution_scale(void) { return 1; }
long halo_shadow_map_scale(void) { return 1; }
void halo_shadow_map_size(float diameter) {}
int halo_shadow_map_blur(const void *source, const void *destination) { return 0; }
void halo_shadow_map_select(long scale, long slot, const void *slotted) {}
long halo_shadow_map_slots(unsigned long bytes) { return 0; }
int halo_shadow_map_reuse(void) { return 0; }
unsigned long halo_shadow_map_slots_freed(void) { return 0; }

/* OpenCE's optional GL prewarming and extra display passes are unavailable.
 * Metal builds pipelines on demand and uploads from the current streams. */
unsigned long long xgpu_visibility_tests_ended(unsigned long index) {
    return device.query_ended[index % VISIBILITY_TEST_SLOTS];
}
unsigned long long xgpu_visibility_test_counted(unsigned long index) {
    return device.query_counted[index % VISIBILITY_TEST_SLOTS];
}
void program_cache_map_loaded(const char *name) {}
void program_cache_map_unloaded(void) {}
void modern_environment_model_clear(void) {}
void d3d8_gl_set_height_fade(float inverse_softness, float height, float offset, float scale) {}
void mcc_environment_shader_set(int enabled) {}
void render_prepare_map(char const *name) {}
void render_prepare_end(void) {}
int render_prepare_texture(void const *header) { return 0; }
int render_material_prepare_mode(int enabled) { return 0; }
int render_material_prepare_set_draw_flags(int flags) { return 0; }
void render_material_prepare_draw(void) {}
void halo_vertex_shader_lighting(unsigned long handle) {}
void halo_mod_hud_draw(int active) {}
int halo_screen_bloom_active(void) { return 0; }
void halo_screen_bloom(short x0, short y0, short x1, short y1) {}
void halo_screen_tone_map(short x0, short y0, short x1, short y1) {}
int halo_hdr_calibration_available(void) { return 0; }
void halo_hdr_calibration_show(int pattern, int paper_white, int peak_brightness) {}
void halo_screen_anti_alias(short x0, short y0, short x1, short y1) {
    halo_metal_antialias_before_hud(x0,y0,x1,y1);
}
void android_ce_texture_unbind(const void *resource) {
    for (unsigned stage=0;stage<4;stage++)
        if (device.textures[stage]==resource) device.textures[stage]=NULL;
}
void android_ce_texture_gpu_forget(const void *resource) {
    for (struct native_resource **link=&resources; *link; ) {
        struct native_resource *entry=*link;
        if (entry->external && entry->data==(DWORD)resource) {
            resource_delete(entry);
            *link=entry->next;
            resource_cache_remove(entry);
            free(entry);
        } else link=&entry->next;
    }
}
void xgpu_mcc_texture_unbind(const DWORD *resource) {
    android_ce_texture_unbind(resource);
    android_ce_texture_gpu_forget(resource);
}
void xgpu_static_buffer_add(const void *resource, unsigned long size, int indices) {}
void xgpu_static_buffer_remove(const void *resource, int indices) {}
void xgpu_static_buffers_add(const void *buffers, long count, unsigned long stride, int indices, const void *end) {}
void xgpu_static_buffers_remove(const void *buffers, long count, unsigned long stride, int indices) {}
void xgpu_static_range_add(const void *start, unsigned long size, int indices) {}
void xgpu_static_range_remove(const void *start, int indices) {}
void xgpu_static_buffers_invalidate(const void *address, unsigned long size) {}

static void write_screenshot(struct native_resource *target) {
    const char *directory=config_string("debug.screenshot_directory");
    if (!*directory) return;
    uint32_t width=target->storage_width,height=target->storage_height,size=width*height*4;
    unsigned char *pixels=malloc(size),header[54]={'B','M'};
    if (!pixels) native_fail("allocate screenshot",HALO_METAL_MEMORY);
    packet_flush(NATIVE_FLUSH_READBACK);
    require_status("native game screenshot",halo_metal_guest_readback(&transport,target->ref,HALO_METAL_COLOR,pixels,size));
    for (unsigned i=0;i<size/4;i++) pixels[i*4+3]=255;
    uint32_t file_size=54+size,offset=54,dib=40;int32_t negative_height=-(int32_t)height;uint16_t planes=1,bits=32;
    memcpy(header+2,&file_size,4);memcpy(header+10,&offset,4);memcpy(header+14,&dib,4);
    memcpy(header+18,&width,4);memcpy(header+22,&negative_height,4);memcpy(header+26,&planes,2);
    memcpy(header+28,&bits,2);memcpy(header+34,&size,4);
    char path[512];snprintf(path,sizeof(path),"%s/frame%05lu.bmp",directory,device.frame);
    FILE *file=fopen(path,"wb");
    if (file) { fwrite(header,1,sizeof(header),file);fwrite(pixels,1,size,file);fclose(file); }
    free(pixels);
}
/* Diagnostic reads of the original tick counter never advance simulation. */
extern unsigned char game_time_initialized(void);
extern long game_time_get(void);
extern unsigned char cinematic_in_progress(void);
extern unsigned char player_input_enabled(void);
static void native_frame_statistics(void) {
    static uint64_t previous_ns;
    static unsigned long previous_frame;
    static long previous_tick;
    static int previous_initialized;
    if (!config_boolean("debug.gpu_stats")) return;
    struct timespec now;
    if (clock_gettime(CLOCK_MONOTONIC,&now)) return;
    uint64_t ns=(uint64_t)now.tv_sec*UINT64_C(1000000000)+(uint64_t)now.tv_nsec;
    int initialized=game_time_initialized()!=0;
    long tick=initialized ? game_time_get():0;
    platform_log("Native timing: frame %lu, monotonic %llu ns, tick %ld, initialized %d",
        device.frame,(unsigned long long)ns,tick,initialized);
    platform_log("Native scene: frame %lu, cinematic %d, player-input %d",
        device.frame,initialized && cinematic_in_progress()!=0,initialized && player_input_enabled()!=0);
    if (draw_diagnostics) {
        platform_log("Native guest work: frame %lu, draws %llu, expansion %llu ns, textures %llu ns, state %llu ns, program %llu ns, emit %llu ns, submit %llu ns",
            device.frame,(unsigned long long)draw_profile.draws,(unsigned long long)draw_profile.expansion_ns,
            (unsigned long long)draw_profile.textures_ns,(unsigned long long)draw_profile.state_ns,
            (unsigned long long)draw_profile.program_ns,(unsigned long long)draw_profile.emit_ns,
            (unsigned long long)draw_profile.submit_ns);
        platform_log("Native vertex input: frame %lu, GPU draws %llu/%llu, compact %llu bytes, uploaded %llu bytes, expanded reference %llu bytes",
            device.frame,(unsigned long long)draw_profile.compact_draws,(unsigned long long)draw_profile.draws,
            (unsigned long long)draw_profile.compact_bytes,(unsigned long long)draw_profile.vertex_bytes,
            (unsigned long long)draw_profile.expanded_bytes);
        platform_log("Native geometry cache: frame %lu, hits %llu, uploads %llu, upload-bytes %llu, retained-bytes %llu",
            device.frame,(unsigned long long)draw_profile.geometry_hits,(unsigned long long)draw_profile.geometry_uploads,
            (unsigned long long)draw_profile.geometry_upload_bytes,(unsigned long long)geometry_bytes);
        platform_log("Native visibility reads: frame %lu, reads %llu, readback %llu ns",
            device.frame,(unsigned long long)draw_profile.visibility_reads,
            (unsigned long long)draw_profile.visibility_readback_ns);
        platform_log("Native uniform cache: frame %lu, hits %llu, definitions %llu, saved-bytes %llu",
            device.frame,(unsigned long long)draw_profile.uniform_hits,
            (unsigned long long)draw_profile.uniform_definitions,(unsigned long long)draw_profile.uniform_saved_bytes);
        platform_log("Native texture cache: frame %lu, target-hits %llu, authored-hits %llu, layout-hits %llu, layout-plans %llu, lookup-calls %llu",
            device.frame,(unsigned long long)texture_cache_statistics.target_hits,
            (unsigned long long)texture_cache_statistics.authored_hits,
            (unsigned long long)texture_cache_statistics.layout_hits,
            (unsigned long long)texture_cache_statistics.layout_plans,
            (unsigned long long)texture_cache_statistics.lookup_calls);
        memset(&texture_cache_statistics,0,sizeof(texture_cache_statistics));
        memset(&draw_profile,0,sizeof(draw_profile));
    }
    if (previous_ns && ns>previous_ns && ns-previous_ns<UINT64_C(1000000000)) return;
    if (previous_ns && ns>previous_ns) {
        struct native_resource *back=target_get(&device.back_buffer);
        double seconds=(double)(ns-previous_ns)/1e9;
        platform_log("Native display: %.3f FPS, %.3f simulation Hz, %ux%u storage, %lux%lu logical, cap %ld, interpolation %d, ticks %ld-%ld",
            (device.frame-previous_frame)/seconds,
            initialized && previous_initialized && tick>=previous_tick ? (tick-previous_tick)/seconds:0.0,
            back->storage_width,back->storage_height,back->description.width,back->description.height,
            config_integer("display.max_fps"),halo_interpolation_enabled(),previous_tick,tick);
        platform_log("Native anti-aliasing: requested %s, applied %llu, stage pre-HUD",
            device.antialiasing_enabled ? "fxaa":"off",
            (unsigned long long)device.antialias_passes);
    }
    previous_ns=ns;previous_frame=device.frame;previous_tick=tick;previous_initialized=initialized;
}
void WINAPI D3DDevice_Present(const RECT *source,const RECT *destination,void *unused,void *unused2) {
    (void)source;(void)destination;(void)unused;(void)unused2;
    if (draw_diagnostics && frame_phases.active) frame_phases.d3d_begin=monotonic_ns();
    if (device.ready) {
        struct native_resource *back=target_get(&device.back_buffer);
        long screenshot_every=config_integer("debug.screenshot_every");
        if (screenshot_every>0 && device.frame%(unsigned long)screenshot_every==0) write_screenshot(back);
        backbuffer_history_advance(back);
        struct halo_metal_present_scaled command={0};command.command.opcode=HALO_METAL_PRESENT_SCALED;
        command.source=back->ref;command.display_flags=config_boolean("display.vsync") ? HALO_METAL_DISPLAY_VSYNC:0;
        packet_begin(sizeof(command),NULL,0);command_append(&command,sizeof(command));packet_finish();packet_flush(NATIVE_FLUSH_PRESENT);
        visibility_checkpoint_pending=FALSE;
        /* Live settings may disable interpolation after async initialization.
           Original flip timing requires GPU completion before counting that frame. */
        if (async_submit && !halo_interpolation_enabled()) native_synchronize(NATIVE_FLUSH_PRESENT);
        native_history_sample_retire();
    }
    device.frame++;
    hud_bindings_refresh();
    if (config_boolean("debug.gpu_stats") && device.frame%60==0) {
        platform_log("Native frame %lu: %lu original draws, %u texture resources, %u programs",
            device.frame,device.draws,next_resource_id-1,next_program_id-1);
        platform_log("Native submissions frames %lu-%lu: %llu batches, %llu commands, %llu bytes, %llu host-submit us, largest %u bytes",
            device.frame-59,device.frame,(unsigned long long)(submitted_batches-statistics_batches),
            (unsigned long long)(submitted_commands-statistics_commands),
            (unsigned long long)(submitted_bytes-statistics_bytes),
            (unsigned long long)((submit_wall_ns-statistics_wall_ns)/1000),largest_statistics_batch);
        statistics_batches=submitted_batches;statistics_commands=submitted_commands;
        statistics_bytes=submitted_bytes;statistics_wall_ns=submit_wall_ns;largest_statistics_batch=0;
        native_flush_statistics_log(device.frame-60,device.frame-1);
    }
    const BOOL tail_diagnostics=config_boolean("debug.gpu_stats");
    uint64_t tail_started=tail_diagnostics ? monotonic_ns():0;
    platform_video_swap();
    uint64_t cap_wait_ns=tail_diagnostics ? monotonic_ns()-tail_started:0;
    if (draw_diagnostics && frame_phases.active) frame_phases.statistics_begin=monotonic_ns();
    if (device.ready) native_frame_statistics();
    if (draw_diagnostics && frame_phases.active) frame_phases.statistics_end=monotonic_ns();
    tail_started=tail_diagnostics ? monotonic_ns():0;
    platform_pump_events();vertical_blank_start();
    uint64_t events_ns=tail_diagnostics ? monotonic_ns()-tail_started:0;
    uint64_t flip_started=tail_diagnostics ? monotonic_ns():0;
    pthread_mutex_lock(&vertical_blank_lock);
    if (halo_interpolation_enabled()) flip_count++;
    else {
        while (pending_flips>=2) pthread_cond_wait(&vertical_blank_condition,&vertical_blank_lock);
        pending_flips++;
    }
    pthread_mutex_unlock(&vertical_blank_lock);
    uint64_t flips_ns=tail_diagnostics ? monotonic_ns()-flip_started:0;
    uint64_t resolution_started=tail_diagnostics ? monotonic_ns():0;
    native_resolution_commit();
    if (tail_diagnostics) platform_log("Native frame tail: frame %lu, cap %llu ns, events %llu ns, flips %llu ns, resolution %llu ns",
        device.frame,(unsigned long long)cap_wait_ns,(unsigned long long)events_ns,
        (unsigned long long)flips_ns,(unsigned long long)(monotonic_ns()-resolution_started));
    if (draw_diagnostics && frame_phases.active) frame_phases.d3d_end=monotonic_ns();
}
HRESULT WINAPI D3DDevice_PersistDisplay(void) { return S_OK; }
long halo_screen_commit(void)
{
	long width;
	float scale[2];

	if (!screen_width)
		return halo_screen_width();
	screen_mode_choose(&width, scale);
	if (width != screen_width || scale[0] != screen_scale[0] || scale[1] != screen_scale[1])
	{
		platform_log("screen: %ldx%d drawn at %.0fx%.0f", width, SCREEN_HEIGHT,
			width * scale[0], SCREEN_HEIGHT * scale[1]);
		screen_width = width;
		screen_scale[0] = scale[0];
		screen_scale[1] = scale[1];
#ifndef HALO_ANDROID
		if (device.created)
		{
			device.presentation.BackBufferWidth = (UINT)width;
			backbuffer_surfaces_resize((unsigned long)width,SCREEN_HEIGHT);
		}
#endif
	}
	return screen_width;
}


#endif /* HALO_MACOS_NATIVE_METAL */
