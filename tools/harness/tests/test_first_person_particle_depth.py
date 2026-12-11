"""The casing uses its weapon lens with the scene depth range for just its draw."""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import build, enum_with, function, read, run


def test_first_person_particle_depth():
    particles = read("source/render/render_particles.c")
    sprites = read("source/render/render_sprite.c")
    queue = read("source/rasterizer/rasterizer_transparent_geometry.c")
    flags = "\n".join((enum_with(read("source/render/render_sprite.h"), "_build_sprites_screen_space_bit"),
                       enum_with(sprites, "_rasterizer_geometry_viewspace_bit"),
                       enum_with(read("source/rasterizer/rasterizer.h"), "_rasterizer_geometry_weapon_projection_bit")))
    models = read("source/rasterizer/xbox/rasterizer_xbox_models.c")
    code = "\n".join((function(models, "rasterizer_model_record_leg_depth"),
                      function(particles, "render_particle_sprite_flags"),
                      function(sprites, "sprite_geometry_flags"),
                      function(queue, "rasterizer_transparent_geometry_draw")))
    status, output = run(build("first_person_particle_depth", (("flags.inc", flags), ("under_test.inc", code))), "")
    assert status == 0, output
