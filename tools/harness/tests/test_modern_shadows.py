"""Exercise actual feature-light eligibility, shadow selection and lifecycle."""
from tools.harness import CHECK_FAILED, build, constant, enum_with, function, read, run, structure


def test_shadow_caster_opacity():
    source = read('port/linux/src/xbox_textures.c')
    code = enum_with(source, '_texel_dxt1') + function(source, 'base_level_opaque')
    status, output = run(build('shadow_opacity', (('under_test.inc', code),)), 'alpha')
    assert status == 0, output


def test_immutable_caster_mask():
    bridge = read('port/linux/src/mcc_texture_bridge.c')
    textures = read('port/linux/src/xbox_textures.c')
    code = bridge[bridge.index('#define MCC_TEXTURE_BUCKETS'):bridge.index('int config_boolean')]
    code += function(textures, 'xgpu_upload_shadow_mask')
    code += bridge[bridge.index('static unsigned long shadow_mask_bytes;'):bridge.index('#endif\n\nvoid mcc_texture_bridge_dispose')]
    code += function(bridge, 'mcc_texture_bridge_dispose')
    status, output = run(build('shadow_mask', (('under_test.inc', code),)), 'mask')
    assert status == 0, output


def test_model_shadow_coverage_requires_unmodified_alpha():
    shader = read('port/linux/src/nv2a_psh.c')
    states = read('port/include/xdk/xdk_pdb.h')
    parts = [
        enum_with(states, 'D3DRS_PSALPHAINPUTS0'), enum_with(states, 'D3DCMP_GREATER'),
        enum_with(shader, '_register_t0'), enum_with(shader, '_mode_project2d'),
        structure(read('port/linux/src/xgpu.h'), 'nv2a_pixel_shader_key'),
        function(shader, 'stage_mode'), function(shader, 'model_texture_coverage'),
    ]
    binary = build('model_shadow_coverage', (('under_test.inc', '\n'.join(parts)),))
    status, output = run(binary, 'coverage')
    assert status == 0, output


def test_shadow_model_detail_combiners():
    shader = read('port/linux/src/nv2a_psh.c')
    parts = [
        enum_with(read('port/include/xdk/xdk_pdb.h'), 'D3DRS_PSALPHAINPUTS0'),
        enum_with(shader, '_register_t1'),
        structure(read('port/linux/src/xgpu.h'), 'nv2a_pixel_shader_key'),
        function(shader, 'inputs_read_r0_alpha'), function(shader, 'discard_dead_r0_alpha'),
        function(shader, 'model_detail_supported'),
        function(shader, 'nv2a_model_detail_blend'),
    ]
    binary = build('model_detail_combiner', (('under_test.inc', '\n'.join(parts)),))
    status, output = run(binary, 'detail')
    assert status == 0, output


def test_world_shadow_rejection_requires_the_matching_combiners():
    shader = read('port/linux/src/nv2a_psh.c')
    states = read('port/include/xdk/xdk_pdb.h')
    parts = [
        enum_with(states, 'D3DRS_PSALPHAINPUTS0'), enum_with(states, 'D3DCMP_GREATER'),
        enum_with(shader, '_register_t1'),
        structure(read('port/linux/src/xgpu.h'), 'nv2a_pixel_shader_key'),
        function(shader, 'can_skip_unlit_diffuse_shadow'),
        function(shader, 'combiner_uses_t1'), function(shader, 'can_defer_specular_shadow'),
    ]
    binary = build('world_shadow_receiver', (('under_test.inc', '\n'.join(parts)),))
    status, output = run(binary, 'world')
    assert status == 0, output


def test_native_map_light_selection():
    source = function(read('source/objects/object_lights.c'), 'light_port_authored_dynamic')
    status, output = run(build('authored_shadow_light', (('under_test.inc', source),)), 'sources')
    assert status == 0, output


def test_shared_resolution_bounds():
    source = read('port/linux/src/d3d8_gl.c')
    code = ''.join(f'#define {name} {constant(source, name)}\n' for name in
                   ('SHADOW_MAP_SIZE', 'SHADOW_MAP_MAXIMUM_SCALE'))
    code += function(source, 'shadow_scale_choose')
    status, output = run(build('shadow_resolution', (('under_test.inc', code),)), 'sizes')
    assert status == 0, output


def test_mesh_cache_preserves_vertex_and_triangle_identity():
    source = read('port/linux/game/modern_shadows.c')
    code = function(source, 'mesh_bucket') + function(source, 'shadow_model_indices')
    status, output = run(build('modern_mesh_index', (('under_test.inc', code),)), 'all')
    assert status == 0, output


def test_selection_and_lifecycle():
    check_selection(2)
    check_selection(constant(read('port/linux/include/modern_shadows.h'), 'MODERN_SHADOW_LIGHTS'))


def test_initial_loading_screen_lifetime():
    loading = read('port/linux/game/map_loading.c')
    shadow = function(read('port/linux/game/modern_shadows.c'), 'modern_shadows_prepare_loaded_map')
    binary = build('map_loading', (('loading.inc', loading[loading.index('static int active'):]),
                                   ('initial_shadow.inc', shadow)))
    status, output = run(binary, 'initial')
    assert status == 0, output


def test_transparent_model_materials():
    code = function(read('port/linux/game/material_prepare.c'), 'transparent_model_materials')
    binary = build('transparent_model_materials', (('under_test.inc', code),))
    status, output = run(binary, 'model')
    assert status == 0, output


def test_initial_shadow_program_links():
    source = read('port/linux/src/d3d8_gl.c')
    start = source.index('static struct shadow_program_pair *shadow_pairs;')
    end = source.index('static void prepare_shadow_models(', start)
    code = structure(source, 'shadow_program_pair') + source[start:end]
    binary = build('shadow_program_loading', (('under_test.inc', code),))
    for case in ('parallel', 'unlimited', 'serial'):
        status, output = run(binary, case)
        assert status == 0, output


def check_selection(budget, fault=False):
    source = read('port/linux/game/modern_shadows.c')
    code = source[source.index('static int part_count;'):source.index('static int setting(void)')]
    code += function(read('port/linux/game/plasma_lighting.c'), 'plasma_lighting_selected')
    for name in ('setting', 'modern_shadows_set_renderer', 'modern_shadows_soft_available', 'modern_shadows_requested_mode', 'modern_shadows_map_loaded', 'modern_shadows_filter',
                 'forget_shadow_geometry', 'modern_shadows_reset', 'modern_shadows_window',
                 'modern_shadows_submitted', 'modern_shadows_model_slot',
                 'map_for', 'model_map', 'modern_shadows_map', 'modern_shadows_model_mask', 'modern_shadows_selected',
                 'modern_shadows_receiver', 'modern_shadows_view_receiver', 'modern_shadows_collision_owner',
                 'modern_shadows_cancel', 'modern_shadows_world_begin',
                 'modern_shadows_world_end', 'modern_shadows_world_stage',
                 'modern_shadows_world_extent', 'select_light', 'select_lights', 'viewmodel_light_mask', 'modern_shadows_prepare'):
        code += function(source, name)
    if fault:
        code = code.replace('unshadowed_object(selections[map].unshadowed_owner, receiver_object)', 'FALSE')
    status, output = run(build('modern_shadows', (('under_test.inc', code),
                        ('grenade_shadow.inc', structure(read('port/linux/game/plasma_lighting.h'), 'plasma_shadow_source')),
                        ('budget.inc', f'#define MODERN_SHADOW_LIGHTS {budget}\n'))), 'all')
    assert status == (CHECK_FAILED if fault else 0), output


def test_external_pass_handoff():
    renderer = read('port/linux/src/d3d8_gl.c')
    code = function(renderer, 'xgpu_gl_state_invalidate')
    code += function(renderer, 'xgpu_gl_end_external_pass')
    draw = function(renderer, 'prepare_draw')
    fallback = draw[draw.index('\t/* A failed shadow receiver'):]
    fallback = fallback[:fallback.index('#endif')]
    code += ('\nstatic void fallback_binding(int shadow_world, int mode) {\n'
             'struct nv2a_pixel_shader_key key = {0}; struct draw_uniforms uniforms;\n'
             'key.modern_shadow = mode;\n'+fallback+'}\n')
    status, output = run(build('modern_shadow_state', (('under_test.inc', code),)), 'state')
    assert status == 0, output


def test_viewmodel_pose_and_visibility():
    code = function(read('port/linux/game/modern_shadows_first_person.inl'), 'modern_shadows_viewmodel')
    code += function(read('port/linux/game/modern_shadows.c'), 'viewmodel_casters')
    status, output = run(build('modern_shadow_viewmodel', (('under_test.inc', code),)), 'pose')
    assert status == 0, output


def test_shadow_draw_keeps_pose_and_cutout_state():
    code = function(read('port/linux/src/modern_shadows_gl.c'), 'bind_caster_draw')
    status, output = run(build('modern_draw_state', (('under_test.inc', code),)), 'all')
    assert status == 0, output


def test_receiver_specific_depth_maps():
    import re
    source = read('port/linux/src/modern_shadows_gl.c')
    header = read('port/linux/include/modern_shadows.h')
    code = re.sub(r'^#include.*$', '', header, flags=re.M)
    # The GL owner is tested with mocked driver calls, using its actual queue,
    # pass dispatch, lazy resource creation and receiver binding.
    code = code[code.index('struct modern_shadow_vertex'):]
    code = code[:code.index('/* Meshes are immutable')] + re.search(
        r'struct modern_shadow_uniforms\s*\{[^}]+\};', header)[0]
    code += source[source.index('enum { SHADOW_MESHES'):source.index('static void create_depth_cube')]
    code += function(read('port/linux/src/modern_spots_gl.inl'), 'modern_spot_fit_objects')
    code += function(read('port/linux/src/modern_environment_gl.inl'), 'sun_object_batch')
    code += function(source, 'prepare_depth_cube') + function(source, 'modern_shadow_begin')
    code += source[source.index('int modern_shadow_draw('):source.index('void modern_shadow_clear_draws(')]
    for name in ('modern_shadow_clear_draws', 'dispose_shadow_meshes', 'modern_shadow_dispose', 'modern_shadow_bind'):
        code += function(source, name)
    status, output = run(build('modern_shadow_maps', (('under_test.inc', code),)), 'maps')
    assert status == 0, output


def test_materials_and_animated_casters():
    source = read('port/linux/game/modern_shadows.c')
    code = source[source.index('struct shadow_geometry'):source.index('typedef char shadow_part_size')]
    raster = read('source/rasterizer/rasterizer.h')
    code += enum_with(raster, '_rasterizer_geometry_red_flag_bit') + '\n'
    code += next(line for line in raster.splitlines() if line.startswith('#define RASTERIZER_FLAG_TEAM_MASK')) + '\n'
    code += function(read('source/rasterizer/rasterizer_model_types.h'), 'model_base_map_permutation')
    code += function(source, 'material') + function(source, 'model_caster')
    status, output = run(build('modern_shadow_casters', (('under_test.inc', code),)), 'casters')
    assert status == 0, output


def test_player_and_npc_held_objects():
    source = read('port/linux/game/modern_shadows.c')
    code = ''.join(function(source, name) for name in ('unshadowed_object', 'caster_camouflage', 'object_model_caster', 'object_casters'))
    code += function(read('port/linux/game/modern_spots.inl'), 'flashlight_object_casters')
    status, output = run(build('modern_shadow_objects', (('under_test.inc', code),)), 'objects')
    assert status == 0, output


def test_owner_receiver_exemption_is_required():
    check_selection(2, fault=True)


def test_owner_caster_exemption_is_required():
    source = read('port/linux/game/modern_shadows.c')
    code = ''.join(function(source, name) for name in ('unshadowed_object', 'caster_camouflage', 'object_model_caster', 'object_casters'))
    code += function(read('port/linux/game/modern_spots.inl'), 'flashlight_object_casters')
    code = code.replace('unshadowed_object(unshadowed_owner, iterator.index)', 'FALSE')
    status, output = run(build('modern_shadow_objects', (('under_test.inc', code),)), 'objects')
    assert status == CHECK_FAILED, output


def test_seated_occupant_exemption_is_required():
    source = read('port/linux/game/modern_shadows.c')
    code = ''.join(function(source, name) for name in ('unshadowed_object', 'caster_camouflage', 'object_model_caster', 'object_casters'))
    code += function(read('port/linux/game/modern_spots.inl'), 'flashlight_object_casters')
    code = code.replace('unit->unit.parent_seat_index != NONE', 'unit->unit.parent_seat_index == NONE')
    status, output = run(build('modern_shadow_objects', (('under_test.inc', code),)), 'objects')
    assert status == CHECK_FAILED, output
