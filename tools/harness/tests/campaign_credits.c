#include "harness.h"

static boolean mcc, custom_edition;
static int menus, movies, menu_requests;
static short next_level = NONE;

#define error(...) ((void)0)
#define main_goto_main_menu() (++menu_requests)
#define main_menu_load() (++menus)
#define game_end_credits_start() (++movies)
#define mcc_cache_tags_loaded() mcc
#define custom_edition_cache_tags_loaded() custom_edition
#define main_get_solo_level_name(level) (level)
#define main_set_map_name(name) (next_level = (name))
#define main_disallow_persistent_storage() ((void)0)

#include "under_test.inc"

int main(int argc, char **argv)
{
    boolean advance = !strcmp(argv[1], "advance");

    mcc = !strcmp(argv[1], "mcc");
    custom_edition = !strcmp(argv[1], "ce");
    ui_set_next_level(advance ? 1 : NONE);
    CHECK(!movies, "credits borrowed the menu's texture cache");
    CHECK(!menus, "loaded the menu inside the win handler");
    CHECK(menu_requests == !advance, "wrong number of menu requests");
    CHECK(next_level == (advance ? 1 : NONE), "wrong next level");
    return 0;
}
