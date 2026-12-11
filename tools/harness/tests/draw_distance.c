/* display.draw_distance as the camera's far clip distance (port/linux/game/draw_distance.c): put in place as a map
loads and when it changes, a value the console or a script set kept until then */
#include "harness.h"
static struct { real far_clip_distance; } rasterizer_globals = {1024.f};
static long setting = 1024;
static unsigned long changes;
long config_integer(const char *name) { return strcmp(name, "display.draw_distance") ? 0 : setting; }
unsigned long config_changes(void) { return changes; }
#include "under_test.inc"

/* the menu's OK, or another setting's: config_write counts every write */
static void setting_write(long value) { setting = value; changes++; }

int main(int argc, char **argv)
{
    char const *case_name = argc > 1 ? argv[1] : "";
    CASE("stock") {
        draw_distance_map_start();
        CHECK(rasterizer_globals.far_clip_distance == 1024.f, "the default is the game's own");
        draw_distance_update();
        CHECK(rasterizer_globals.far_clip_distance == 1024.f, "nothing changed");
    }
    CASE("first-frame") {
        setting = 4096;
        draw_distance_update();
        CHECK(rasterizer_globals.far_clip_distance == 4096.f, "put in place before any map loaded");
    }
    CASE("map-start") {
        setting = 4096;
        draw_distance_map_start();
        CHECK(rasterizer_globals.far_clip_distance == 4096.f, "as the map loads");
    }
    CASE("changed") {
        draw_distance_map_start();
        setting_write(2048);
        draw_distance_update();
        CHECK(rasterizer_globals.far_clip_distance == 2048.f, "the frame it changes");
        setting_write(4096);
        draw_distance_update();
        CHECK(rasterizer_globals.far_clip_distance == 4096.f, "and again");
    }
    CASE("console-kept") {
        setting = 2048;
        draw_distance_map_start();
        rasterizer_globals.far_clip_distance = 3000.f;
        draw_distance_update();
        CHECK(rasterizer_globals.far_clip_distance == 3000.f, "the console's value, no setting written");
        setting_write(2048);
        draw_distance_update();
        CHECK(rasterizer_globals.far_clip_distance == 3000.f, "another setting written, this one the same");
        setting_write(4096);
        draw_distance_update();
        CHECK(rasterizer_globals.far_clip_distance == 4096.f, "this one changed");
    }
    CASE("next-map") {
        setting = 4096;
        draw_distance_map_start();
        rasterizer_globals.far_clip_distance = 500.f;
        draw_distance_map_start();
        CHECK(rasterizer_globals.far_clip_distance == 4096.f, "a script's value lasts until the next map");
    }
    CASE("range") {
        setting = 100;
        draw_distance_map_start();
        CHECK(rasterizer_globals.far_clip_distance == 256.f, "too near");
        setting = 0;
        draw_distance_map_start();
        CHECK(rasterizer_globals.far_clip_distance == 256.f, "zero (the game's own would be 1024)");
        setting = -4096;
        draw_distance_map_start();
        CHECK(rasterizer_globals.far_clip_distance == 256.f, "negative");
        setting = 8192;
        draw_distance_map_start();
        CHECK(rasterizer_globals.far_clip_distance == 4096.f, "too far: High is the farthest");
        setting = 1000000;
        draw_distance_map_start();
        CHECK(rasterizer_globals.far_clip_distance == 4096.f, "far too far");
        setting = 4096;
        draw_distance_map_start();
        CHECK(rasterizer_globals.far_clip_distance == 4096.f, "the farthest");
    }
    return 0;
}
