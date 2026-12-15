/* The first profile enumeration finishes while the menu waits for it. */
#include "harness.h"

#define PC_MENU_TAG_PREFIX "pc\\"
#define UI_WIDGET_DEFINITION_TAG 1
static struct { boolean loaded; } menu_tags = { TRUE };
static struct { void *menus; } build;
static struct { void *initialization_thread; short filesystem_check_result; } widget_globals;
static char const *screen;
static int worker, edits;
static boolean running;

static char const *config_string(char const *key) { return screen; }
static long tag_loaded(long group, char const *name) { return !strcmp(name, "pc\\gametype\\list") ? 1 : NONE; }
static char const *menu_tags_main_menu_name(void) { return "main"; }
#define platform_log(...) ((void)0)
static boolean thread_has_exited(void *thread)
{
	CHECK(thread == &worker, "wrong thread");
	return !running;
}

static void Sleep(unsigned long milliseconds)
{
	CHECK(running && milliseconds, "unexpected wait");
	running = FALSE;
}

boolean pc_menu_profile_edit_begin(void)
{
	CHECK(!running, "profile editing raced the startup scan");
	edits++;
	return TRUE;
}

#include "under_test.inc"

int main(void)
{
	widget_globals.initialization_thread = &worker;
	running = TRUE;
	screen = "";
	CHECK(!strcmp(pc_menus_root_name(), "main") && running, "ordinary startup waited");
	screen = "missing";
	CHECK(!strcmp(pc_menus_root_name(), "main") && running, "missing screen waited");
	screen = "gametype/list";
	CHECK(!strcmp(pc_menus_root_name(), "pc\\gametype\\list") && edits == 1, "shortcut lost");
	CHECK(widget_globals.initialization_thread == &worker, "widget processing lost the thread");
	widget_globals.filesystem_check_result = 1;
	CHECK(!strcmp(pc_menus_root_name(), "main") && edits == 1, "edited after a failed scan");
	widget_globals.initialization_thread = NULL;
	widget_globals.filesystem_check_result = 0;
	CHECK(!strcmp(pc_menus_root_name(), "pc\\gametype\\list") && edits == 2, "synchronous scan");
	return 0;
}
