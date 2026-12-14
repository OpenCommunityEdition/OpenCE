/*
CHAT_COOP_CINEMATIC.C (test)

The text chat through a network co-op game's cinematics, real code over a
fake world: port/linux/game/network_chat.c hides the chat, so that no line
is typed nor shown, in a menu, a cinematic or while the HUD is hidden, but
in network co-op (network_coop.c's network_coop_active) only in a menu; the
votes' keys still do nothing in a cinematic; the lines are drawn clear
of the letterbox's bars (cinematics.c's cinematic_render); and while a
cinematic draws the first local player's view alone (main.c's
main_game_render), that view shows the line another local player types.
Between a network game's rounds (its carnage report, and its lobby's menus
over the main menu's scene), where no view is drawn, the chat shows over the
screen: only a menu over the carnage report hides it, and in the lobby, whose
menus are always up, a text field typing.
test_chat_coop_cinematic.py takes the code (under_test.inc).
*/

#include "harness.h"

#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define MIN(a, b) ((a) < (b) ? (a) : (b))

/* game_connection's values (game/game.h) */
#include "config.inc"

/* the fake world: the game's connection, its scenario's type, whether a
multiplayer game runs, a menu up, a cinematic playing, the HUD shown, and
the letterbox's amount; whether a map's game ticks (the main menu's scene's
too), the carnage report is drawn over the whole screen, and a menu's text
field types */
struct scenario { short type; };
struct cinematic_global_data { real letterbox_amount; };
struct hud_scripted_globals_data { boolean show_hud; };

static short connection = _game_connection_network_server;
static struct scenario scenario = { _scenario_type_solo };
static struct scenario *global_scenario = &scenario;
static boolean engine_running;
static boolean menu_up;
static boolean cinematic;
static struct cinematic_global_data cinematic_data;
static struct cinematic_global_data *cinematic_globals = &cinematic_data;
static struct hud_scripted_globals_data hud_data = { TRUE };
static struct hud_scripted_globals_data *hud_scripted_globals = &hud_data;
static boolean in_progress = TRUE;
static boolean single_screen;
static boolean text_field;

/* the local players: each controller's (controller_remap.c), and the first */
static short controller_players[4] = { 0, 1, 2, 3 };

static short game_connection(void) { return connection; }
static short controller_remap_local_player(short controller) { return controller_players[controller]; }
static short local_player_get_next(short local_player_index) { return local_player_index == NONE ? 0 : NONE; }
static boolean game_engine_running(void) { return engine_running; }
static boolean ui_widgets_active(void) { return menu_up; }
static boolean cinematic_in_progress(void) { return cinematic; }
static boolean game_in_progress(void) { return in_progress; }
static boolean game_engine_force_single_screen(void) { return single_screen; }
static int halo_menu_text_typing(void) { return text_field; }

#include "under_test.inc"

static void multiplayer(void)
{
	scenario.type = _scenario_type_multiplayer;
	engine_running = TRUE;
}

/* a network game's lobby: its menus over the main menu's scene */
static void lobby(void)
{
	scenario.type = _scenario_type_main_menu;
	menu_up = TRUE;
}

int main(int argc, char **argv)
{
	const char *name = argc > 1 ? argv[1] : "";

	if (!strcmp(name, "coop-cinematic"))
	{
		/* the host's and a client's: the chat shows, the votes' keys do nothing */
		cinematic = TRUE;
		cinematic_data.letterbox_amount = 1.0f;
		CHECK(!chat_hidden(), "the host's chat hidden in a co-op cinematic");
		connection = _game_connection_network_client;
		CHECK(!chat_hidden(), "a client's chat hidden in a co-op cinematic");
		CHECK(chat_view_hidden(), "the votes' keys open in a cinematic");
	}
	else if (!strcmp(name, "coop-hud-hidden"))
	{
		hud_data.show_hud = FALSE;
		CHECK(!chat_hidden(), "the chat hidden in co-op with the HUD hidden");
	}
	else if (!strcmp(name, "coop-menu"))
	{
		menu_up = TRUE;
		cinematic = TRUE;
		CHECK(chat_hidden(), "the chat shown over a menu in co-op");
	}
	else if (!strcmp(name, "coop-playing"))
		CHECK(!chat_hidden() && !chat_view_hidden(), "the chat hidden in co-op play");
	else if (!strcmp(name, "multiplayer-cinematic"))
	{
		/* as before: a multiplayer map's cinematic and a hidden HUD hide it */
		multiplayer();
		cinematic = TRUE;
		CHECK(chat_hidden(), "the chat shown in a multiplayer cinematic");
		cinematic = FALSE;
		CHECK(!chat_hidden(), "the chat hidden in multiplayer play");
		hud_data.show_hud = FALSE;
		CHECK(chat_hidden(), "the chat shown in multiplayer with the HUD hidden");
	}
	else if (!strcmp(name, "local-cinematic"))
	{
		connection = _game_connection_local;
		cinematic = TRUE;
		CHECK(chat_hidden(), "the chat shown in a local game's cinematic");
	}
	else if (!strcmp(name, "split-screen-typing"))
	{
		/* the second local player types (on the second controller) */
		chat_input.active = TRUE;
		chat_input.controller = 1;
		CHECK(chat_typing_view(1), "the typing player's view without the line");
		CHECK(!chat_typing_view(0), "another player's own view with the line");
		cinematic = TRUE;
		CHECK(chat_typing_view(0), "the cinematic's one view without the second player's line");
		CHECK(!chat_typing_view(2), "a view the cinematic does not draw with the line");
		chat_input.controller = 0;
		CHECK(chat_typing_view(0), "the first player's own line not in the cinematic's view");
	}
	else if (!strcmp(name, "carnage-report"))
	{
		/* the round's map, drawn over the whole screen: its cinematic and
		hidden HUD hide nothing, as no view is drawn */
		multiplayer();
		single_screen = TRUE;
		cinematic = TRUE;
		hud_data.show_hud = FALSE;
		CHECK(!chat_hidden(), "the chat hidden at the carnage report");
		CHECK(chat_between_rounds() && !chat_in_lobby(), "the carnage report not between rounds");
		menu_up = TRUE;
		CHECK(chat_hidden(), "the chat shown over a menu at the carnage report");
		/* (a local game's carnage report has no chat) */
		connection = _game_connection_local;
		CHECK(!chat_between_rounds(), "a local game's carnage report between a network game's rounds");
	}
	else if (!strcmp(name, "lobby"))
	{
		/* the lobby's menus, always up, hide nothing; a text field typing does */
		lobby();
		CHECK(!chat_hidden(), "the chat hidden in the lobby's menus");
		CHECK(chat_in_lobby() && chat_between_rounds(), "the lobby not between rounds");
		text_field = TRUE;
		CHECK(chat_hidden(), "the chat shown while a menu's text field types");
		/* (a map loading: no game ticks) */
		text_field = FALSE;
		scenario.type = _scenario_type_multiplayer;
		in_progress = FALSE;
		CHECK(chat_in_lobby(), "a map loading not between rounds");
		/* (the main menu itself, of no network game: as before) */
		in_progress = TRUE;
		lobby();
		connection = _game_connection_local;
		CHECK(!chat_in_lobby() && chat_hidden(), "the chat shown in a local game's menus");
	}
	else if (!strcmp(name, "round"))
	{
		/* a round: not between rounds, even with its menu up */
		multiplayer();
		menu_up = TRUE;
		CHECK(!chat_between_rounds(), "a round between rounds");
		CHECK(chat_hidden(), "the chat shown over a round's menu");
	}
	else if (!strcmp(name, "letterbox-bottom"))
	{
		/* the lines go up from above the motion sensor: kept above the bar */
		CHECK(chat_edge_clear_of_letterbox(400, FALSE, 480) == 400, "moved with no letterbox");
		cinematic_data.letterbox_amount = 1.0f;
		CHECK(chat_edge_clear_of_letterbox(450, FALSE, 480) <= 480 - 60, "in the bottom bar: %d",
			chat_edge_clear_of_letterbox(450, FALSE, 480));
		CHECK(chat_edge_clear_of_letterbox(300, FALSE, 480) == 300, "moved though clear of the bar");
		cinematic_data.letterbox_amount = 0.5f;
		CHECK(chat_edge_clear_of_letterbox(450, FALSE, 480) <= 480 - 30, "in the half-drawn bar");
		CHECK(chat_edge_clear_of_letterbox(450, FALSE, 480) >= 480 - 40, "moved further than the bar");
		cinematic_data.letterbox_amount = 2.0f;
		CHECK(chat_edge_clear_of_letterbox(470, FALSE, 480) >= 480 - 70, "past the whole bar");
		cinematic_globals = NULL;
		CHECK(chat_edge_clear_of_letterbox(470, FALSE, 480) == 470, "moved with no game");
	}
	else if (!strcmp(name, "letterbox-top"))
	{
		/* the touch controls' lines go down from under the weapon's panel:
		kept below the bar */
		CHECK(chat_edge_clear_of_letterbox(20, TRUE, 480) == 20, "moved with no letterbox");
		cinematic_data.letterbox_amount = 1.0f;
		CHECK(chat_edge_clear_of_letterbox(20, TRUE, 480) >= 60, "in the top bar: %d",
			chat_edge_clear_of_letterbox(20, TRUE, 480));
		CHECK(chat_edge_clear_of_letterbox(120, TRUE, 480) == 120, "moved though clear of the bar");
	}
	else
	{
		fprintf(stderr, "unknown case %s\n", name);
		return 2;
	}
	return 0;
}
