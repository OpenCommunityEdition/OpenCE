"""Exercise the real emitter policy, render-time easing and light ownership."""
import re
import sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import CHECK_FAILED, build, function, mutated, read, run, structure


def source():
    emitters = read('port/linux/game/object_emitter_lighting.c')
    sample_types = emitters[emitters.index('struct emitter_sample\n'):emitters.index('static const struct ambient_profile')]
    pool = emitters[emitters.index('enum { EMITTER_LIGHTS'):]
    pool = pool.replace('#include "model_emission.inl"', read('port/linux/game/model_emission.inl'))
    pool = function(read('port/linux/game/shader_emission.h'), 'shader_emission') + pool
    poses = function(read('source/interface/first_person_weapons.c'), 'first_person_weapon_adjust_light')
    weapons = re.sub(r'^#include.*$', '', read('port/linux/game/held_weapon_lighting.c'), flags=re.M)
    return '\n'.join((structure(read('port/linux/game/plasma_lighting.h'), 'plasma_shadow_source'), poses, weapons, sample_types, pool))


def test_emitters():
    status, output = run(build('object_emitter_lighting', (('under_test.inc', source()),)), 'emitters')
    assert status == 0, output


def test_ambient_saturation_preserves_existing_emitters():
    code = source().replace('sample.kind < EMITTER_VEHICLE && sample.strength > 0.0f', 'FALSE')
    status, output = run(build('object_emitter_lighting', (('under_test.inc', code),)), 'emitters')
    assert status == CHECK_FAILED, output


def test_shield_permutation_guard_is_required():
    code = source().replace('object->object.region_permutations[i] == 0', 'TRUE')
    status, output = run(build('object_emitter_lighting', (('under_test.inc', code),)), 'emitters')
    assert status == CHECK_FAILED, output


def test_tick_only_fade_is_detected():
    code = source().replace('render_interpolation_game_time_sec(game_time_get())', '(real)game_time_get() / 30.0f')
    status, output = run(build('object_emitter_lighting', (('under_test.inc', code),)), 'emitters')
    assert status == CHECK_FAILED, output


def test_first_person_counter_pose_is_required():
    call = 'first_person_weapon_adjust_light(index, marker_name, position, forward, up)'
    code = mutated(source(), call, 'strcmp(marker_name, "primary trigger") && ' + call)
    status, output = run(build('object_emitter_lighting', (('under_test.inc', code),)), 'emitters')
    assert status == CHECK_FAILED, output


def test_shield_damage_colour_is_required():
    code = source().replace('PIN(object->object.outgoing_function_values[0], 0.0f, 1.0f)', '0.0f')
    status, output = run(build('object_emitter_lighting', (('under_test.inc', code),)), 'emitters')
    assert status == CHECK_FAILED, output


def test_needle_crystal_glow_is_required():
    code = source().replace('*output |= 0x10000UL;', '*output |= 0;')
    status, output = run(build('object_emitter_lighting', (('under_test.inc', code),)), 'emitters')
    assert status == CHECK_FAILED, output


def test_first_person_counter_strength_is_required():
    code = source().replace('counter_pose == 2 ? 1.35f / 0.65f : 1.0f', '1.0f')
    status, output = run(build('object_emitter_lighting', (('under_test.inc', code),)), 'emitters')
    assert status == CHECK_FAILED, output


def test_camera_source_ownership():
    status, output = run(build("object_emitter_lighting", (("under_test.inc", source()),)), "camera")
    assert status == 0, output


def check_shoulder_guard(marker, diagnostic):
    # Bypass the camera guard for only this marker, leaving the other weapon intact.
    guard = 'director_get_perspective(render.local_player_index) != _director_perspective_third_person'
    code = mutated(source(), guard, f'({guard} || !strcmp(marker_name, "{marker}"))')
    status, output = run(build('object_emitter_lighting', (('under_test.inc', code),)), 'camera')
    assert status == CHECK_FAILED and diagnostic in output, output


def test_counter_shoulder_guard_is_required():
    check_shoulder_guard('primary trigger', 'shoulder AR uses world display and world gain')


def test_needler_shoulder_guard_is_required():
    check_shoulder_guard('smoke', 'shoulder Needler uses world needles')


def test_model_radiosity():
    status, output = run(build('object_emitter_lighting', (('under_test.inc', source()),)), 'radiosity')
    assert status == 0, output
