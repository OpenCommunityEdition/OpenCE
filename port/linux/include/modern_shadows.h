/* Optional budgeted rendered shadow maps. Game and GL ownership stay
   separate; disabled/GLES builds never allocate shadow resources. */
#ifndef MODERN_SHADOWS_H
#define MODERN_SHADOWS_H

void modern_shadows_map_loaded(int gameplay);
#ifndef HALO_GLES
void modern_shadows_set_renderer(const char *vendor, const char *renderer);
#endif
int modern_shadows_soft_available(void);
int modern_shadows_requested_mode(void);
int modern_shadows_prepare_loaded_map(void);
void modern_shadows_prepare(int primary);
int modern_shadows_enabled(void);
/* The loaded map's point-light filter. Hard 0, Fast 1, PCSS 2. */
int modern_shadows_filter(void);
void modern_shadows_environment_receivers(int primary);
void modern_shadows_sun_project(void);
void modern_spots_project(void);
struct rasterizer_light_submit_parameters;
void modern_flashlight_mount(long wearer, struct rasterizer_light_submit_parameters *light);
short modern_flashlight_include(short view, long *lights, short count, short capacity);
int modern_spot_is_flashlight(long index);
void modern_spot_world_light(long index);
int modern_spot_model_active(void);
int modern_spot_flash_slot(int slot);
int modern_spot_mask(void);
int modern_spot_begin(int layer, const float frame[16], int cacheable);
int modern_spot_end(int complete);
void modern_spot_fit_objects(float crop[4]);
void modern_spot_publish(int slot, const float frame[16], const float origin[3], float emitting_area, const float color[4], const float crop[4], int soft);
void modern_spot_camera(const float camera[16], const float projection[16]);
void modern_spot_bsp(void);
struct xgpu_text;
void modern_spot_emit(struct xgpu_text *text, int early_coverage);
int modern_shadows_sun_casters(void);
enum { SUN_TILE_NEAR = 1, SUN_TILE_FAR = 2, SUN_TILE_DETAIL = 4, SUN_TILES_CACHED = 8 };
/* The filter border is part of the projection and its world-space texel grid. */
static inline float modern_sun_detail_extent(float radius) { return radius * 1.04f; }
int modern_environment_sun_begin(const float frame[16], const float far_origin[3], float radius, const float region[16], const float detail[2], float *object_detail_radius, const float eye[3], const float close[3], const float contact[3], int reusable, int sky, int soft);
float modern_environment_sun_outer_radius(float near_radius);
float modern_environment_sun_detail_radius(void);
float modern_environment_sun_contact_extent(float inner, float range);
void modern_environment_sun_detail_caster(int eligible);
int modern_environment_sun_interior(const float frame[16], float radius);
void modern_environment_sun_surfaces(const unsigned char *owners, int tiles);
int modern_environment_sun_static(int complete);
int modern_environment_sun_finish(int complete, const float color[3], float untinted_strength);
int modern_environment_sun_project(const float camera[16], const float projection[16]);
void modern_environment_sun_model(int enabled);
void modern_environment_receivers(int enabled);
int modern_environment_marking(void);
void modern_shadows_receiver(int first_person, long object);
int modern_shadows_view_receiver(void);
int modern_shadows_map(int slot);
void modern_shadows_reset(void);
void modern_shadows_window(void);
void modern_shadows_submitted(long identity, long rasterizer_index);
void modern_shadows_model_slot(long rasterizer_index, int slot);
void modern_shadows_world_begin(long rasterizer_index, int stage);
void modern_shadows_world_end(void);
unsigned int modern_shadows_model_mask(void);
int modern_shadows_selected(long rasterizer_index);
long modern_shadows_collision_owner(long rasterizer_index);
void modern_shadows_cancel(void);
int modern_shadows_world_stage(void);
float modern_shadows_world_extent(void);

struct modern_shadow_vertex
{
	float position[3];
	float nodes[2];
	float weight;
	float uv[2];
};

enum { MODERN_SHADOW_LIGHTS = 8, MODERN_SHADOW_WORLD = 1, MODERN_SHADOW_VIEW = 2, MODERN_SHADOW_BOTH = 3 };

struct real_matrix4x3;
struct rasterizer_model_begin_parameters;
void modern_shadows_environment_model(const struct rasterizer_model_begin_parameters *parameters, int first_person);
void modern_environment_model_clear(void);
int modern_environment_model_active(void);
int modern_environment_model_reuse(void);
int modern_environment_model_begin(const float frames[32], float radius, int soft);
void modern_environment_model_end(int complete, int mask);
/* Environmental replacement succeeds only after its receiver pass. Failure
   leaves the caller's original object shadow responsible for this object. */
int modern_shadows_environment(long object, const struct real_matrix4x3 *frame,
    const float color[3], float radius);
int modern_environment_begin(const float frame[16], float radius, int soft);
int modern_environment_end(int complete, const float camera[16], const float projection[16], const float color[3], int handoff);
void modern_environment_window(void);
void modern_environment_dispose(void);
/* Read the already-interpolated pose through the first-person owner's
   private remapping tables. 0 means absent, -1 means unsupported. */
int modern_shadows_viewmodel(int hands, long *model, long *owner,
    struct real_matrix4x3 *nodes, float *camouflage);

/* Meshes are immutable until reset. Matrices are column-major world poses;
   each draw copies them, so no borrowed object state survives the frame. */
int modern_shadow_mesh_create(const struct modern_shadow_vertex *vertices, int vertex_count,
	const unsigned short *indices, int index_count, int model);
int modern_shadow_draw(int mesh, const float *matrices, int node_count,
	const void *alpha_texture, const float uv_transform[8], int views, float camouflage);
int modern_shadow_begin(int slot, const float position[3], float radius, int soft);
int modern_shadow_end(int view_receiver);
void modern_shadow_preload(int sunlight, int distant_sun, int fixtures, long sun_detail_range, int cheaper_filter);
void modern_shadow_change_bsp(void);
void modern_environment_invalidate_static(void);
void modern_shadow_dispose(void);
void modern_shadow_clear_draws(void);

struct xgpu_text;
struct modern_shadow_uniforms
{
	int light, other_light, slots, filter, extent;
	int last_slots, last_filter, last_environment_mask;
    unsigned long long spot_window, sun_window;
    int sun_enabled;
    int last_flash_slots;
    int spot_frames, spot_crops, spot_origins, spot_colors, spot_mask, spot_flash_slots, spot_camera, spot_projection, spot_viewport, spot_reversed, spot_soft;
    int sun_frame, sun_color_radius, sun_untinted_strength, sun_soft, sun_detail, sun_region, sun_eye, sun_close, sun_contact;
    int environment_frames, environment_radius, environment_mask, environment_filter;
};
void modern_shadow_emit(struct xgpu_text *text, int receiver, int probe_filter, int early_coverage);
void modern_shadow_uniforms_initialize(unsigned long program, struct modern_shadow_uniforms *uniforms);
void modern_shadow_bind(struct modern_shadow_uniforms *uniforms);

#endif
