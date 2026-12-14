"""Forge 3D editor math, physics flags, nudge deltas, hold-to-delete, and catalog hashing."""
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import CHECK_FAILED, build, enum_with, function, mutated, read, run


def generated(fault=None):
    m3d = read("port/linux/game/forge_3d_mode.c")
    rt = read("port/linux/game/forge_runtime_tags.c")
    hk = read("port/linux/game/forge_hooks.c")
    sc = read("port/linux/game/forge_sidecar.c")
    fe = read("port/linux/game/forge_engine.h")
    fcb = read("port/linux/game/forge_cache_builder.h")
    oh = read("source/objects/objects.h")

    types = "\n".join([
        enum_with(fe, "_forge_physics_phased"),
        enum_with(oh, "_object_forge_phased_bit"),
        "#ifndef NONE",
        "#define NONE (-1)",
        "#endif",
        "#define FORGE_MAX_PLACED_OBJECTS 1024" if "#define FORGE_MAX_PLACED_OBJECTS 1024" in fcb else "#define FORGE_MAX_PLACED_OBJECTS 512",
        "#define FORGE_MAX_LIVE_INSTANCES 1024",
        "#ifndef SET_FLAG",
        "#define SET_FLAG(flags, bit, val) ((val) ? ((flags) |= (1UL << (bit))) : ((flags) &= ~(1UL << (bit))))",
        "#endif",
        "#ifndef TRUE",
        "#define TRUE 1",
        "#define FALSE 0",
        "#endif",
        "#ifndef _WIN32",
        "#define _stricmp strcasecmp",
        "#endif",
        "#define _game_connection_local 0",
        "#define _game_connection_network_client 2",
        "#define _forge_mode_play 0",
        "#define _forge_modal_none 0",
        "static int g_forge_session_enabled = 0;",
        "static struct { int mode; int active_modal; } g_forge = { 0, 0 };",
        "static short s_mock_game_connection = 0;",
        "static void *s_mock_net_client = NULL;",
        "static void *s_mock_net_server = NULL;",
        "static short game_connection(void) { return s_mock_game_connection; }",
        "static void *global_network_game_client_get(void) { return s_mock_net_client; }",
        "static void *global_network_game_server_get(void) { return s_mock_net_server; }",
        "static long orig_game_engine_remap_object_definition(long def) { return def ^ 0x1000L; }",
        "static int s_mock_has_sidecar = 0;",
        "static char s_mock_sidecar_text[256] = \"\";",
        "static char s_deleted_paths[32][256];",
        "static int s_deleted_count = 0;",
        "static FILE *mock_open_rb(char const *p, char const *m) { (void)p; (void)m; return s_mock_has_sidecar ? (FILE *)0x1 : NULL; }",
        "static size_t mock_fread(void *buf, size_t s, size_t n, FILE *f) {",
        "    size_t len = strlen(s_mock_sidecar_text);",
        "    size_t cap = s * n;",
        "    (void)f;",
        "    if (len > cap) len = cap;",
        "    memcpy(buf, s_mock_sidecar_text, len);",
        "    return len;",
        "}",
        "static int mock_fclose(FILE *f) { (void)f; return 0; }",
        "static int mock_remove_path(char const *p) {",
        "    if (p && s_deleted_count < 32) { snprintf(s_deleted_paths[s_deleted_count++], 256, \"%s\", p); }",
        "    return 0;",
        "}",
        "static void platform_translate_path(char const *x, char *out, unsigned long sz) { snprintf(out, sz, \"HOST/%s\", x ? x : \"\"); }",
        "#define forge_open_data_file_rb(p) mock_open_rb((p), \"rb\")",
        "#define forge_host_remove(p) mock_remove_path((p))",
        "#define remove(p) mock_remove_path((p))",
        "#define fread(b, s, n, f) mock_fread((b), (s), (n), (f))",
        "#define fclose(f) mock_fclose((f))",
    ])

    code = "\n".join([
        function(m3d, "euler_to_forward_up"),
        function(m3d, "forward_up_to_euler"),
        function(m3d, "gametype_flags_label"),
        function(m3d, "cycle_gametype_flags"),
        function(m3d, "forge_should_suppress_editor_input"),
        function(m3d, "forge_apply_physics_mode_flags"),
        function(m3d, "forge_clamp_grab_distance"),
        function(m3d, "forge_item_unbury_decide_pass"),
        function(m3d, "forge_compute_nudge_delta"),
        function(m3d, "forge_compute_nudge_angle_step"),
        function(m3d, "forge_vehicle_min_separation"),
        function(m3d, "forge_spheres_overlap_3d"),
        function(m3d, "forge_vehicle_copy_cooldown_ready"),
        function(m3d, "forge_copy_action_mode"),
        function(m3d, "forge_should_follow_camera_yaw"),
        function(m3d, "forge_should_mouse_rotate_held"),
        function(m3d, "forge_hold_to_delete_tick"),
        function(rt, "forge_compute_catalog_hash"),
        function(sc, "forge_validate_map_leaf"),
        function(hk, "is_forge_created_map_file"),
        function(hk, "forge_delete_sidecar_leaf"),
        function(hk, "forge_is_local_connection_only"),
        function(hk, "forge_disable_if_network_session"),
        function(hk, "game_engine_remap_object_definition"),
        "#undef forge_open_data_file_rb",
        "#undef forge_host_remove",
        "#undef remove",
        "#undef fread",
        "#undef fclose",
    ])
    if fault:
        code = mutated(code, *fault)
    return (("under_test.inc", types + "\n" + code),)


@pytest.mark.parametrize("case", [
    "euler", "gametype", "hash", "input_suppress",
    "phased_flags", "grab_clamp", "item_unbury", "nudge_math", "hold_delete",
    "sidecar_delete_safety", "local_only_session", "remap_stock_isolation",
    "vehicle_copy_cooldown", "copy_stamp_mode", "nudge_rotation_lock",
])
def test_case(case):
    status, output = run(build("forge_editor", generated()), case)
    assert status == 0, output


def test_no_runtime_tag_injection_or_suffix_delete():
    root = Path(__file__).resolve().parents[3]
    forbidden = [
        "cache_files_set_tag_instances",
        "forge_append_runtime_tag_instance",
        "patch_forge_device_tag_runtime",
        "get_or_create_translucent_marker_shader",
        "forge_ensure_pause_menu_save_button",
        "is_leaf_named_forge_suffix",
        "forge_variant_is_forge_mode",
        "forge_sync_session_enabled_from_network",
        "item_definition_get",
        "idef->item.flags",
        "forge_network_send_",
        "forge_send_packet_to_host",
        "forge_player_profile_get",
    ]
    for path in sorted((root / "port/linux/game").glob("forge_*.[ch]")):
        text = path.read_text(encoding="utf-8")
        for sym in forbidden:
            assert sym not in text, f"{sym} must stay removed in {path.name}"


@pytest.mark.parametrize("fault,case", [
    (('up->k = cp * cr;', 'up->k = -cp * cr;'), 'euler'),
    (('cur = (cur + 6 + dir) % 6;', 'cur = (cur + 6) % 6;'), 'gametype'),
    (('if (c == \'/\')\n\t\t\t\tc = \'\\\\\';', 'if (0)\n\t\t\t\tc = \'\\\\\';'), 'hash'),
    (('(ui_active || chat_typing || console_active)', '(ui_active || console_active)'), 'input_suppress'),
    (('SET_FLAG(*io_flags, _object_forge_phased_bit, is_phased ? TRUE : FALSE);',
      'SET_FLAG(*io_flags, _object_forge_phased_bit, FALSE);'), 'phased_flags'),
    (('if (dist > max_d)\n\t\treturn max_d;', 'if (0)\n\t\treturn max_d;'), 'grab_clamp'),
    (('if (has_front_hit && front_t >= 0.0f && front_t < back_t - 0.0005f)', 'if (0)'), 'item_unbury'),
    (('dx = ((float)axis_y * fy + (float)axis_x * sy) * step_size;',
      'dx = (float)axis_x * step_size;'), 'nudge_math'),
    (('if (*io_timer >= 0.5f)', 'if (*io_timer >= 0.05f)'), 'hold_delete'),
    (('static char const *const s_sidecar_exts[3] = { ".txt", ".txt.prev", ".txt.tmp" };',
      'static char const *const s_sidecar_exts[3] = { ".txt", ".map", ".bmp" };'), 'sidecar_delete_safety'),
    (('if (!forge_is_local_connection_only())', 'if (0)'), 'local_only_session'),
    (('if (g_forge_session_enabled && game_connection() == _game_connection_local)',
      'if (g_forge_session_enabled)'), 'remap_stock_isolation'),
    (('((uint32_t)(now_ms - last_ms) >= cooldown_ms) ? 1 : 0;', '1;'), 'vehicle_copy_cooldown'),
    (('return (grabbed_live_idx >= 0) ? 2 : 1;', 'return 1;'), 'copy_stamp_mode'),
    (('(grabbed_live_idx >= 0 && held_facing_mode != 0 && !nudge_mode_active)',
      '(grabbed_live_idx >= 0 && held_facing_mode != 0)'), 'nudge_rotation_lock'),
    (('return rot_holding ? 1 : 0;', 'return (rot_holding && !nudge_mode_active) ? 1 : 0;'), 'nudge_rotation_lock'),
])
def test_negative_control(fault, case):
    status, output = run(build("forge_editor", generated(fault)), case)
    assert status == CHECK_FAILED, output
