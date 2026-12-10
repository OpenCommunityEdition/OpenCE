"""Halo PC's countdown of a time limit's end (display.time_remaining, each player's own; on by default by the
project's choice, though the Xbox game had no time limit): each local player's HUD messages get "20:00 Remaining",
"15:00 Remaining", "10:00 Remaining", each minute from "5:00 Remaining" to "1:00 Remaining" and " :30 Remaining", then " :05 Remaining" to " :01 Remaining", each when that much time is left to
the tick, from the game time the machine has, so a client counts as the host does, also stepping several ticks at
once, joining during the countdown or playing Infection's round. A line whose time had passed when the game was first
seen is not shown. Nothing with the setting off, without a time limit, or once the game is over."""
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import CHECK_FAILED, build, enum_with, function, mutated, read, run

CASES = ['counts-down', 'setting-off', 'no-time-limit', 'longer-game', 'long-game', 'client-steps', 'joined-late',
         'game-over-early', 'next-game', 'infection', 'no-strings']


def generated(fault=None):
    engine = read('source/game/game_engine.c')
    second = engine.index('static long game_engine_time_remaining_second')
    code = '\n'.join([
        enum_with(engine, 'game_engine_mode_active = 0,'),
        enum_with(engine, 'GAME_ENGINE_TIME_REMAINING_SECONDS = '),
        engine[second:engine.index(';', second) + 1],
        function(engine, 'ticks_to_unicode_time_string'),
        function(engine, 'game_engine_time_limit_ticks_left'),
        function(engine, 'game_engine_time_remaining_shown_at'),
        function(engine, 'game_engine_update_time_remaining')])
    if fault:
        code = mutated(code, *fault)
    return (('under_test.inc', code),)


@pytest.mark.parametrize('case', CASES)
def test_case(case):
    status, output = run(build('time_remaining_countdown', generated()), case)
    assert status == 0, output


@pytest.mark.parametrize('case, fault', [
    # (the setting not read: always on)
    ('setting-off', ('config_boolean("display.time_remaining")', '1')),
    # (the seconds rounded down: each line a tick after the second before it)
    ('counts-down', ('(left + TICKS_PER_SECOND - 1) / TICKS_PER_SECOND', 'left / TICKS_PER_SECOND')),
    # (no limit to the last five seconds: a line every second of the game)
    ('counts-down', ('(second >= 1 && second <= GAME_ENGINE_TIME_REMAINING_SECONDS) ||', 'second >= 1 ||')),
    # (the minutes' lines only to 2:00: no 5:00, 4:00 or 3:00)
    ('longer-game', ('second <= 5 * 60', 'second <= 2 * 60')),
    # (every other minute: no 5:00, 3:00 or 1:00)
    ('longer-game', ('second % 60 == 0', 'second % 120 == 0')),
    # (a line at no time left)
    ('counts-down', ('second >= 60 && ', '')),
    # (no ten, fifteen or twenty minutes' line)
    ('long-game', ('second == 10 * 60 || ', '')),
    ('long-game', (' || second == 15 * 60', '')),
    ('long-game', (' || second == 20 * 60', '')),
    # (no thirty seconds' line)
    ('counts-down', ('second == 30 || ', '')),
    # (the first second seen printed: a late joiner's line out of step)
    ('joined-late', ('static long game_engine_time_remaining_second = NONE;',
                     'static long game_engine_time_remaining_second = 0x7FFFFFFF;')),
    # (another machine's players given lines)
    ('counts-down', ('if (player->local_player_index != NONE)', 'if (1)')),
    # (lines after the game is over)
    ('game-over-early', (' || game_engine_globals.postgame_state != game_engine_mode_active', '')),
    # (Infection's round counted by the game's time)
    ('infection', ('infection_enabled() ? infection_remaining_ticks() :', '0 ? infection_remaining_ticks() :')),
    # (a line again for the same second, as a client stepping ticks would)
    ('client-steps', ('second < game_engine_time_remaining_second', 'second <= game_engine_time_remaining_second')),
])
def test_negative_control(case, fault):
    status, output = run(build('time_remaining_countdown', generated(fault)), case)
    assert status == CHECK_FAILED, output
