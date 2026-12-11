#include "harness.h"

#define csmemcpy memcpy
#define csmemcmp memcmp
#define csstrncpy strncpy
#define _stricmp strcmp

struct game_variant
{
	char name[24];
	short game_engine_index;
	long score_limit;
};
struct game_variant_options
{
	boolean auto_team_balance;
	long mode;
};
struct network_game
{
	struct { char name[128]; } map;
	struct game_variant variant;
	struct game_variant_options variant_options;
};
struct network_game_server { struct network_game game; };

static struct network_game_server server;
static boolean host, custom_edition = TRUE, mcc, running = TRUE;
static int ended;
static struct
{
	struct game_variant multiplayer_variant;
	boolean multiplayer_variant_specified;
} player_ui_globals;

static void game_variant_options_default(struct game_variant const *variant, struct game_variant_options *options)
{
	options->auto_team_balance = FALSE;
	options->mode = variant->game_engine_index;
}
static struct network_game_server *global_network_game_server_get(void) { return host ? &server : NULL; }
static struct network_game *network_game_server_get_game(void *game_server)
{
	return &((struct network_game_server *)game_server)->game;
}
static boolean custom_edition_cache_tags_loaded(void) { return custom_edition; }
static boolean mcc_cache_tags_loaded(void) { return mcc; }
static boolean game_engine_running(void) { return running; }
static void game_engine_end_game(void) { ended++; }
static short ui_widget_port_multiplayer_maps(char const *const **names, short *last_used) { return 0; }
static boolean ui_widget_port_multiplayer_map_choose(short index) { return FALSE; }
static boolean ui_widget_port_game_variant_set(struct game_variant *variant, struct game_variant_options const *options)
{
	return FALSE;
}
static void saved_game_file_remember_last_used_multiplayer_variant_directory(char const *directory) {}

#include "under_test.inc"

static struct game_variant const ctf = { "ctf_custom", 1, 3 };
static struct game_variant const slayer = { "slayer", 2, 25 };

/* the lobby's gametype, as ui_widget_port_game_variant_set gives it the server */
static void lobby_choose(struct game_variant const *variant, boolean balance)
{
	struct game_variant chosen = *variant;
	struct game_variant_options options = { 0 };

	options.auto_team_balance = balance;
	options.mode = variant->game_engine_index;
	player_ui_set_game_variant(&chosen);
	player_ui_set_game_variant_options(&options);
	server.game.variant = chosen;
	server.game.variant_options = options;
}

/* the next round, as network_game_server_setup_game_from_playlist sets it up
after the postgame: from the stage, the options from the menus' gametype */
static void next_round(void)
{
	game_engine_get_current_stage(&server.game.variant, server.game.map.name);
	network_game_server_variant_options(&server.game.variant, &server.game.variant_options);
}

int main(int argc, char **argv)
{
	char const *case_name = argc == 2 ? argv[1] : "";
	struct game_variant const *expected = &ctf;
	boolean expect_restart = TRUE;

	host = TRUE;
	/* (the stage as a player's host sets it up: carousel, no gametype; the lobby
	names the map, as ui_widget_port_multiplayer_map_choose does) */
	strcpy(global_stage.map_name, "levels\\test\\carousel\\carousel");
	strcpy(server.game.map.name, "custom_maps\\beavercreek_ce");
	game_engine_override_map_name(server.game.map.name);
	CASE("restart") { lobby_choose(&ctf, TRUE); }
	else CASE("map-elsewhere")
	{
		/* (a map set on the server without the stage: a vote, PLAY NOW) */
		lobby_choose(&ctf, TRUE);
		strcpy(server.game.map.name, "custom_maps\\hangemhigh_ce");
	}
	else CASE("gametype-elsewhere")
	{
		/* (the server's gametype is not the menus' last one) */
		lobby_choose(&slayer, FALSE);
		server.game.variant = ctf;
		server.game.variant_options.auto_team_balance = TRUE;
		server.game.variant_options.mode = ctf.game_engine_index;
	}
	else CASE("client") { lobby_choose(&ctf, TRUE); host = FALSE; expect_restart = FALSE; }
	else CASE("mcc") { lobby_choose(&ctf, TRUE); mcc = TRUE; expect_restart = FALSE; }
	else CASE("over") { lobby_choose(&ctf, TRUE); running = FALSE; expect_restart = FALSE; }
	else return 2;

	{
		struct network_game before = server.game;
		boolean restarted = pc_menu_restart_game(NULL);

		CHECK(restarted == expect_restart && ended == expect_restart, "restart %d, ended %d", restarted, ended);
		if (!expect_restart)
			return 0;
		host = TRUE;
		next_round();
		CHECK(pc_menu_new_game_apply(), "the restart is not applied in the pregame");
		CHECK(server.game.variant.game_engine_index == expected->game_engine_index,
			"the next round's game engine is %d, not %d", server.game.variant.game_engine_index,
			expected->game_engine_index);
		CHECK(!memcmp(&server.game.variant, &before.variant, sizeof(before.variant)), "the gametype changed");
		CHECK(!strcmp(server.game.map.name, before.map.name), "the next round's map is %s", server.game.map.name);
		CHECK(server.game.variant_options.auto_team_balance == before.variant_options.auto_team_balance &&
			server.game.variant_options.mode == before.variant_options.mode, "the gametype's options changed");
	}
	return 0;
}
