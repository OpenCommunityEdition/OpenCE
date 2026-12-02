import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import build, enum_with, function, read, run


def test_joining_controller_can_back_out_of_its_quarter():
    source = read('port/linux/game/menu_functions.c')
    generated = (('states.inc', enum_with(source, '_join4_away')), ('back.inc', function(source, 'join4_back')))
    status, output = run(build('join4_back', generated), 'back')
    assert status == 0, output
