"""Exercise the material decision and the lifetime of the lightmap output."""
from tools.harness import build, enum_with, function, read, run


def test_surface_bloom_lightmaps():
    environment = read('source/rasterizer/xbox/rasterizer_xbox_environment.c')
    renderer = read('port/linux/src/d3d8_gl.c')
    draw = function(environment, '_rasterizer_environment_lightmap_draw')
    start = draw.index('if (global_window_parameters.rasterizer_target')
    selection = draw[start:draw.index(';', start) + 1]
    code = [
        enum_with(read('source/game/game_globals.h'), '_material_sand'),
        enum_with(read('port/linux/src/xgpu.h'), '_surface_bloom_sand'),
        function(renderer, 'halo_surface_bloom_lightmap'),
        function(renderer, 'halo_surface_bloom_end'),
        'static void draw(struct shader *shader) {', selection, '}',
    ]
    binary = build('surface_bloom', (('under_test.inc', '\n'.join(code)),))
    status, output = run(binary, 'views')
    assert status == 0, output
