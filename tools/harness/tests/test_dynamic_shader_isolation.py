"""Exercise real shader selection/caching and GPU guards with counted GL calls."""
import pytest
from tools.harness import CHECK_FAILED, build, enum_with, function, mutated, read, run, structure


def test_shadow_filter_across_map_loads():
    renderer = read('port/linux/src/d3d8_gl.c')
    types = structure(read('port/linux/src/xgpu.h'), 'nv2a_pixel_shader_key') + structure(renderer, 'fragment_entry')
    code = '\n'.join(function(renderer, name) for name in ('hash_words', 'words_equal', 'fragment_shader_get'))
    shader = build('shadow_filter_key', (('types.inc', types), ('under_test.inc', code)))
    status, output = run(shader, 'filters')
    assert status == 0, output


def executable(android=False, fault=None):
    renderer = read('port/linux/src/d3d8_gl.c')
    header = read('port/linux/src/xgpu.h')
    platform = '#define HALO_ANDROID 1\n#define HALO_GLES 1\n' if android else ''
    code = '\n'.join(structure(header, n) for n in ('nv2a_vertex_lighting', 'nv2a_pixel_shader_key'))
    code += '\n' + structure(renderer, 'vertex_element')
    code += '\n' + structure(renderer, 'vertex_shader_object')
    code += '\nstatic struct { struct vertex_shader_object *vertex_shader; } device;\n'
    code += enum_with(header, '_surface_bloom_sand') + '\n'
    code += '\n'.join(function(renderer, n) for n in (
        'vertex_shader_get', 'halo_surface_bloom_end', 'draw_program_link', 'draw_program_get'))
    if not android:
        code += '\n' + function(renderer, 'prepare_shadow_models')
    # Take the integration blocks verbatim, including their platform and
    # activation guards. The rest of prepare_draw concerns stock GPU state.
    init = function(renderer, 'program_initialize')
    init = init[init.index('#ifndef HALO_ANDROID\n\tentry->plasma_model_slots'):]
    init = init[:init.index('\n\tfor (stage =')]
    draw = function(renderer, 'prepare_draw')
    draw = draw[draw.index('#ifndef HALO_ANDROID\n\tif (entry->plasma_model_slots'):]
    draw = draw[:draw.index('\n\t/* the lights of a draw')]
    code += '\nstatic void initialize(struct program_entry *entry, BOOL plasma_model) {\n' + init + '\n}\n'
    code += '\nstatic void bind_model(struct program_entry *entry, unsigned int plasma_mask) {\nstruct nv2a_pixel_shader_key key = {0};\n' + draw + '\n}\n'
    if fault:
        code = mutated(code, *fault)
    return build('dynamic_shader_isolation', (('platform.inc', platform), ('under_test.inc', code)))


@pytest.mark.parametrize('android', [False, True])
@pytest.mark.parametrize('case', ['toggle', 'failure', 'surface_bloom', 'unmarked', 'gpu', 'shadows', 'unmarked_shadow', 'environment', 'combined'])
def test_isolation(case, android):
    status, output = run(executable(android), case)
    assert status == 0, output


@pytest.mark.parametrize('fault,case', [
    (('plasma_mask && program->plasma_model', 'program->plasma_model'), 'toggle'),
    (('failed = &program->plasma_lighting_failed;', 'failed = &program->lighting_failed;'), 'failure'),
    (('if (plasma_model)\n\t{\n\t\tentry->plasma_model_slots', 'if (TRUE)\n\t{\n\t\tentry->plasma_model_slots'), 'gpu'),
    (('if (plasma_mask != entry->uploaded_plasma_mask)', 'if (plasma_mask && plasma_mask != entry->uploaded_plasma_mask)'), 'gpu'),
    (('if (plasma_mask)\n\t\t\tplasma_occlusion_bind_model', 'if (TRUE)\n\t\t\tplasma_occlusion_bind_model'), 'gpu'),
    (('lit && model_shadow && program->plasma_model', 'FALSE'), 'unmarked_shadow'),
    (('(modern_shadows_model_mask() || modern_environment_model_active())',
      '((plasma_model && modern_shadows_model_mask()) || modern_environment_model_active())'), 'unmarked_shadow'),
])
def test_negative_control(fault, case):
    status, output = run(executable(fault=fault), case)
    assert status == CHECK_FAILED, output
