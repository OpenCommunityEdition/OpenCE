#include "harness.h"
#include "modes.inc"

struct widget_instance { char name[32]; long definition_tag_index; };
struct event_record { int unused; };
static struct { void *server, *client; boolean accept_remote_connections; } bss_004566dc;
static struct { short mode; boolean game_private, cooperative_maximum_players_set; } multiplayer;
static boolean paused, internet, listed, fail_client;
static unsigned int joined;
static int connection, link_errors, player_spawn_count;
static char previous_map[64];
static boolean installed, refreshed, ce_enabled = TRUE;

struct game_variant { int unused; };

#define global_network_game_server_get() bss_004566dc.server
#define global_network_game_client_get() bss_004566dc.client
#define dispose_global_network_game_server() (bss_004566dc.server = NULL)
#define dispose_global_network_game_client() (bss_004566dc.client = NULL)
#define pc_menu_tag(index) ((index) == 1)
#define player_ui_reset_single_player_local_player_controllers() ((void)0)
#define player_ui_local_player_left_multiplayer_game(index) (joined &= ~(1u << (index)))
#define player_ui_clear_multiplayer_variant() ((void)0)
#define csstrcpy strcpy
#define csstrncpy strncpy
#define csmemcpy memcpy
#define halo_server_mode() FALSE
#define server_director_first_level() ""
#define player_ui_game_variant_specified(variant) FALSE
#define main_get_multiplayer_map_name() previous_map
#define main_set_multiplayer_map_name(name) strcpy(previous_map, name)
#define custom_edition_level_name(name) (!strncmp(name, "custom_maps\\", sizeof("custom_maps\\") - 1))
#define halo_custom_edition_tag_cache() ce_enabled
#define custom_edition_maps_look_again() (refreshed = TRUE)
#define custom_edition_map_file_named(name, path) ((void)(path), refreshed && installed)
#define game_engine_playlist_begin() ((void)0)
#define game_connection_set(c) (connection = (c))
#define network_game_server_pause_countdown(s,p) (paused = (p))
#define network_game_client_network_available() FALSE
#define display_error_when_main_menu_loaded(code) (link_errors++)
#define error(...) ((void)0)
#define config_boolean(name) TRUE
#define multiplayer_player(controller) (joined |= 1u << (controller))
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

/* Returning from a folder stays in the map picker. */
enum { MAP_STEP_MAPS, MAP_STEP_DIFFICULTIES };
static struct { short step, first; boolean campaign; } map_list, mcc_host_list;
static short mcc_host_folder_first[2];
struct custom_edition_map_browser { boolean in_folder; };
static struct custom_edition_map_browser browser;
#define custom_browser(kind,solo) (&browser)
#define custom_edition_browser_back(custom) ((custom)->in_folder)
#define map_kind_mcc(kind) FALSE
#define mcc_browser_focus(...) ((void)0)
#define mcc_map_browser_back(...) FALSE
#define map_step_open(...) ((void)0)
#define ui_play_audio_feedback_sound(sound) ((void)0)
#define ui_widget_port_go_back(list) ((void)0)
#define game_function(name,widget,event,deleted) \
    ((void)(!strcmp(name, "shutdown network game") && network_game_cancel(widget, event, deleted)))

#include "under_test.inc"

int main(int argc, char **argv)
{
    struct widget_instance widget = {0}, editor = {"gametype_select_screen", 1};
    boolean deleted = FALSE;
    boolean local = !strcmp(argv[1], "split");
    boolean online = !strcmp(argv[1], "internet");

    snprintf(widget.name, sizeof(widget.name), "multiplayer_type_create_%s_item", argv[1]);
    internet = listed = !online;
    bss_004566dc.accept_remote_connections = local;
    /* The server takes its first map from the playlist before the map picker opens. */
    strcpy(previous_map, "custom_maps\\removed");
    CHECK(multiplayer_host(&widget, NULL, 0, &deleted), "host failed");
    CHECK(!strcmp(global_stage.map_name, "levels\\test\\carousel\\carousel"), "host advertised a removed map");
    CHECK(connection == 2 && paused && bss_004566dc.client, "setup must keep the countdown paused");
    CHECK(internet == online && listed == online, "wrong Internet hosting state");
    CHECK(network_game_is_splitscreen_local() == local, "wrong remote admission");
    CHECK(check_networking_and_generate_error() == local && link_errors == !local, "wrong offline behavior");
    player_spawn_count = 2;
    multiplayer_type_menu_initialize(&widget, NULL, &deleted);
    CHECK(player_spawn_count == 1, "multiplayer kept the co-op spawn count");
    CHECK(bss_004566dc.server && bss_004566dc.client, "Xbox menu lost its game");
    /* GAME TYPE in Server Setup also runs "mp type menu initialize". */
    multiplayer_type_menu_initialize(&editor, NULL, &deleted);
    CHECK(bss_004566dc.server && bss_004566dc.client && joined, "opening GAME TYPE closed setup");
    joined = (1u << MAXIMUM_LOCAL_PLAYERS) - 1;
    browser.in_folder = TRUE;
    map_list_back(&widget, &deleted);
    CHECK(!deleted && bss_004566dc.server && joined, "leaving a folder closed setup");
    browser.in_folder = FALSE;
    map_list_back(&widget, &deleted);
    CHECK(deleted && (bss_004566dc.server == NULL) == local && (bss_004566dc.client == NULL) == local,
          "wrong cleanup on return");
    CHECK(joined == (local ? 0 : (1u << MAXIMUM_LOCAL_PLAYERS) - 1), "wrong local joins on return");
    deleted = FALSE;
    installed = TRUE;
    refreshed = FALSE;
    strcpy(previous_map, "custom_maps\\installed");
    CHECK(multiplayer_host(&widget, NULL, 0, &deleted), "second host failed");
    CHECK(!strcmp(global_stage.map_name, "custom_maps\\installed"), "lost available CE map");
    ce_enabled = FALSE;
    CHECK(multiplayer_host(&widget, NULL, 0, &deleted), "CE disabled host failed");
    CHECK(!strcmp(global_stage.map_name, "levels\\test\\carousel\\carousel"), "host advertised a disabled map");
    refreshed = FALSE;
    strcpy(previous_map, "mcc_maps\\arena");
    CHECK(multiplayer_host(&widget, NULL, 0, &deleted), "MCC host failed");
    CHECK(!refreshed && !strcmp(global_stage.map_name, "mcc_maps\\arena"), "changed MCC map");
    strcpy(previous_map, "levels\\test\\wizard\\wizard");
    CHECK(multiplayer_host(&widget, NULL, 0, &deleted), "stock host failed");
    CHECK(!refreshed && !strcmp(global_stage.map_name, "levels\\test\\wizard\\wizard"), "changed stock map");
    fail_client = TRUE;
    CHECK(!multiplayer_host(&widget, NULL, 0, &deleted), "ignored failure to create local client");
    CHECK(!bss_004566dc.server && !bss_004566dc.client, "partial host left behind");
    CHECK(!local || !joined, "failed local game kept a controller joined");
    return 0;
}
