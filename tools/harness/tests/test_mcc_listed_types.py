"""The MCC catalog's campaign and multiplayer maps follow their package's lists, not the cache header (mcc_maps.c)."""
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import CHECK_FAILED, build, function, mutated, read, run

# a fault in mcc_maps.c or mcc_menu_metadata.c that the test must catch
NEGATIVE_CONTROLS = {
    'header-decides': ('map->campaign = campaign;\n', ';\n'),
    'multiplayer-first': ('    if (mcc_menu_metadata_find(&listing[1],name)) return 0;\n    if (mcc_menu_metadata_find(&listing[0],name)) return 1;',
                          '    if (mcc_menu_metadata_find(&listing[0],name)) return 1;\n    if (mcc_menu_metadata_find(&listing[1],name)) return 0;'),
    'description-kept': ('\t\tmcc_map_description_read(map);\n', ''),
    'read-per-level': ('if (csstrcasecmp(previous, package))', 'if (1)'),
}


def generated(fault=None):
    metadata = read('port/linux/src/mcc_menu_metadata.c')
    code = ''.join(function(metadata, name) + '\n' for name in
                   ('same', 'mcc_menu_metadata_find', 'mcc_menu_metadata_listed_type'))
    code += function(read('port/linux/game/mcc_maps.c'), 'mcc_maps_listed_types') + '\n'
    if fault:
        code = mutated(code, *fault)
    return (('under_test.inc', code),)


def test_mcc_listed_types():
    status, output = run(build('mcc_listed_types', generated()), 'lists')
    assert status == 0, output


@pytest.mark.parametrize('control', NEGATIVE_CONTROLS)
def test_negative_control(control):
    status, output = run(build('mcc_listed_types', generated(NEGATIVE_CONTROLS[control])), 'lists')
    assert status == CHECK_FAILED, f'a fault ({control}) passed: the test cannot see it'
