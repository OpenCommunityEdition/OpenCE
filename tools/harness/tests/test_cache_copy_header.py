"""A map copied to a cache file: the file's header is blanked on the disc before the copy starts
(source/cache/cache_files_windows.c's cache_files_precache_map_begin, cached_map_file_write_blank_header). The copy
writes the map's header last, so a copy stopped before that left the header of the map the file held before over data
it had overwritten in part, and the file was taken for that map again: its tags read as damaged ("the cache file is
damaged: its tag header's signature is wrong") and the game was left."""
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import CHECK_FAILED, build, function, mutated, read, run  # noqa: E402

CASES = ['blank_before_copy', 'write_fails', 'short_write', 'already_there']


def generated(fault=None):
    source = read('source/cache/cache_files_windows.c')
    code = '\n'.join([function(source, 'cached_map_files_find_free_map'),
                      function(source, 'cached_map_file_write_blank_header'),
                      function(source, 'cache_files_precache_map_begin')]) + '\n'
    if fault:
        code = mutated(code, *fault)
    return (('under_test.inc', code),)


@pytest.mark.parametrize('case', CASES)
def test_case(case):
    status, output = run(build('cache_copy_header', generated()), case)
    assert status == 0, output


@pytest.mark.parametrize('fault,case', [
    (('\t\t\tif (!cached_map_file_write_blank_header(map_file_index))\n', '\t\t\tif (FALSE)\n'), 'blank_before_copy'),
    (('if (!WriteFile(', 'if (WriteFile('), 'blank_before_copy'),
    (('\t\tcached_map_file_invalidate(map_file_index);\n\t\treturn FALSE;', '\t\treturn FALSE;'), 'write_fails'),
    (('map_file->file != INVALID_HANDLE_VALUE &&', 'TRUE &&'), 'write_fails'),
    (('written != sizeof(map_file->header)', 'FALSE'), 'short_write'),
])
def test_negative_control(fault, case):
    status, output = run(build('cache_copy_header', generated(fault)), case)
    assert status == CHECK_FAILED, output
