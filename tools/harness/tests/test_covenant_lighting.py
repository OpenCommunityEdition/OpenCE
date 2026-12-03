"""Flight-light ownership uses the real feature module with fake engine services."""
import re
import sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import CHECK_FAILED, build, read, run


def test_owned_lights():
    code = re.sub(r'^#include.*$', '', read('port/linux/game/projectile_lighting.c'), flags=re.M)
    status, output = run(build('covenant_lighting', (('under_test.inc', code),)), 'ownership')
    assert status == 0, output


def test_independent_rocket_and_covenant_slots():
    code = re.sub(r'^#include.*$', '', read('port/linux/game/projectile_lighting.c'), flags=re.M)
    status, output = run(build('covenant_lighting', (('under_test.inc', code),)), 'mixed')
    assert status == 0, output


def test_render_color_and_map_lifecycle():
    code = re.sub(r'^#include.*$', '', read('port/linux/game/projectile_lighting.c'), flags=re.M)
    status, output = run(build('covenant_lighting', (('under_test.inc', code),)), 'color')
    assert status == 0, output


def test_missing_reconnection_is_detected():
    code = re.sub(r'^#include.*$', '', read('port/linux/game/projectile_lighting.c'), flags=re.M)
    assert code.count('light_reconnect_to_map(light->light_index);') == 1
    code = code.replace('light_reconnect_to_map(light->light_index);', '(void)0;')
    status, output = run(build('covenant_lighting', (('under_test.inc', code),)), 'ownership')
    assert status == CHECK_FAILED, output


def test_particle_only_rejection_is_detected():
    code = re.sub(r'^#include.*$', '', read('port/linux/game/projectile_lighting.c'), flags=re.M)
    guard = ' && definition->object.model.index != NONE'
    assert code.count(guard) == 1
    code = code.replace(guard, '')
    status, output = run(build('covenant_lighting', (('under_test.inc', code),)), 'ownership')
    assert status == CHECK_FAILED, output

# GulchCE graphics contributions by chestahh: AGPL-3.0-or-later OR GPL-3.0-or-later.
# This grant covers chestahh's lighting, shadow and renderer changes in this file.
# Retain this credit and provenance when redistributing copies or modifications.
# Original OpenCE port: https://github.com/chestahh/GulchCE/tree/035f47bb8fc682675456323dbb3095b506502ec6
