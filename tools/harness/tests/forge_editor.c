/*
FORGE_EDITOR.C (test)

Tests Forge 3D orientation math, gametype filter cycling/labels, canonical catalog hashing,
Phased physics flags, grab clamping, item unbury decision logic, nudge deltas, and hold-to-delete.
*/

#include "harness.h"

#include <math.h>
#include <stdint.h>

#include "under_test.inc"

int main(int argc, char **argv)
{
	const char *case_name = argc > 1 ? argv[1] : "";

	CASE("euler")
	{
		float tests[3][3] = {
			{ 0.5f, 0.25f, -0.4f },
			{ -2.1f, 0.0f, 1.2f },
			{ 1.1f, -0.7f, 0.3f }
		};
		int i;
		for (i = 0; i < 3; i++)
		{
			real_vector3d fwd, up;
			float y = 0.0f, p = 0.0f, r = 0.0f;
			euler_to_forward_up(tests[i][0], tests[i][1], tests[i][2], &fwd, &up);
			forward_up_to_euler(&fwd, &up, &y, &p, &r);
			CHECK(fabsf(up.k) > 0.0f || fabsf(tests[i][2]) > 0.0f, "valid up vector");
			CHECK(fabsf(y - tests[i][0]) < 1e-4f, "yaw round-trip failed");
			CHECK(fabsf(p - tests[i][1]) < 1e-4f, "pitch round-trip failed");
			CHECK(fabsf(r - tests[i][2]) < 1e-4f, "roll round-trip failed");
		}
	}
	else CASE("gametype")
	{
		uint16_t m = 0x0FFFu;
		m = cycle_gametype_flags(m, 1);
		CHECK(m == 0x0001u && strcmp(gametype_flags_label(m), "CTF Only") == 0, "expected CTF Only");
		m = cycle_gametype_flags(m, 1);
		CHECK(m == 0x0002u && strcmp(gametype_flags_label(m), "Slayer Only") == 0, "expected Slayer Only");
		m = cycle_gametype_flags(m, -1);
		CHECK(m == 0x0001u, "expected reverse step to CTF Only");
		CHECK(strcmp(gametype_flags_label(0), "All Modes (Default)") == 0, "0 maps to All Modes");
	}
	else CASE("hash")
	{
		uint32_t h1 = forge_compute_catalog_hash('scen', "scenery\\rocks\\BouldeR");
		uint32_t h2 = forge_compute_catalog_hash('scen', "SCENERY/Rocks/boulder");
		uint32_t h3 = forge_compute_catalog_hash('vehi', "scenery/rocks/boulder");
		CHECK(h1 != 0u && h1 == h2, "hash should normalize case and path separators");
		CHECK(h1 != h3, "hash should incorporate group_tag");
	}
	else CASE("input_suppress")
	{
		CHECK(forge_should_suppress_editor_input(0, 0, 0) == 0, "normal play should allow monitor input");
		CHECK(forge_should_suppress_editor_input(1, 0, 0) == 1, "pause menu must suppress monitor input");
		CHECK(forge_should_suppress_editor_input(0, 1, 0) == 1, "text chat typing must suppress monitor input");
		CHECK(forge_should_suppress_editor_input(0, 0, 1) == 1, "dev console must suppress monitor input");
		CHECK(forge_should_suppress_editor_input(0, 1, 1) == 1, "chat + console must suppress monitor input");
		CHECK(forge_should_suppress_editor_input(1, 1, 1) == 1, "all active must suppress monitor input");
	}
	else CASE("phased_flags")
	{
		unsigned long flags = 0UL;
		forge_apply_physics_mode_flags(&flags, _forge_physics_phased, 0);
		CHECK((flags & (1UL << _object_no_collisions_bit)) != 0UL,
			"Phased released must set _object_no_collisions_bit");
		CHECK((flags & (1UL << _object_forge_phased_bit)) != 0UL,
			"Phased released must set _object_forge_phased_bit");

		forge_apply_physics_mode_flags(&flags, _forge_physics_fixed, 0);
		CHECK((flags & (1UL << _object_no_collisions_bit)) == 0UL,
			"Fixed released must clear _object_no_collisions_bit");
		CHECK((flags & (1UL << _object_forge_phased_bit)) == 0UL,
			"Fixed released must clear _object_forge_phased_bit");

		forge_apply_physics_mode_flags(&flags, _forge_physics_normal, 1);
		CHECK((flags & (1UL << _object_no_collisions_bit)) != 0UL,
			"Held Normal object must disable collisions while dragged");
		CHECK((flags & (1UL << _object_forge_phased_bit)) == 0UL,
			"Held Normal object must keep phased bit cleared");
	}
	else CASE("grab_clamp")
	{
		CHECK(fabsf(forge_clamp_grab_distance(0.2f, 1.5f, 25.0f) - 1.5f) < 1e-5f, "clamp min");
		CHECK(fabsf(forge_clamp_grab_distance(40.0f, 1.5f, 25.0f) - 25.0f) < 1e-5f, "clamp max");
		CHECK(fabsf(forge_clamp_grab_distance(7.25f, 1.5f, 25.0f) - 7.25f) < 1e-5f, "mid passthrough");
	}
	else CASE("item_unbury")
	{
		float next_z = 0.0f;
		CHECK(forge_item_unbury_decide_pass(1, 0.25f, 12.0f, 0, 0.0f, &next_z) == 1,
			"inside solid object with only backface hit must lift");
		CHECK(fabsf(next_z - 12.05f) < 1e-4f, "lifted z must be top surface + 0.05");

		next_z = 0.0f;
		CHECK(forge_item_unbury_decide_pass(1, 0.50f, 15.0f, 1, 0.20f, &next_z) == 0,
			"closer front face means under an overhang, must not teleport above ceiling");

		CHECK(forge_item_unbury_decide_pass(0, 0.0f, 0.0f, 0, 0.0f, &next_z) == 0,
			"no backface hit leaves item unchanged");
	}
	else CASE("nudge_math")
	{
		float dx = 0.0f, dy = 0.0f, dz = 0.0f;
		float a1, a5;

		forge_compute_nudge_delta(1, -1, 1, 0.10f, 0, 1.57f, &dx, &dy, &dz);
		CHECK(fabsf(dx - 0.10f) < 1e-5f && fabsf(dy + 0.10f) < 1e-5f && fabsf(dz - 0.10f) < 1e-5f,
			"world axis nudge must ignore camera yaw");

		forge_compute_nudge_delta(0, 1, 0, 0.25f, 1, 0.0f, &dx, &dy, &dz);
		CHECK(fabsf(dx - 0.25f) < 1e-4f && fabsf(dy) < 1e-4f && fabsf(dz) < 1e-5f,
			"camera-aligned forward at yaw=0 must point along +X");

		forge_compute_nudge_delta(0, 1, 0, 0.25f, 1, 1.5707963f, &dx, &dy, &dz);
		CHECK(fabsf(dx) < 1e-4f && fabsf(dy - 0.25f) < 1e-4f && fabsf(dz) < 1e-5f,
			"camera-aligned forward at yaw=+90deg must point along +Y");

		a1 = forge_compute_nudge_angle_step(1, 0);
		a5 = forge_compute_nudge_angle_step(-1, 1);
		CHECK(fabsf(a1 - (3.14159265f / 180.0f)) < 1e-5f, "rot step 0 must be 1 deg");
		CHECK(fabsf(a5 + 5.0f * (3.14159265f / 180.0f)) < 1e-5f, "rot step 1 must be 5 deg");
	}
	else CASE("hold_delete")
	{
		float timer = 0.0f;
		int fired = 0;

		CHECK(forge_hold_to_delete_tick(0, 1, 1, 0.016f, &timer, &fired) == 1,
			"instant mode fires immediately on just_pressed");
		CHECK(forge_hold_to_delete_tick(0, 1, 0, 0.016f, &timer, &fired) == 0,
			"instant mode must not refire while held");

		forge_hold_to_delete_tick(0, 0, 0, 0.016f, &timer, &fired);
		CHECK(forge_hold_to_delete_tick(1, 1, 1, 0.20f, &timer, &fired) == 0,
			"hold mode must not fire at 0.20s");
		CHECK(forge_hold_to_delete_tick(1, 1, 0, 0.20f, &timer, &fired) == 0,
			"hold mode must not fire at 0.40s");
		CHECK(forge_hold_to_delete_tick(1, 0, 0, 0.016f, &timer, &fired) == 0 && timer == 0.0f,
			"releasing early resets hold timer");

		CHECK(forge_hold_to_delete_tick(1, 1, 1, 0.30f, &timer, &fired) == 0, "0.30s < 0.50s");
		CHECK(forge_hold_to_delete_tick(1, 1, 0, 0.25f, &timer, &fired) == 1, "0.55s >= 0.50s fires");
		CHECK(forge_hold_to_delete_tick(1, 1, 0, 0.25f, &timer, &fired) == 0, "latches after firing once");
	}
	else CASE("sidecar_delete_safety")
	{
		int is_user = 0;
		int i;

		CHECK(FORGE_MAX_PLACED_OBJECTS == FORGE_MAX_LIVE_INSTANCES,
			"placed_objects capacity must match live_instances capacity (1024)");

		/* A _forge filename suffix alone must NOT be treated as a Forge save without [OpenCE Forge Map] */
		s_mock_has_sidecar = 0;
		s_mock_sidecar_text[0] = '\0';
		CHECK(is_forge_created_map_file("custom_maps/bloodgulch_forge.map", "bloodgulch_forge", &is_user) == 0,
			"_forge suffix without [OpenCE Forge Map] sidecar must return 0");
		CHECK(is_forge_created_map_file(NULL, "bloodgulch_forge", NULL) == 0,
			"NULL map path with bare _forge leaf must return 0");

		/* Path traversal must fail validation even with valid sidecar text mock */
		s_mock_has_sidecar = 1;
		snprintf(s_mock_sidecar_text, sizeof(s_mock_sidecar_text), "[OpenCE Forge Map]\r\nForgeSource=UserCreated\r\n");
		CHECK(is_forge_created_map_file(NULL, "../evil", &is_user) == 0, "traversal leaf rejected");
		CHECK(is_forge_created_map_file(NULL, "arena", NULL) == 1, "valid leaf with [OpenCE Forge Map] detected");

		/* Deleting a Forge save must remove only .txt sidecars and NEVER .map or .bmp */
		s_deleted_count = 0;
		CHECK(forge_delete_sidecar_leaf("../evil") == 0 && s_deleted_count == 0, "traversal delete rejected");
		CHECK(forge_delete_sidecar_leaf("bloodgulch_forge") == 1 && s_deleted_count > 0, "valid sidecar delete runs");
		for (i = 0; i < s_deleted_count; i++)
		{
			CHECK(strstr(s_deleted_paths[i], ".map") == NULL, "delete must never remove .map");
			CHECK(strstr(s_deleted_paths[i], ".bmp") == NULL, "delete must never remove .bmp");
			CHECK(strstr(s_deleted_paths[i], ".txt") != NULL, "delete must only target .txt sidecars");
		}
	}
	else CASE("local_only_session")
	{
		/* Local session leaves Forge active */
		s_mock_game_connection = _game_connection_local;
		s_mock_net_client = NULL;
		s_mock_net_server = NULL;
		g_forge_session_enabled = 1;
		g_forge.mode = 1;
		g_forge.active_modal = 2;
		CHECK(forge_is_local_connection_only() == 1, "local connection check");
		forge_disable_if_network_session();
		CHECK(g_forge_session_enabled == 1 && g_forge.mode == 1, "local session must stay active");

		/* Network client (e.g. joining MP with Enemy Vehicle Entry bit 7) forces Forge OFF */
		s_mock_game_connection = _game_connection_network_client;
		forge_disable_if_network_session();
		CHECK(g_forge_session_enabled == 0 && g_forge.mode == _forge_mode_play && g_forge.active_modal == _forge_modal_none,
			"network client must force Forge disabled");

		/* Non-NULL network server also forces Forge OFF */
		s_mock_game_connection = _game_connection_local;
		s_mock_net_server = (void *)0x1;
		g_forge_session_enabled = 1;
		forge_disable_if_network_session();
		CHECK(g_forge_session_enabled == 0, "active network server must force Forge disabled");
	}
	else CASE("remap_stock_isolation")
	{
		s_mock_game_connection = _game_connection_local;
		g_forge_session_enabled = 0;
		CHECK(game_engine_remap_object_definition(0x42L) == (0x42L ^ 0x1000L),
			"disabled Forge must delegate object remapping to stock");

		g_forge_session_enabled = 1;
		s_mock_game_connection = _game_connection_network_client;
		CHECK(game_engine_remap_object_definition(0x42L) == (0x42L ^ 0x1000L),
			"network client must never bypass object remapping");

		s_mock_game_connection = _game_connection_local;
		CHECK(game_engine_remap_object_definition(0x42L) == 0x42L,
			"active local Forge bypasses object remapping");
	}
	else CASE("vehicle_copy_cooldown")
	{
		float min_small = forge_vehicle_min_separation(0.5f);
		float min_hog = forge_vehicle_min_separation(1.8f);
		float min_pelican = forge_vehicle_min_separation(8.0f);

		CHECK(fabsf(min_small - 2.4f) < 1e-4f, "small radius clamps min separation to >= 2.4");
		CHECK(fabsf(min_hog - (1.8f * 1.85f)) < 1e-4f, "warthog radius scales separation");
		CHECK(fabsf(min_pelican - (4.0f * 1.85f)) < 1e-4f, "huge radius clamps at 4.0 * 1.85");
		CHECK(forge_spheres_overlap_3d(1.0f, 2.0f, 3.0f, 2.0f, 2.0f, 3.0f, 3.0f) == 1,
			"spheres within min_dist overlap");
		CHECK(forge_spheres_overlap_3d(1.0f, 2.0f, 3.0f, 5.0f, 2.0f, 3.0f, 3.0f) == 0,
			"spheres outside min_dist are clear");

		CHECK(forge_vehicle_copy_cooldown_ready(0, 100u, 0u, 1000u) == 1,
			"first vehicle copy always allowed even early in session");
		CHECK(forge_vehicle_copy_cooldown_ready(1, 5000u, 5000u, 0u) == 1,
			"zero cooldown disables gating");
		CHECK(forge_vehicle_copy_cooldown_ready(1, 5999u, 5000u, 1000u) == 0,
			"vehicle copy blocked before 1000ms elapses");
		CHECK(forge_vehicle_copy_cooldown_ready(1, 6000u, 5000u, 1000u) == 1,
			"vehicle copy allowed at exact 1000ms boundary");
		CHECK(forge_vehicle_copy_cooldown_ready(1, 0x00000100u, 0xFFFFFE00u, 1000u) == 0,
			"wraparound delta 768ms < 1000ms remains blocked");
		CHECK(forge_vehicle_copy_cooldown_ready(1, 0x00000200u, 0xFFFFFE00u, 1000u) == 1,
			"wraparound delta 1024ms >= 1000ms is allowed");
	}
	else CASE("copy_stamp_mode")
	{
		CHECK(forge_copy_action_mode(-1, 0, 0, 0) == 1, "empty-handed copy uses aimed copy+grab");
		CHECK(forge_copy_action_mode(42, 0, 0, 0) == 2, "holding object copy stamps without releasing");
		CHECK(forge_copy_action_mode(0, 0, 0, 0) == 2, "slot 0 held counts as holding");
		CHECK(forge_copy_action_mode(5, 1, 0, 0) == 0, "modal open disables copy/stamp");
		CHECK(forge_copy_action_mode(5, 0, 1, 0) == 0, "holding rotate disables copy/stamp");
		CHECK(forge_copy_action_mode(5, 0, 0, 1) == 0, "koth group placement disables copy/stamp");
	}
	else CASE("nudge_rotation_lock")
	{
		CHECK(forge_should_follow_camera_yaw(3, 1, 0) == 1, "FOLLOW CAM follows view when not nudging");
		CHECK(forge_should_follow_camera_yaw(3, 0, 0) == 0, "WORLD LOCKED ignores view yaw");
		CHECK(forge_should_follow_camera_yaw(3, 1, 1) == 0, "Nudge mode locks held yaw against camera look");
		CHECK(forge_should_follow_camera_yaw(-1, 1, 0) == 0, "unheld ignores follow cam");

		CHECK(forge_should_mouse_rotate_held(1, 3, 0) == 1, "normal held rotate allows mouse look rotation");
		CHECK(forge_should_mouse_rotate_held(1, 3, 1) == 1, "Left Alt hold restores smooth mouse/stick rotation during Nudge mode");
		CHECK(forge_should_mouse_rotate_held(0, 3, 1) == 0, "unheld rot_holding=0 disables mouse rotation in Nudge mode");
		CHECK(forge_should_mouse_rotate_held(0, 3, 0) == 0, "unheld rot_holding=0 disables mouse rotation");
	}
	return 0;
}
