/*
SPLIT_SCREEN_CONTROLLERS.C (test)

Four people (A to D) on one machine, each holding a gamepad and playing on a
profile (a to d) with a button layout of its own. The gamepads, and the order
SDL lists them in, are a small model; the ports they get (xinput_sdl.c), the
way a profile's controls reach a controller (menu_functions.c's
multiplayer_player, player_ui.c) and whose vibration setting counts
(player_rumble.c) are the game's own code. Whatever connects or goes, a person's gamepad must drive
their own player, on their own profile's buttons.
test_split_screen_controllers.py takes the code.
*/

#include "harness.h"

typedef unsigned short word;
typedef int BOOL;
typedef unsigned long DWORD;

/* ---------- SDL's gamepads */

typedef unsigned int SDL_JoystickID;
typedef struct { unsigned char data[16]; } SDL_GUID;
typedef int SDL_GamepadButton, SDL_GamepadAxis, SDL_GamepadType;
enum { SDL_GAMEPAD_BUTTON_COUNT = 4, SDL_GAMEPAD_AXIS_COUNT = 6 };
enum { SDL_GAMEPAD_TYPE_UNKNOWN, SDL_GAMEPAD_TYPE_STANDARD, SDL_GAMEPAD_TYPE_XBOX360 };

/* SDL lists its drivers' gamepads one driver after another */
enum { DRIVER_HIDAPI, DRIVER_SYSTEM, NUMBER_OF_DRIVERS };

typedef struct
{
	SDL_JoystickID id; /* 0 while it is off */
	int driver, model;
	const char *serial, *path;
	int button, stick;
	SDL_GamepadType type;
} SDL_Gamepad;

enum { A, B, C, D, SPARE, OTHER, PADS };
static SDL_Gamepad pads[PADS];
static SDL_JoystickID last_id;

static SDL_Gamepad *SDL_GetGamepadFromID(SDL_JoystickID id)
{
	int index;

	for (index = 0; index < PADS; index++)
	{
		if (id && pads[index].id == id)
			return &pads[index];
	}
	return NULL;
}

static SDL_JoystickID *SDL_GetGamepads(int *count)
{
	SDL_JoystickID *ids = calloc(PADS + 1, sizeof(*ids)), id;
	int driver;

	*count = 0;
	for (driver = 0; driver < NUMBER_OF_DRIVERS; driver++)
	{
		for (id = 1; id <= last_id; id++)
		{
			SDL_Gamepad *pad = SDL_GetGamepadFromID(id);

			if (pad && pad->driver == driver)
				ids[(*count)++] = id;
		}
	}
	return ids;
}

static SDL_GUID SDL_GetGamepadGUIDForID(SDL_JoystickID id)
{
	SDL_GUID guid = { { 0 } };

	guid.data[0] = (unsigned char)(SDL_GetGamepadFromID(id)->model + 1);
	return guid;
}

static const char *SDL_GetGamepadSerial(SDL_Gamepad *pad) { return pad->serial; }
static const char *SDL_GetGamepadPath(SDL_Gamepad *pad) { return pad->path; }
static SDL_GamepadType SDL_GetGamepadType(SDL_Gamepad *pad) { return pad->type; }
static int SDL_GetGamepadButton(SDL_Gamepad *pad, int button) { return button == 0 && pad->button; }
static int SDL_GetGamepadAxis(SDL_Gamepad *pad, int axis) { return axis == 0 ? pad->stick : 0; }
static void SDL_free(void *memory) { free(memory); }

/* ---------- the machine */

#define PORT_COUNT 4
#define MAXIMUM_LOCAL_PLAYERS 4
#define MAXIMUM_NUMBER_OF_LOCAL_PLAYERS 4
#define MAXIMUM_GAMEPADS 4
#define XDEVICE_PORT0_MASK 1
#define controller_device_update(port, gamepad) ((void)0)
#define keyboard_prompt_pad(port, buttons, connected) ((void)0)

static BOOL keyboard_alone_wanted, keyboard_join_down, virtual_keyboard_join;
/* the controllers with a player of the machine */
static boolean playing[MAXIMUM_LOCAL_PLAYERS];
/* the match's parts of the screen: one who quits keeps theirs until it ends */
static short screens;
static boolean network_game;
static struct { boolean adding; short controller; } lobby_join;
static struct { unsigned char state[MAXIMUM_LOCAL_PLAYERS]; } join4;

static short player_ui_get_single_player_local_player_from_controller(short controller);
static boolean lobby_controller_playing(short controller) { return playing[controller]; }
#define global_network_game_client_get() (network_game ? &network_game : NULL)
#define halo_virtual_gamepads_start() ((void)0)

#include "ports.inc"

/* ---------- the profiles */

#include "config.inc"

#define MAXIMUM_PROFILES 4
struct player_profile
{
	int number;
	struct player_profile_controller_settings controller_settings;
};

static struct
{
	struct
	{
		struct player_profile profile;
		long active_profile_index;
	} local_players[MAXIMUM_LOCAL_PLAYERS];
	short single_player_controller[MAXIMUM_LOCAL_PLAYERS];
} player_ui_globals;
static struct game_input_preferences controls[MAXIMUM_GAMEPADS];
static short player_spawn_count = 1;
/* the profile the machine's player 1 last used */
static long last_used_profile;

static boolean network_game_is_active(void) { return network_game; }

static void input_abstraction_update_local_player_preferences(
	short controller_index,
	struct game_input_preferences const *preferences)
{
	controls[controller_index] = *preferences;
}

/* a: Bumper Jumper, b: standard, c: Recon, d: Fishsticks; a and c without
vibration */
static const byte presets[MAXIMUM_PROFILES] =
{
	_button_preset_bumper_jumper, _button_preset_standard, _button_preset_recon, _button_preset_fishsticks
};

static boolean player_profile_get(long index, struct player_profile *profile)
{
	memset(profile, 0, sizeof(*profile));
	profile->number = index;
	profile->controller_settings.button_preset = presets[index];
	profile->controller_settings.look_sensitivity = (byte)(index * 2 + 1);
	profile->controller_settings.vibration_disabled = index == A || index == C;
	return TRUE;
}

static void set_local_player_controls_from_player_profile(short local_player_index);
#define match_vassert(file, line, condition, message) ((void)0)
#define csmemcpy memcpy

#define player_ui_get_player1_last_used_profile_index() last_used_profile
#define player_profiles_enumerate_available_to_local_player_index(player, count, indices, flag) (*(indices) = 0)
#define player_name_valid(name, size) TRUE
#define campaign_fail() FALSE
#define player_ui_local_player_joined_multiplayer_game(controller) (playing[controller] = TRUE)

#include "profiles.inc"

/* ---------- vibration */

#define MAXIMUM_RUMBLE_IMPULSES 1
struct rumble_motor_values { word left, right; };
struct rumble_player { real impulse_time[MAXIMUM_RUMBLE_IMPULSES]; };
struct player_datum { short local_player_index; };
static struct { struct rumble_player players[MAXIMUM_LOCAL_PLAYERS]; } rumble, *rumble_globals = &rumble;
static struct player_datum players[MAXIMUM_LOCAL_PLAYERS] = { { 0 }, { 1 }, { 2 }, { 3 } };
static word motors_run[MAXIMUM_GAMEPADS];

static struct rumble_motor_values rumble_calculate(struct rumble_player *player)
{
	struct rumble_motor_values motors = { 100, 100 };

	return motors;
}

static long local_player_get_player_index(short local_player_index) { return playing[local_player_index] ? local_player_index : NONE; }
#define player_get(index) (&players[index])

/* (input_xbox.c's asks the controller's own player as well) */
static void input_set_gamepad_rumbler_state(short controller, word left, word right)
{
	if (!player_ui_rumble_disabled(controller))
		motors_run[controller] = left;
}

#include "rumble.inc"

/* ---------- the evening */

static void frame(void)
{
	split_players = playing[0] + playing[1] + playing[2] + playing[3] >= 2 || screens >= 2;
	connected_gamepads();
}

static void on(int pad)
{
	pads[pad].id = ++last_id;
	frame();
}

static void off(int pad)
{
	pads[pad].id = 0;
	pads[pad].button = pads[pad].stick = 0;
	frame();
}

/* the main menu (main_menu_initialize) */
static void main_menu(void)
{
	int index;

	network_game = FALSE;
	memset(playing, 0, sizeof(playing));
	for (index = 0; index < MAXIMUM_LOCAL_PLAYERS; index++)
	{
		player_ui_globals.local_players[index].active_profile_index = NONE;
		player_ui_globals.single_player_controller[index] = NONE;
	}
}

static void setup(void)
{
	int index;

	for (index = 0; index < PADS; index++)
	{
		pads[index].driver = DRIVER_SYSTEM;
		pads[index].type = SDL_GAMEPAD_TYPE_XBOX360;
		pads[index].serial = pads[index].path = "";
	}
	pads[OTHER].model = 1;
	main_menu();
}

/* A to D's gamepads turned on in turn, and four players in the game */
static void four_players(void)
{
	int index;

	for (index = A; index <= D; index++)
		on(index);
	for (index = A; index <= D; index++)
		playing[index] = TRUE;
	frame();
}

/* the port of each person's gamepad is their player's; none (NONE) while
their gamepad is off */
static void drives(int port, int person)
{
	SDL_Gamepad *pad = pad_on(port);

	if (person == NONE)
		CHECK(!pad, "controller %d has gamepad %c, whose person is not its player", port + 1, 'A' + (int)(pad - pads));
	else
		CHECK(pad == &pads[person], "controller %d has gamepad %c, not %c", port + 1,
			pad ? 'A' + (int)(pad - pads) : '-', 'A' + person);
}

static void everyone(int port0, int port1, int port2, int port3)
{
	drives(0, port0);
	drives(1, port1);
	drives(2, port2);
	drives(3, port3);
}

/* the network game's host at the menus with the controller (Create Game),
then the others on the ADD PLAYER screen in their turn, each on their own
profile */
static void host(short controller)
{
	last_used_profile = controller;
	CHECK(multiplayer_player(controller), "could not host");
	network_game = TRUE;
}

static void join(short controller)
{
	CHECK(ui_widget_port_multiplayer_player(controller, controller), "could not join");
	frame();
}

/* each controller has the layout, sensitivity and vibration of the profile
shown for it */
static void own_profiles(void)
{
	short controller;

	memset(motors_run, 0, sizeof(motors_run));
	rumble_update();
	for (controller = 0; controller < MAXIMUM_GAMEPADS; controller++)
	{
		struct game_input_preferences own;
		struct game_input_preferences given = controls[controller];

		if (!playing[controller])
			continue;
		CHECK(player_ui_globals.local_players[controller].profile.number == controller,
			"player %c is not on profile %c", 'A' + controller, 'a' + controller);
		memset(player_ui_globals.single_player_controller, NONE, sizeof(player_ui_globals.single_player_controller));
		set_local_player_controls_from_player_profile(controller);
		own = controls[controller];
		CHECK(!memcmp(&own, &given, sizeof(own)),
			"player %c is shown on profile %c, but jump is on button %d, not %d", 'A' + controller, 'a' + controller,
			given.game_control_to_xbox_buttons[0], own.game_control_to_xbox_buttons[0]);
		CHECK((motors_run[controller] != 0) == (controller == B || controller == D),
			"player %c's gamepad does not vibrate as profile %c says", 'A' + controller, 'a' + controller);
	}
}

int main(int argc, char **argv)
{
	const char *case_name = argc > 1 ? argv[1] : "";
	int person;

	setup();
	/* a flat battery, or a wireless dropout, in the middle of a match */
	CASE("dropout")
	{
		four_players();
		everyone(A, B, C, D);
		for (person = A; person <= D; person++)
		{
			off(person);
			everyone(person == A ? NONE : A, person == B ? NONE : B, person == C ? NONE : C, person == D ? NONE : D);
			on(person);
			everyone(A, B, C, D);
		}
		return 0;
	}
	/* the others hold their sticks and buttons as they play */
	CASE("dropout-of-two")
	{
		on(A);
		on(B);
		playing[A] = playing[B] = TRUE;
		frame();
		pads[B].stick = 30000;
		off(A);
		everyone(NONE, B, NONE, NONE);
		pads[B].stick = 0;
		frame();
		everyone(NONE, B, NONE, NONE);
		on(A);
		everyone(A, B, NONE, NONE);
		off(B);
		frame();
		everyone(A, NONE, NONE, NONE);
		on(B);
		everyone(A, B, NONE, NONE);
		return 0;
	}
	/* a wireless receiver or a USB hub going takes them all, and they are back at once in another order: told apart
	by serial number, or by where they are plugged in */
	CASE("receiver")
	{
		static const char *const names[4] = { "one", "two", "three", "four" };
		int paths;

		for (paths = 0; paths < 2; paths++)
		{
			memset(playing, 0, sizeof(playing));
			for (person = A; person <= D; person++)
			{
				pads[person].id = 0;
				pads[person].serial = paths ? "" : names[person];
				pads[person].path = paths ? names[person] : "";
			}
			frame();
			four_players();
			for (person = A; person <= D; person++)
				pads[person].id = 0;
			frame();
			everyone(NONE, NONE, NONE, NONE);
			for (person = D; person >= A; person--)
				pads[person].id = ++last_id;
			frame();
			everyone(A, B, C, D);
			/* (or all between two frames, as while a map loads) */
			for (person = D; person >= A; person--)
				pads[person].id = ++last_id;
			frame();
			everyone(A, B, C, D);
		}
		return 0;
	}
	/* two of one model with a serial number, one back before the other */
	CASE("two-back-in-turn")
	{
		pads[A].serial = "one";
		pads[B].serial = "two";
		four_players();
		off(A);
		off(B);
		on(B);
		everyone(NONE, B, C, D);
		on(A);
		everyone(A, B, C, D);
		return 0;
	}
	/* SDL lists a gamepad its own drivers read (a DualSense) before all of the system's, however late it is
	turned on */
	CASE("listed-first")
	{
		pads[C].driver = DRIVER_HIDAPI;
		on(A);
		on(B);
		playing[A] = playing[B] = TRUE;
		frame();
		on(C);
		everyone(A, B, C, NONE);
		return 0;
	}
	/* another gamepad picked up for the one with the flat battery; one that was there all along, whose person is not
	playing, takes nobody's place */
	CASE("replacement")
	{
		four_players();
		on(SPARE);
		everyone(A, B, C, D);
		off(B);
		everyone(A, NONE, C, D);
		on(OTHER);
		everyone(A, OTHER, C, D);
		return 0;
	}
	/* SPACE: the keyboard is player 1 alone, and A's gamepad takes the first free controller */
	CASE("keyboard-alone")
	{
		on(A);
		on(B);
		on(C);
		playing[0] = playing[1] = playing[2] = TRUE;
		frame();
		halo_keyboard_alone_set(TRUE);
		pads[A].button = TRUE;
		frame();
		everyone(A, B, C, NONE);
		pads[A].button = FALSE;
		frame();
		playing[3] = TRUE;
		everyone(NONE, B, C, A);
		off(B);
		everyone(NONE, NONE, C, A);
		on(B);
		everyone(NONE, B, C, A);
		on(D);
		everyone(NONE, B, C, A);
		/* (player 1's again after the game) */
		off(D);
		memset(playing, 0, sizeof(playing));
		frame();
		everyone(A, B, C, NONE);
		return 0;
	}
	/* the keyboard and the only gamepad: players 1 and 2 */
	CASE("lone-gamepad")
	{
		on(A);
		everyone(A, NONE, NONE, NONE);
		pads[A].button = TRUE;
		playing[0] = playing[1] = TRUE;
		frame();
		everyone(A, NONE, NONE, NONE);
		pads[A].button = FALSE;
		frame();
		everyone(NONE, A, NONE, NONE);
		off(A);
		everyone(NONE, NONE, NONE, NONE);
		on(A);
		everyone(NONE, A, NONE, NONE);
		/* (player 2 stays on it when another is turned on) */
		on(B);
		everyone(B, A, NONE, NONE);
		return 0;
	}
	/* the keyboard is player 1 and the only gamepad player 2; two more are turned on, and player 2 quits: nobody
	else's changes, though the first gamepad would have been player 1's again had it come to this before they joined */
	CASE("player-2-quits")
	{
		on(A);
		playing[0] = playing[1] = TRUE;
		frame();
		on(B);
		on(C);
		playing[2] = TRUE;
		frame();
		everyone(B, A, C, NONE);
		playing[1] = FALSE;
		frame();
		everyone(B, A, C, NONE);
		/* (or with two players, and the ADD PLAYER screen open) */
		playing[2] = FALSE;
		split_players = TRUE;
		connected_gamepads();
		everyone(B, A, C, NONE);
		return 0;
	}
	/* a gamepad nobody plays with goes to sleep, then a player's drops out: it is the player's that is awaited, though
	the two cannot be told apart */
	CASE("spare-asleep")
	{
		on(A);
		on(SPARE);
		on(C);
		playing[0] = playing[2] = TRUE;
		frame();
		off(SPARE);
		CHECK(!gamepad_ports[1].waiting, "a spare reserved a controller");
		off(C);
		everyone(A, NONE, NONE, NONE);
		on(C);
		everyone(A, NONE, C, NONE);
		/* (the spare back too: the free controller is its own again) */
		on(SPARE);
		everyone(A, SPARE, C, NONE);
		return 0;
	}
	/* a pad drops out while choosing a profile, then player 1 cancels ADD PLAYER */
	CASE("cancel-adding")
	{
		on(A);
		on(B);
		on(C);
		playing[0] = playing[2] = TRUE;
		lobby_join.adding = TRUE;
		join4.state[1] = _join4_choosing;
		off(B);
		CHECK(gamepad_ports[1].waiting, "lost the controller choosing a profile");
		CHECK(join4_back(0), "player 1 could not cancel ADD PLAYER");
		off(C);
		on(C);
		everyone(A, NONE, C, NONE);
		return 0;
	}
	/* the host's pad disconnects, then its player leaves by keyboard.
	The campaign still remembers the controller that hosted. */
	CASE("keyboard-leave")
	{
		on(A);
		on(B);
		on(C);
		host(0);
		join(1);
		join(2);
		off(A);
		playing[0] = FALSE;
		off(C);
		on(C);
		everyone(NONE, B, C, NONE);
		return 0;
	}
	/* player 2 quits in the middle of a match and turns their gamepad off: the last one left is still player 1's */
	CASE("quitter-turns-off")
	{
		on(A);
		on(B);
		playing[0] = playing[1] = TRUE;
		screens = 2;
		frame();
		playing[1] = FALSE;
		off(B);
		everyone(A, NONE, NONE, NONE);
		frame();
		everyone(A, NONE, NONE, NONE);
		on(B);
		everyone(A, B, NONE, NONE);
		return 0;
	}
	/* ADD PLAYER opened with one gamepad on, the second turned on after: the first is still its host's */
	CASE("second-turned-on")
	{
		on(A);
		playing[0] = TRUE;
		split_players = TRUE;
		connected_gamepads();
		everyone(NONE, A, NONE, NONE);
		pads[B].id = ++last_id;
		connected_gamepads();
		everyone(A, B, NONE, NONE);
		return 0;
	}
	/* one player: the first gamepad left plays with the keyboard, once it is at rest */
	CASE("one-player")
	{
		on(A);
		on(B);
		playing[0] = TRUE;
		frame();
		pads[B].button = TRUE;
		off(A);
		drives(0, NONE);
		pads[B].button = FALSE;
		frame();
		everyone(B, NONE, NONE, NONE);
		/* (nothing awaited from a split screen game that is over) */
		on(A);
		playing[1] = TRUE;
		frame();
		off(B);
		everyone(NONE, A, NONE, NONE);
		playing[1] = FALSE;
		frame();
		everyone(A, NONE, NONE, NONE);
		return 0;
	}
	/* whoever's controller hosts, and whatever order the others join in */
	CASE("profiles")
	{
		short order, host_controller;

		for (host_controller = 0; host_controller < 4; host_controller++)
		{
			for (order = 0; order < 2; order++)
			{
				short index;

				main_menu();
				memset(controls, 0, sizeof(controls));
				host(host_controller);
				for (index = 0; index < 4; index++)
				{
					short controller = order ? 3 - index : index;

					if (controller != host_controller)
						join(controller);
				}
				/* (or a co-op checkpoint gives the host's player to the first controller:
				player_control_fix_for_loaded_game_state) */
				CHECK(player_ui_globals.single_player_controller[0] == host_controller,
					"the host's controller is forgotten");
				own_profiles();
			}
		}
		return 0;
	}
	/* the campaign's player 1 keeps the controller that chose it */
	CASE("campaign")
	{
		struct player_profile profile;

		last_used_profile = C;
		CHECK(campaign_profile(2, &profile), "no profile");
		player_ui_set_active_player_profile(0, C, &profile);
		CHECK(controls[2].yaw_rate != 0.0f, "player 1's controls are not on the controller that chose the campaign");
		return 0;
	}
	/* both at once: C hosts, the others join, and gamepads come and go before and during the match */
	CASE("whole-evening")
	{
		pads[D].driver = DRIVER_HIDAPI;
		on(A);
		on(B);
		on(C);
		host(2);
		join(0);
		join(1);
		on(D);
		join(3);
		everyone(A, B, C, D);
		off(A);
		off(C);
		everyone(NONE, B, NONE, D);
		on(A);
		on(C);
		everyone(A, B, C, D);
		own_profiles();
		return 0;
	}
	fprintf(stderr, "unknown case: %s\n", case_name);
	return 2;
}
