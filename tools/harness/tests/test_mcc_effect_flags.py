"""An MCC map's effects as it loads (mcc_tags.c): MCC's must be deterministic is its third flag, as Halo PC's is,
where this build's is the second, and MCC's second is required for gameplay; either becomes this build's must be
deterministic, so that a dedicated server (no players of its own to see an effect) still makes what such an effect
makes, Aerowalk's bounce pads' push for one. Deleted when inactive, the first flag of both, is kept."""
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import CHECK_FAILED, build, function, mutated, read, run

CASES = ['deterministic', 'required', 'inactive', 'unknown']
DEFINES = ['MCC_EFFECT_DELETED_WHEN_INACTIVE_FLAG', 'MCC_EFFECT_REQUIRED_FOR_GAMEPLAY_FLAG',
           'MCC_EFFECT_MUST_BE_DETERMINISTIC_FLAG', 'EFFECT_MUST_BE_DETERMINISTIC_FLAG']


def generated(fault=None):
    source = read('port/linux/game/mcc_tags.c')
    lines = [line for line in source.splitlines() if any(line.startswith(f'#define {name} ') for name in DEFINES)]
    assert len(lines) == len(DEFINES), lines
    code = '\n'.join(lines + [function(source, name) for name in ('mcc_word', 'mcc_effect_flags')])
    if fault:
        code = mutated(code, *fault)
    return (('under_test.inc', code),)


@pytest.mark.parametrize('case', CASES)
def test_case(case):
    status, output = run(build('mcc_effect_flags', generated()), case)
    assert status == 0, output


@pytest.mark.parametrize('case, fault', [
    # (the flags left as MCC has them: the bounce pad's effect not deterministic)
    ('deterministic', ('memcpy(effect, &converted, 4);', ';')),
    # (MCC's third flag not read)
    ('deterministic', ('(MCC_EFFECT_REQUIRED_FOR_GAMEPLAY_FLAG | MCC_EFFECT_MUST_BE_DETERMINISTIC_FLAG)',
                       '(MCC_EFFECT_REQUIRED_FOR_GAMEPLAY_FLAG)')),
    # (required for gameplay dropped)
    ('required', ('(MCC_EFFECT_REQUIRED_FOR_GAMEPLAY_FLAG | MCC_EFFECT_MUST_BE_DETERMINISTIC_FLAG)',
                  '(MCC_EFFECT_MUST_BE_DETERMINISTIC_FLAG)')),
    # (an effect already deterministic answered as made so)
    ('required', (' && !(flags & EFFECT_MUST_BE_DETERMINISTIC_FLAG)', '')),
    # (deleted when inactive lost)
    ('inactive', ('uint32_t converted = flags & MCC_EFFECT_DELETED_WHEN_INACTIVE_FLAG;', 'uint32_t converted = 0;')),
    # (the other flags kept)
    ('unknown', ('uint32_t converted = flags & MCC_EFFECT_DELETED_WHEN_INACTIVE_FLAG;',
                 'uint32_t converted = flags & ~MCC_EFFECT_MUST_BE_DETERMINISTIC_FLAG;')),
])
def test_negative_control(case, fault):
    status, output = run(build('mcc_effect_flags', generated(fault)), case)
    assert status == CHECK_FAILED, output
