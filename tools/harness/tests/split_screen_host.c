#include "harness.h"
#include "modes.inc"

struct widget_instance { char name[32]; long definition_tag_index; };
struct event_record { int unused; };
static struct { void *server, *client; boolean accept_remote_connections; } bss_004566dc;
static struct { short mode; boolean game_private, cooperative_maximum_players_set; } multiplayer;
static boolean paused, internet, listed, fail_client;
static int connection, link_errors, player_spawn_count;

#define global_network_game_server_get() bss_004566dc.server
#define global_network_game_client_get() bss_004566dc.client
#define dispose_global_network_game_server() (bss_004566dc.server = NULL)
#define dispose_global_network_game_client() (bss_004566dc.client = NULL)
#define pc_menu_tag(index) ((index) == 1)
#define player_ui_reset_single_player_local_player_controllers() ((void)0)
#define player_ui_clear_multiplayer_joins() ((void)0)
#define player_ui_clear_multiplayer_variant() ((void)0)
#define game_engine_playlist_initialize() ((void)0)
#define game_engine_playlist_begin() ((void)0)
#define game_connection_set(c) (connection = (c))
#define network_game_server_pause_countdown(s,p) (paused = (p))
#define network_game_client_network_available() FALSE
#define display_error_when_main_menu_loaded(code) (link_errors++)
#define error(...) ((void)0)
#define config_boolean(name) TRUE
#define multiplayer_player(controller) TRUE
#define p2p_set_hosting_allowed(allowed) (internet = (allowed))
#define p2p_set_hosting_public(value) (listed = (value))

static boolean create_global_network_game_server(void)
{
    CHECK(!bss_004566dc.client && !bss_004566dc.server, "stale game");
    bss_004566dc.server = &multiplayer;
    return TRUE;
}

static boolean create_global_network_game_client(void)
{
    if (!fail_client)
        bss_004566dc.client = &multiplayer;
    return !fail_client;
}

#include "under_test.inc"

int main(int argc, char **argv)
{
    struct widget_instance widget;
    boolean deleted = FALSE;
    boolean local = !strcmp(argv[1], "split");
    boolean online = !strcmp(argv[1], "internet");
    snprintf(widget.name, sizeof(widget.name), "multiplayer_type_create_%s_item", argv[1]);
    internet = listed = !online;
    bss_004566dc.accept_remote_connections = local;
    CHECK(multiplayer_host(&widget, NULL, 0, &deleted), "host failed");
    CHECK(connection == 2 && paused && bss_004566dc.client, "setup must keep the countdown paused");
    CHECK(internet == online && listed == online, "wrong Internet hosting state");
    CHECK(network_game_is_splitscreen_local() == local, "wrong remote admission");
    CHECK(check_networking_and_generate_error() == local && link_errors == !local, "wrong offline behavior");
    widget.definition_tag_index = 0;
    multiplayer_type_menu_initialize(&widget, NULL, &deleted);
    CHECK(bss_004566dc.server && bss_004566dc.client, "Xbox menu lost its game");
    widget.definition_tag_index = 1;
    multiplayer_type_menu_initialize(&widget, NULL, &deleted);
    CHECK((bss_004566dc.server == NULL) == local && (bss_004566dc.client == NULL) == local, "wrong cleanup on return");
    fail_client = TRUE;
    CHECK(!multiplayer_host(&widget, NULL, 0, &deleted), "ignored failure to create local client");
    CHECK(!bss_004566dc.server && !bss_004566dc.client, "partial host left behind");
    return 0;
}
