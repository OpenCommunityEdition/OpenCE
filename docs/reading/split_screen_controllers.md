# Split screen: controllers, players and profiles

How a gamepad, a player and a profile are tied together, why they came apart in
split screen, and what keeps them together now.

## What players saw

1. In the middle of a match the controllers changed hands: player A suddenly
   drove player D, and everyone had to pass their gamepads around.
2. At the start of a match a player's name was right but their controls were
   somebody else's: profile *a* on the screen, Bumper Jumper from profile *b* on
   the gamepad.
3. Both at once.

These are two separate faults. The third is the two together.

## How it fits together

    gamepad  ->  controller 1-4  ->  player  ->  profile
             (a)                 (b)         (c)

The game knows a player only by their controller number, as on the Xbox, where
that is the socket the cable is in. Link (b) never changes during a match. The
first fault was in (a), the second in (c).

## Fault 1: a gamepad's number was its place in a list

A PC has no numbered sockets, so the port made up the number: each frame it asked
SDL for the connected gamepads, and the first in the list was controller 1, the
second controller 2. That place is not the gamepad's own:

| What happened | Before |
| --- | --- |
| A's wireless gamepad drops out | B drives A's player, C drives B's, D drives C's |
| It reconnects a second later | It joins the end of the list: A drives D's player, and the others stay one off |
| A gamepad read by one of SDL's own drivers (a DualSense, say) is turned on | SDL lists it first, however late it came: everyone moves, with nobody disconnected |
| Two players, and one gamepad drops out | The other becomes "the only gamepad" and is moved as well |

**Now** each controller number holds on to its gamepad, by the number SDL gives
that gamepad and no other (`gamepad_ports_update` in
[xinput_sdl.c](../../port/linux/src/xinput_sdl.c)). While two or more players share
the machine:

- A player's gamepad that goes leaves its number empty. Its player stands still, and
  nobody else is affected. A spare that nobody plays with leaves its number free.
  Leaving by keyboard or cancelling a profile choice frees the number even if
  the gamepad is still off.
- When it returns it gets its number back. It is recognised by its serial number,
  else by where it is plugged in, else by its model.
- A different gamepad turned on in its stead takes the number over, for a flat
  battery. A spare one that was on all along does not.

- When a player quits during a match, nobody else's number changes, whether or not the
  quitter's gamepad is then turned off.

With one player nothing changes: the gamepads close up, so that the first one left
plays with the keyboard.

## Fault 2: a profile's controls went to the host's controller

The campaign lets player 1 use any controller, so the game keeps a note: "player 1
is on controller 3". The port's Create Game menu uses the campaign's code to find
the host's profile, which writes that note too. The code that applies a profile's
controls then obeyed it in network and split screen games, where player 1 is always
on controller 1:

1. C hosts with controller 3. The note says "player 1 is on controller 3".
2. A joins on controller 1 and chooses profile *a*.
3. The name and colour go to A, but the buttons, sensitivity and inversion of
   profile *a* go to controller 3.
4. C plays with A's controls, and A with whatever controller 1 had before.

It never happened when the host used controller 1, which made it look random.
Player 1's vibration setting went to the host's gamepad in the same way.

**Now** the note is ignored in network and split screen games
([player_ui.c](../../source/interface/player_ui.c),
[player_rumble.c](../../source/game/player_rumble.c)), as
`player_ui_autolevel_enabled` already did. It is not erased: network co-op needs it
to give the host their player back when a checkpoint loads. That is why the change is
in the game's sources and not in the menu that writes the note.

## Reproducing it

[split_screen_controllers.c](../../tools/harness/tests/split_screen_controllers.c) is
a small model of a computer with four people, four gamepads and four profiles, each
with a button layout of its own. It turns gamepads on and off, lists them in SDL's
order, hosts from each controller, and checks that every gamepad drives its own
player with its own profile's buttons. The gamepads are simulated. The code that
gives them out and applies the profiles is the game's own.

    python -m pytest -q tools/harness/tests/test_split_screen_controllers.py

The tests include cancelling ADD PLAYER and leaving by keyboard while a
gamepad is disconnected.

## Limits

- The numbers are held only while two or more players share the machine. In the lobby, if
  all but one have left and a lower-numbered gamepad is turned off, the last player's
  gamepad moves down as it does with one player.
- Gamepads of one model that report no serial number, and come back at a different
  address, cannot be told apart. If two of them are off at once, they get the empty
  numbers in the order they return, those of the players first. On Android the game cannot ask for serial
  numbers, so this holds for all gamepads there.
- Controller 1 is always connected, because the keyboard shares it. If its gamepad
  goes, its player stands still but the game shows no "controller unplugged" message.
- [Button Remapping](controller_remapping.md) belongs to a controller number, not to a
  profile, by design. A layout saved for P2 overrides the profile of whoever plays on
  controller 2, which can look like the second fault. **Defaults** clears it.
