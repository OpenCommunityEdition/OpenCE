"""A Custom Edition map's HUD placements as it loads (cache_file_formats.c), by Chimera's flags: an element's high
resolution flag halves it, unless its bitmap has the half or quarter HUD scale flag, which draws it at half or a quarter
instead (both, the halopc-restored HUD's: a quarter) or the disable high resolution scale flag; a crosshair's or overlay's
item takes its bitmap's flags alone, and one drawing an unflagged bitmap is left as it is. The flag is
cleared otherwise, so nothing halves it again."""
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import CHECK_FAILED, build, function, mutated, read, run

CASES = ['stock', 'half', 'quarter', 'both', 'disable', 'items']
DEFINES = ['HUD_PLACEMENT_WIDTH_SCALE_OFFSET', 'HUD_PLACEMENT_HEIGHT_SCALE_OFFSET', 'HUD_PLACEMENT_SCALING_FLAGS_OFFSET',
           'HUD_SCALING_USE_HIGH_RESOLUTION_SCALE_BIT', 'BITMAP_HALF_HUD_SCALE_BIT', 'BITMAP_QUARTER_HUD_SCALE_BIT',
           'BITMAP_DISABLE_HIGH_RESOLUTION_SCALE_BIT']


def generated(fault=None):
    source = read('port/linux/game/cache_file_formats.c')
    lines = [line for line in source.splitlines() if any(line.startswith(f'#define {name} ') for name in DEFINES)]
    assert len(lines) == len(DEFINES), lines
    code = '\n'.join(lines + [function(source, name) for name in (
        'read_u16', 'read_u32', 'read_f32', 'write_u16', 'write_u32', 'write_f32', 'flag_is_set', 'hud_bitmap_flags_scale',
        'hud_placement_convert')])
    if fault:
        code = mutated(code, *fault)
    return (('under_test.inc', code),)


@pytest.mark.parametrize('case', CASES)
def test_case(case):
    status, output = run(build('custom_edition_hud_placement', generated()), case)
    assert status == 0, output


@pytest.mark.parametrize('case, fault', [
    # (the rule before: the quarter flag one more half, and the flags halving once between them)
    ('quarter', ('return 0.25f;', 'return 0.5f;')),
    # (the two flags multiplied: an eighth)
    ('both', ('return 0.25f;', 'return flag_is_set(flags, BITMAP_HALF_HUD_SCALE_BIT) ? 0.125f : 0.25f;')),
    # (the element's flag halving a flagged bitmap again: the halopc-restored ammo icons at half their size)
    ('half', (' && bitmap_scale == 1.0f)', ')')),
    ('both', (' && bitmap_scale == 1.0f)', ')')),
    # (the disable flag not read)
    ('disable', ('if (reads_high_resolution && !bitmap_disables_high_resolution && bitmap_scale == 1.0f)',
        'if (reads_high_resolution && bitmap_scale == 1.0f)')),
    # (an item halved by its placement's flag)
    ('items', (' && (reads_high_resolution || bitmap_scale != 1.0f))\n\t{\n\t\tif (reads_high_resolution && ',
        ')\n\t{\n\t\tif (')),
    # (an item's flag cleared though its bitmap has no flags)
    ('items', (' && (reads_high_resolution || bitmap_scale != 1.0f))', ')')),
])
def test_negative_control(case, fault):
    status, output = run(build('custom_edition_hud_placement', generated(fault)), case)
    assert status == CHECK_FAILED, output
