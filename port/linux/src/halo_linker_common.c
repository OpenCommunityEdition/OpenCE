/*
HALO_LINKER_COMMON.C

Game definitions the link needs that no reconstructed translation unit
provides yet. Nothing here is decompiled game code; every definition is
weak, and must be removed once an owning unit defines the symbol. On
Windows COFF a weak fallback can override a tentative COMMON definition
in the owning unit, truncating a struct that grew past its retail size.

Globals: in the January image these are tentative definitions that the
linker pooled into one COMMON block. COMMON storage is zero filled, so each
is zeroed storage here. The sizes come from the spacing of the symbols in
the January image and so are upper bounds of the real sizes; the declared
type is noted beside each.

Functions: fast_ftol_C is a Halo function that is still missing from the
reconstruction.
*/

#include <math.h>

/* ---------- pooled COMMON globals */

#define HALO_COMMON(name, size) \
	__attribute__((weak, aligned(16))) unsigned char name[size]

HALO_COMMON(ai_globals, 12); /* struct ai_globals_data *ai_globals */
HALO_COMMON(blur_shader, 256); /* struct pixel_shader_definition blur_shader */
HALO_COMMON(cached_player_profile, 156); /* struct cached_player_profile_entry cached_player_profile[3] */
HALO_COMMON(cached_variant_profile, 352); /* struct cached_variant_profile_entry cached_variant_profile[3] */
HALO_COMMON(cheat, 12); /* byte cheat[] */
HALO_COMMON(collision_debug, 1); /* byte collision_debug[] */
HALO_COMMON(collision_debug_features, 1); /* byte collision_debug_features[] */
HALO_COMMON(collision_debug_flag_back_facing_surfaces, 1); /* byte collision_debug_flag_back_facing_surfaces[] */
HALO_COMMON(collision_debug_flag_ignore_breakable_surfaces, 1); /* byte collision_debug_flag_ignore_breakable_surfaces[] */
HALO_COMMON(collision_debug_flag_ignore_two_sided_surfaces, 1); /* byte collision_debug_flag_ignore_two_sided_surfaces[] */
HALO_COMMON(collision_debug_flag_objects_bipeds, 1); /* byte collision_debug_flag_objects_bipeds[] */
HALO_COMMON(collision_debug_flag_objects_controls, 1); /* byte collision_debug_flag_objects_controls[] */
HALO_COMMON(collision_debug_flag_objects_equipment, 1); /* byte collision_debug_flag_objects_equipment[] */
HALO_COMMON(collision_debug_flag_objects_light_fixtures, 1); /* byte collision_debug_flag_objects_light_fixtures[] */
HALO_COMMON(collision_debug_flag_objects_machines, 1); /* byte collision_debug_flag_objects_machines[] */
HALO_COMMON(collision_debug_flag_objects_placeholders, 1); /* byte collision_debug_flag_objects_placeholders[] */
HALO_COMMON(collision_debug_flag_objects_projectiles, 1); /* byte collision_debug_flag_objects_projectiles[] */
HALO_COMMON(collision_debug_flag_objects_scenery, 1); /* byte collision_debug_flag_objects_scenery[] */
HALO_COMMON(collision_debug_flag_objects_vehicles, 1); /* byte collision_debug_flag_objects_vehicles[] */
HALO_COMMON(collision_debug_flag_objects_weapons, 1); /* byte collision_debug_flag_objects_weapons[] */
HALO_COMMON(collision_debug_flag_skip_passthrough_bipeds, 1); /* byte collision_debug_flag_skip_passthrough_bipeds[] */
HALO_COMMON(collision_debug_flag_try_to_keep_location_valid, 1); /* byte collision_debug_flag_try_to_keep_location_valid[] */
HALO_COMMON(collision_debug_flag_use_vehicle_physics, 1); /* byte collision_debug_flag_use_vehicle_physics[] */
HALO_COMMON(collision_debug_flags, 4); /* unsigned long collision_debug_flags */
HALO_COMMON(collision_debug_phantom_bsp_point, 12); /* real_point3d collision_debug_phantom_bsp_point */
HALO_COMMON(collision_debug_point, 12); /* real_point3d collision_debug_point */
HALO_COMMON(collision_debug_repeat, 1); /* boolean collision_debug_repeat */
HALO_COMMON(collision_debug_spray, 1); /* byte collision_debug_spray[] */
HALO_COMMON(collision_debug_vector, 16); /* real_vector3d collision_debug_vector */
HALO_COMMON(contrail_data, 4); /* struct data_array *contrail_data */
HALO_COMMON(contrail_point_data, 4); /* struct data_array *contrail_point_data */
HALO_COMMON(conversation_data, 20); /* struct data_array *conversation_data */
HALO_COMMON(current_time, 4); /* unsigned long current_time */
HALO_COMMON(debug_ignore_broken_surfaces, 1); /* boolean debug_ignore_broken_surfaces */
HALO_COMMON(debug_objects, 4); /* byte debug_objects[] */
HALO_COMMON(debug_objects_biped_autoaim_pills, 1); /* byte debug_objects_biped_autoaim_pills[] */
HALO_COMMON(debug_objects_biped_physics_pills, 2); /* byte debug_objects_biped_physics_pills[] */
HALO_COMMON(debug_objects_devices, 4); /* boolean debug_objects_devices */
HALO_COMMON(debug_objects_vehicle_powered_mass_points, 1); /* byte debug_objects_vehicle_powered_mass_points[] */
HALO_COMMON(debug_obstacle_path_finishing, 3); /* boolean debug_obstacle_path_finishing */
HALO_COMMON(debug_obstacle_path_goal_point, 12); /* byte debug_obstacle_path_goal_point[] */
HALO_COMMON(debug_obstacle_path_goal_surface_index, 8); /* byte debug_obstacle_path_goal_surface_index[] */
HALO_COMMON(debug_obstacle_path_radius, 4); /* real debug_obstacle_path_radius */
HALO_COMMON(debug_obstacle_path_start_point, 12); /* byte debug_obstacle_path_start_point[] */
HALO_COMMON(debug_obstacle_path_start_surface_index, 4); /* byte debug_obstacle_path_start_surface_index[] */
HALO_COMMON(debug_sound_environment, 4); /* boolean debug_sound_environment */
HALO_COMMON(device_groups_data, 24); /* struct data_array *device_groups_data */
HALO_COMMON(dsound_globals, 30924); /* struct dsound_globals dsound_globals */
HALO_COMMON(effect_data, 4); /* struct data_array *effect_data */
HALO_COMMON(error_globals, 2080); /* struct error_global_data error_globals */
HALO_COMMON(game_engine_globals, 36); /* struct game_engine_globals game_engine_globals */
HALO_COMMON(game_variant_global, 112); /* struct game_variant game_variant_global */
HALO_COMMON(global_address, 12); /* XNADDR global_address */
HALO_COMMON(global_ai_debug_string_position, 4); /* short global_ai_debug_string_position */
HALO_COMMON(global_d3d_caps, 224); /* D3DCAPS8 global_d3d_caps */
HALO_COMMON(global_decal_data, 4); /* struct data_array *global_decal_data */
HALO_COMMON(global_frame_parameters, 8); /* struct rasterizer_frame_begin_parameters global_frame_parameters */
HALO_COMMON(global_key, 16); /* XNKEY global_key */
HALO_COMMON(global_key_id, 8); /* XNKID global_key_id */
HALO_COMMON(global_nonce, 8); /* byte global_nonce[TRANSPORT_NONCE_LENGTH] */
HALO_COMMON(global_stage, 192); /* struct game_engine_stage global_stage */
HALO_COMMON(global_tag_instances, 4); /* struct cache_file_tag_instance *global_tag_instances */
HALO_COMMON(global_window_parameters, 600); /* struct rasterizer_window_begin_parameters global_window_parameters */
HALO_COMMON(interrupt_result, 24); /* HRESULT interrupt_result */
HALO_COMMON(particle_data, 4); /* struct data_array *particle_data */
HALO_COMMON(pixel_shader, 256); /* struct pixel_shader_definition pixel_shader */
HALO_COMMON(profile_display, 1); /* byte profile_display[] */
HALO_COMMON(profile_graph, 1); /* byte profile_graph[] */
HALO_COMMON(prop_data, 4); /* struct data_array *prop_data */
HALO_COMMON(rasterizer_frame_statistics, 368); /* struct rasterizer_frame_statistics_globals rasterizer_frame_statistics */
HALO_COMMON(rasterizer_lights, 7200); /* struct rasterizer_lights_globals_prefix rasterizer_lights */
HALO_COMMON(rasterizer_model_cortana_hack, 16); /* boolean rasterizer_model_cortana_hack */
HALO_COMMON(regular_shader, 240); /* struct pixel_shader_definition regular_shader */
HALO_COMMON(render_model_index_counts, 1); /* byte render_model_index_counts[] */
HALO_COMMON(render_model_markers, 1); /* byte render_model_markers[] */
HALO_COMMON(render_model_no_geometry, 1); /* byte render_model_no_geometry[] */
HALO_COMMON(render_model_nodes, 1); /* byte render_model_nodes[] */
HALO_COMMON(render_model_vertex_counts, 1); /* byte render_model_vertex_counts[] */
HALO_COMMON(renderstate_table, 576); /* unsigned long renderstate_table[D3DRS_MAX] */
HALO_COMMON(scenario_globals, 4); /* struct scenario_globals *scenario_globals */
HALO_COMMON(texture_table, 32); /* D3DBaseTexture *texture_table[D3DTSS_MAXSTAGES] */
HALO_COMMON(texturestagestate_table, 512); /* unsigned long texturestagestate_table[D3DTSS_MAXSTAGES][D3DTSS_MAX] */
HALO_COMMON(timeout_for_endgame_sound, 28); /* long timeout_for_endgame_sound */
HALO_COMMON(window_globals, 160); /* struct window_globals_prefix window_globals */

/* ---------- functions */

/* Round-to-integer as the x87 does in the current rounding mode, like the
inline fast_ftol in cseries.h (fld/fistp). */
__attribute__((weak)) long fast_ftol_C(float value)
{
	return lrintf(value);
}
