"""A dead network co-op player watches their body for a few seconds, then a teammate: the director's real choice of
camera, the real dead camera's start and coop_spectate.c's real functions."""
import re
import sys
from pathlib import Path
import pytest
sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import build, read, run, function, structure, constant, mutated, CHECK_FAILED

SPECTATE = 'port/linux/game/coop_spectate.c'


def define(source, name):
    """A #define's whole text, an expression or not."""
    match = re.search(r'^#define\s+' + re.escape(name) + r'\s+(.+)$', source, re.M)
    if not match:
        raise LookupError(f'define not found in the sources: {name}')
    return match.group(1).strip()


def generated(fault=None):
    spectate = read(SPECTATE)
    camera_header = read('source/camera/dead_camera.h')
    camera_source = read('source/camera/dead_camera.c')
    main = read('source/main/main.c')
    players = read('source/game/players.c')
    respawn_wait = re.search(r'return \*timer >= (\d+);', function(main, 'main_death_timer_expired')).group(1)
    constants = '\n'.join([
        f"#define TICKS_PER_SECOND {constant(read('source/cseries/cseries.h'), 'TICKS_PER_SECOND')}",
        f"#define SPECTATE_BODY_TICKS {define(spectate, 'SPECTATE_BODY_TICKS')}",
        f'#define RESPAWN_WAIT_TICKS {respawn_wait}',
        f"#define RESPAWN_CHECK_TICKS {define(players, 'COOP_RESPAWN_CHECK_TICKS')}"])
    camera = '\n'.join([
        structure(camera_header, 'dead_camera'),
        structure(camera_source, 'dead_camera_constants'),
        re.search(r'static struct dead_camera_constants const dead_camera_constants =\s*\{[^}]*\};',
                  camera_source).group(0)])
    globals_ = '\n'.join([
        re.search(r'static long coop_spectate_watched\[[^;]*;', spectate).group(0),
        re.search(r'static struct\s*\{[^}]*\}\s*coop_spectate_bodies\[[^;]*;', spectate).group(0)])
    code = '\n'.join(function(spectate, name) for name in (
        'coop_spectate_reset', 'next_living_player', 'next_pressed', 'watching_body', 'coop_spectate_unit',
        'coop_spectate_nothing_to_watch', 'coop_spectate_draw'))
    director = function(read('source/camera/director.c'), 'director_choose_camera_game')
    if fault == 'no-body-first':
        code = mutated(code, 'if (player->unit_index != NONE || watching_body(local_player_index))',
                       'if (player->unit_index != NONE)')
    if fault == 'same-body':
        code = mutated(code, 'if (coop_spectate_bodies[local_player_index].unit_index != player->dead_unit_index ||',
                       'if (coop_spectate_bodies[local_player_index].unit_index == NONE ||')
    if fault == 'stale-body':
        code = mutated(code, 'coop_spectate_bodies[index].unit_index = NONE;', '')
    if fault == 'no-revert':
        code = mutated(code, 'now < coop_spectate_bodies[local_player_index].time)', 'FALSE)')
    if fault == 'host-view':
        code = mutated(code, '&&\n\t\t!watching_body(local_player_index);', ';')
    if fault == 'line-over-body':
        code = mutated(code, '\tif (watching_body(local_player_index))\n\t\treturn;\n', '')
    if fault == 'old-target':
        director = mutated(director, '(coop && ((struct dead_camera *)',
                           '(watched_unit_index != NONE && ((struct dead_camera *)')
    if fault == 'camera-goes-round':
        director = mutated(director, 'if (coop)\n', 'if (FALSE)\n')
    if fault == 'campaign-held':
        director = mutated(director, 'if (coop)\n', 'if (TRUE)\n')
    return (('constants.inc', constants), ('dead_camera.inc', camera),
            ('dead_camera_new.inc', function(camera_source, 'dead_camera_new')),
            ('coop_spectate.inc', globals_ + '\n' + code), ('director.inc', director))


@pytest.mark.parametrize('case', ['timing', 'body', 'next-death', 'no-body', 'alone', 'checkpoint', 'between-frames', 'revert', 'campaign'])
def test_death_camera(case):
    status, output = run(build('coop_death_camera', generated()), case)
    assert status == 0, output


@pytest.mark.parametrize('fault,case', [
    ('stale-body', 'checkpoint'), ('old-target', 'between-frames'),
    ('no-body-first', 'body'), ('same-body', 'next-death'), ('no-revert', 'revert'), ('host-view', 'alone'),
    ('line-over-body', 'next-death'), ('camera-goes-round', 'body'), ('campaign-held', 'campaign')])
def test_negative(fault, case):
    status, output = run(build('coop_death_camera', generated(fault)), case)
    assert status == CHECK_FAILED, output
