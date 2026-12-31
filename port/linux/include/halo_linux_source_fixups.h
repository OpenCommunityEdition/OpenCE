/*
HALO_LINUX_SOURCE_FIXUPS.H

The port's functions that the game's sources call, declared for them.
*/

#ifndef __HALO_LINUX_SOURCE_FIXUPS_H
#define __HALO_LINUX_SOURCE_FIXUPS_H

/* port: port/linux/game/modern_shadows.c */
#include "modern_shadows.h"

/* port: port/linux/game/network_objects.c */
void network_objects_preserve_scenery_permutations(short scenery_index, long object_index);
void network_objects_note_grenade_throw(long unit_index, short grenade_type);

/* Discard measured listener motion at camera cuts and lifecycle boundaries
(source/sound/sound_manager.c). NONE resets every local listener. */
void sound_listener_motion_reset(short local_player_index);

/* MCC weapon-deletion notification (port/linux/game/mcc_first_person.inl). */
void mcc_first_person_weapon_deleted(long weapon_index);

/* frames between the 30 Hz ticks (port/linux/game/render_interpolation.c);
the platform layer reads the display.interpolation setting */
struct observer_result;
struct render_camera;
struct real_matrix4x3;
union real_point3d;
int halo_interpolation_enabled(void);
float game_time_get_tick_fraction(void);
void render_interpolation_tick(void);
void render_interpolation_reset(void);
/* the scripts cut to a new shot (camera_scripting.c) */
void render_interpolation_cut(void);
void render_interpolation_frame_begin(void);
void render_interpolation_frame_end(void);
float render_interpolation_fraction(void);
struct real_matrix4x3 *render_interpolation_object_node_matrices(long object_index);
/* a point on an object (a nav marker's), moved to where the frame draws it */
void render_interpolation_object_point(long object_index, union real_point3d *point);
struct observer_result const *render_interpolation_camera(short local_player_index,
	struct observer_result const *observer);
void render_interpolation_first_person(short local_player_index, long weapon_index, long animation_graph_index,
	struct real_matrix4x3 *node_matrices, short node_count, struct render_camera const *camera);
void render_interpolation_first_person_cut(short local_player_index);
float render_interpolation_game_time_sec(long ticks);

/* whether the map being loaded, by the name it was loaded by, is a
downloaded one, whose scripts may call and set less: one map sharing
downloaded, or one game.downloaded_maps names (port/linux/game/map_share.c) */
int map_share_map_downloaded(char const *map_name);

/* an IP address as the log may show it: a public one as a tag of the run's,
never whole (port/linux/src/log_address.c, log_address.h) */
const char *log_address(const unsigned char *bytes, int length, int port, char *text, int size);

/* the port's menus' screen for one of ui.map's, by name, else the name
(port/linux/game/menu_tags.c) */
char const *pc_menus_screen(char const *name);
/* debug.fixed_step: a game of this machine alone runs a tick a frame
(port/linux/src/port_config.c; game_time.c, main.c) */
int halo_fixed_step(void);
/* the Custom Edition tag cache window, or NULL unless the
game.custom_edition setting reserved it (port/linux/src/xbox_memory.c) */
void *halo_custom_edition_tag_cache(void);
/* where Halo PC keeps the channels of the pixels a Custom Edition bitmap
just arrived at (an enum custom_edition_channel_order,
port/linux/game/cache_file_formats.h), which the renderer then samples in
this build's order; forgotten together when the map goes
(port/linux/src/xbox_textures.c) */
void halo_custom_edition_texels_channels(const void *texels, unsigned char channel_order);
void halo_custom_edition_texels_register(const void *texels, unsigned char channel_order, int normalized);
void halo_custom_edition_texels_forget(void);
void halo_custom_edition_hud_meter(int active);
/* Scope mod pictures to this view's HUD draws (port/linux/src/d3d8_gl.c). */
void halo_mod_hud_draw(int active);
/* whether a Halo Custom Edition map's multiplayer vehicles are chosen by
their placements' spawn flags, as in retail Halo, and whether a vehicle
placement is placed in the running game
(port/linux/game/custom_edition_objects.c) */
struct scenario_object_datum;
unsigned char custom_edition_vehicles_by_placement(void);
unsigned char custom_edition_vehicle_placement_allowed(struct scenario_object_datum const *placement);

/* the width of the screen the game draws, 480 lines tall: the device's or
the display's shape, or 640 (port/linux/src/d3d8_gl.c) */
long halo_screen_width(void);
/* the screen's pixels to the Xbox's one (port/linux/src/d3d8_gl.c) */
float halo_screen_scale(void);
/* takes up a new width between frames (F11); returns the width */
long halo_screen_commit(void);
/* the shadow maps' pixels for each of their 128 texels each way, a power of
two (display.shadow_resolution) */
long halo_shadow_map_scale(void);
/* the next shadow's maps sized for its object, diameter pixels across in
the 480-line screen (render_objects.c), up to display.shadow_resolution */
void halo_shadow_map_size(float diameter);
/* a larger shadow map's blur from the primary map's surface into the
secondary's (rasterizer_xbox_shadows.c): FALSE where the game's passes
must draw it */
int halo_shadow_map_blur(const void *source, const void *destination);
/* the shadow whose maps are drawn or read next: its scale, and its slot of
a batch's maps of the slotted surface (rasterizer_xbox_shadows.c) */
void halo_shadow_map_select(long scale, long slot, const void *slotted);
/* how many slots of the blurred map past the first fit in bytes of the GPU's
memory, at display.shadow_resolution (rasterizer_xbox_shadows.c) */
long halo_shadow_map_slots(unsigned long bytes);
/* display.shadow_map_reuse: small shadows' kept maps reused (render_objects.c) */
int halo_shadow_map_reuse(void);
/* how many times the slots past the first were freed, with what they held */
unsigned long halo_shadow_map_slots_freed(void);
/* how many times a model's size in the 480-line screen's pixels to measure
it at (display.model_detail, source/models/models.c): level nonzero, to
choose its level of detail, otherwise whether it is drawn */
float halo_model_detail_scale(int level);
/* whether display.model_detail is "stock" (port/linux/src/d3d8_gl.c), for
each permutation's level (port/linux/game/model_detail.c) */
int halo_model_detail_stock(void);
/* while TRUE, drawing shifts right to center 640-column layouts */
void halo_screen_ui_offset(unsigned char centered);
/* the same for a player's view of a split screen (its width): a half
screen's 640 columns are centred as the screen's, a quarter's 320 in the
quarter; the shift in effect */
void halo_screen_ui_offset_view(long view_width);
long halo_screen_ui_offset_current(void);
/* (port/linux/game/menu_functions.c, for source/interface/ui_widget.c) the
network lobby, which reads every controller's events however many players
there are: another controller's START joins it, a player's B leaves it (its
handlers know each controller), where a screen of player 1's would read
theirs alone; and ADD PLAYER's screen, whose quarters are each a
controller's: the screen takes every controller's events, its widgets their
own controller's alone */
struct widget_instance;
unsigned char pc_menu_screen_reads_every_controller(struct widget_instance const *widget);
unsigned char pc_menu_screen_routes_by_controller(struct widget_instance const *widget);
/* a join can replace the screen before the widget tree is walked */
unsigned char pc_menu_join_update(struct widget_instance *screen);
/* the roster and ballot handle scrolling before the menu tabs between buttons */
unsigned char pc_menu_browser_star_click(struct widget_instance *widget, short x);
unsigned char pc_menu_lobby_scroll(struct widget_instance *screen, short x, short y, short steps);
unsigned char pc_menu_map_vote_scroll(struct widget_instance *widget, long steps);
/* names a model lighting vertex program, whose draws can be lit for each
pixel (port/linux/src/d3d8_gl.c, display.per_pixel_lighting) */
void halo_vertex_shader_lighting(unsigned long handle);
/* display.anti_aliasing's pass over a window's 3D view, before the HUD and
menus (source/render/render.c): the window's bounds on the screen */
void halo_screen_anti_alias(short x0, short y0, short x1, short y1);
void halo_surface_bloom_lightmap(int sand);
void halo_surface_bloom_end(void);
int halo_screen_bloom_active(void);
void halo_screen_bloom(short x0, short y0, short x1, short y1);
/* display.hdr's tone mapping of a window's 3D view, before its
anti-aliasing (source/render/render.c) */
void halo_screen_tone_map(short x0, short y0, short x1, short y1);
/* network.client_timeout_seconds, in milliseconds (port/linux/src/port_config.c) */
unsigned long network_client_timeout_milliseconds(void);
/* a dedicated server (halo --server: port/linux/src/server_mode.c,
port/linux/game/server_director.c; docs/dedicated_server.md): whether this
run is one; its start, before the game's (shell_xbox.c); its frames' pace
(main.c); the game's fatal error ended with (main.c); and the console's
output, which it logs and captures for its commands' replies (terminal.c) */
int halo_server_mode(void);
void server_mode_start(void);
void server_mode_pace_frame(void);
void server_fatal(char const *text);
void server_console_output(const char *text);
/* ... whether debug.txt's lines go to the standard error too
(server.log_debug_echo: errors.c) */
int halo_server_debug_echo(void);
/* ... the level its rotation plays next, NULL if none (game_engine.c) */
char const *server_director_first_level(void);
/* the deflection of a stick (0 the left, 1 the right) read as none, of
32767: input.left_stick_dead_zone and input.right_stick_dead_zone, else the
game's own (port/linux/src/xinput_sdl.c) */
short halo_stick_dead_range(short stick);
/* the mouse in the menus (source/interface/ui_widget.c) */
#include "halo_ui_pointer.h"
/* the debug camera's mouse and keys (source/camera/director.c): whether the
middle button, R and F are held, and the wheel's notches since the last call
(port/linux/src/xinput_sdl.c) */
int halo_linux_debug_camera_input(int *middle, int *up, int *down, float *wheel);
/* OpenCE Forge session and Monitor state (port/linux/game/forge_runtime_tags.c,
port/linux/game/forge_3d_mode.c) */
extern int g_forge_session_enabled;
int forge_is_unit_in_monitor_mode(long unit_index);
int forge_should_skip_netgame_equipment_spawn(
	long equipment_block_index,
	long definition_index,
	union real_point3d const *position);
/* ... and the local Forge editor's hooks in the game's loop, camera, scripts
and drawing (port/linux/game/forge_hooks.c) */
struct render_lighting;
struct real_matrix4x3;
void forge_frame_update(void);
void forge_hud_draw(short local_player_index);
void forge_director_update(void);
int forge_monitor_third_person(void);
int forge_monitor_hides_player_view(void);
int forge_suppresses_scripts(void);
int forge_console_command(char const *expression);
int forge_keeps_object_definition(void);
void forge_post_rasterize_objects_begin(void);
void forge_post_rasterize_objects_end(void);
int forge_render_model(
	long unique_identifier,
	struct render_lighting const *lighting,
	unsigned long flags,
	struct real_matrix4x3 const **node_matrices);

/* port/linux/src/shader_prepare.c, through the active GL backend. */
void render_prepare_map(char const *name);
void render_prepare_end(void);
/* port/linux/game/texture_prepare.c: bounded Xbox/CE preparation, default off. */
void texture_prepare_map(void);
int render_prepare_texture(void const *header);
/* port/linux/game/material_prepare.c: optional loading-only shader selection. */
#include "../game/material_prepare.h"
/* Read-only Forge sidecar runtime playback (port/linux/game/forge_sidecar.c). */
struct tag_block;
int forge_sidecar_uses_team_starts(void);
void forge_sidecar_prepare_map(char const *map_name);
void forge_sidecar_dispose_map(void);
void forge_sidecar_clear_selection(void);
void forge_sidecar_tick(void);
int forge_sidecar_should_skip_scenario_object(
	struct scenario_object_datum const *scenario_object,
	struct tag_block const *palette);
int forge_sidecar_should_skip_netgame_equipment_spawn(
	long equipment_block_index);

#endif
