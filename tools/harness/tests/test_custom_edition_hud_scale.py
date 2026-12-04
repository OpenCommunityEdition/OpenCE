"""Halo PC's high resolution HUD bitmaps on Custom Edition maps where nothing places them
(custom_edition_hud_scale.c): a bitmap with the half HUD scale or force high resolution scale flag is drawn at half its
size (both: half, as the placements are), any other bitmap and any other map's at its own. And the HUD draws the
teammate triangle, its gap to their name, the waypoints' arrows and the digits by it."""
import subprocess
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import CHECK_FAILED, build, enum_with, function, mutated, read, run

CASES = ['no-flags', 'half', 'force', 'both', 'none', 'xbox-map']


def generated(fault=None):
    source = read('port/linux/game/custom_edition_hud_scale.c')
    code = read('port/linux/game/custom_edition_hud_scale.h') + '\n' + \
        function(source, 'custom_edition_hud_bitmap_scale')
    if fault:
        code = mutated(code, *fault)
    return (('under_test.inc', code),)


@pytest.mark.parametrize('case', CASES)
def test_case(case):
    status, output = run(build('custom_edition_hud_scale', generated()), case)
    assert status == 0, output


@pytest.mark.parametrize('map_flags, mod_flags, ce, size, refused', [
    (0x80, 0, 1, 1, 0),  # force-high-res map, unflagged replacement
    (0, 0x80, 1, 1, 0),  # unflagged map, force-high-res replacement
    (0x90, 0, 1, 1, 0),  # both flags halve the map's digits once
    (0, 0, 1, 2, 0),     # twice as many pixels fit at half scale
    (0x80, 0, 1, 2, 1),  # would need quarter scale
    (0x10, 0x80, 0, 1, 0),  # other maps keep the original half-scale rule
])
def test_mod_digit_size(map_flags, mod_flags, ce, size, refused):
    mods = read('port/linux/game/mod_bitmaps.c')
    code = '\n'.join([
        enum_with(mods, '_bitmap_cached_bit'),
        generated()[0][1],
        *(function(mods, name) for name in ('bitmap_plug', 'bitmap_unplug', 'hud_digits_check')),
    ])
    executable = build('mod_hud_digits', (('under_test.inc', code),))
    subprocess.run([executable, *map(str, (map_flags, mod_flags, ce, size, refused))], check=True, timeout=10)


@pytest.mark.parametrize('case, fault', [
    # (any map's bitmaps scaled: an Xbox map's flags read as Halo PC's)
    ('xbox-map', ('!custom_edition_cache_tags_loaded() || ', '')),
    # (one flag or the other not read)
    ('half', ('TEST_FLAG(group->flags, CUSTOM_EDITION_BITMAP_HALF_HUD_SCALE_BIT) ||', '0 ||')),
    ('force', ('||\n\t\tTEST_FLAG(group->flags, CUSTOM_EDITION_BITMAP_FORCE_HUD_HIGH_RESOLUTION_SCALE_BIT)', '')),
])
def test_negative_control(case, fault):
    status, output = run(build('custom_edition_hud_scale', generated(fault)), case)
    assert status == CHECK_FAILED, output


def test_drawn_by_it():
    """the things the HUD draws from a bitmap alone, and the digits, take the scale"""
    hud = read('source/interface/hud.c')
    nav_points = read('source/interface/hud_nav_points.c')
    assert hud.count('custom_edition_hud_bitmap_scale(interface_get_tag_index(_interface_bitmap_multiplayer_hud))') == 2
    assert 'scale *= custom_edition_hud_bitmap_scale(bitmap_index);' in nav_points
    # (and the digits, the waypoints' distances among them, at half size for either flag)
    assert 'scale *= custom_edition_hud_bitmap_scale(definition->indicator_bitmap.index);' in         read('source/interface/hud_unit.c')
    numbers = function(read('source/interface/hud_draw.c'), 'hud_draw_numbers')
    assert 'custom_edition_hud_bitmap_scale(hud_number->number_bitmap.index) < 1.0f ?' in numbers
