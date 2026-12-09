/*
WIDGET_DELETE_ONCE.C (test)

The real ui_widget_delete, ui_widget_load_by_name_or_tag and
ui_widget_launch_widget (ui_widget.c) over a fake widget pool that refuses a
pointer it no longer holds, as the game's does. The PC version's new profile
screens close themselves, and the 'deleted' handler of each opens the next
screen, which takes the active screen's place: the screen being deleted.
test_widget_delete_once.py takes the code, the widget instance and the enums
(under_test.inc, widget_instance.inc, enums.inc).
*/

#include <stddef.h>
#include "harness.h"
#include "enums.inc"

typedef unsigned short word;
enum { MAXIMUM_NUMBER_OF_LOCAL_PLAYERS = 4, MAXIMUM_GAMEPADS = 4 };
/* (only its identity matters: ui_widget.c numbers it after the gamepad's buttons) */
enum { _widget_event_deleted = 33 };
enum { _error_silent };

struct widget_animation_data { long unused; };
#include "widget_instance.inc"

/* the definitions' tags, by index */
enum
{
	CREATING,	/* main_menu/profile_manager/settings_creating_profile */
	SAVING,		/* main_menu/profile_manager/settings_saving_profile */
	EDIT,		/* ...player_profile_edit/player_profile_edit_screen */
	MENU,		/* a screen with an item whose 'deleted' handler opens a screen */
	MENU_ITEM,
	PLAIN,		/* a screen with no handlers */
	NUMBER_OF_DEFINITIONS
};
struct ui_widget_event_handler_reference { long flags; short event_type; short function; struct { long index; } widget_tag; };
struct ui_widget_definition
{
	short type;
	short controller_index;
	char const *name;
	long flags;
	struct { long count; void *address; } event_handlers;
};
static struct ui_widget_event_handler_reference handlers[NUMBER_OF_DEFINITIONS];
static struct ui_widget_definition definitions[NUMBER_OF_DEFINITIONS];
static struct ui_widget_definition *ui_widget_definition_get(long tag_index) { return &definitions[tag_index]; }
static char const *tag_get_name(long tag_index) { return definitions[tag_index].name; }
#define tag_loaded(group, name) NONE

/* the widget pool: a pointer freed twice, or one it never gave, fails */
enum { POOL_SLOTS = 32 };
static void *pool_live[POOL_SLOTS];
static long pool_used;
static void *widget_memory_pool;
static struct widget_instance *closing_child;
static void *pool_new_pointer(void *pool, long size, char const *file, long line)
{
	long slot;

	for (slot = 0; slot < POOL_SLOTS && pool_live[slot]; slot++);
	CHECK(slot < POOL_SLOTS, "the fake pool is full");
	pool_live[slot] = calloc(1, (size_t)size);
	pool_used++;
	return pool_live[slot];
}
static void dispose_pointer(void *pool, void *p)
{
	long slot;

	if (closing_child)
	{
		CHECK(closing_child->parent != p && closing_child->previous != p && closing_child->next != p,
			"the closing child still points into the tree being released");
		if (p == closing_child)
			closing_child = NULL;
	}
	for (slot = 0; slot < POOL_SLOTS && pool_live[slot] != p; slot++);
	CHECK(slot < POOL_SLOTS, "invalid pointer: a widget freed twice");
	/* (its memory is kept: only which pointers the pool holds is checked) */
	pool_live[slot] = NULL;
	pool_used--;
}
static boolean pool_holds(void *p)
{
	long slot;

	for (slot = 0; slot < POOL_SLOTS && pool_live[slot] != p; slot++);
	return slot < POOL_SLOTS;
}

struct event_record { short controller_index; };

/* the 'deleted' handlers' function, as the game's "new campaign decision":
each widget runs it once */
static long deleted_runs[NUMBER_OF_DEFINITIONS];
static boolean ui_widget_event_handler_function_invoke(struct widget_instance *widget, struct event_record *event,
	long function, boolean *widget_deleted)
{
	deleted_runs[widget->definition_tag_index]++;
	CHECK(deleted_runs[widget->definition_tag_index] == 1, "the 'deleted' handler of %s ran %ld times", widget->name,
		deleted_runs[widget->definition_tag_index]);
	return TRUE;
}

struct widget_stack_data { long previous_widget_tag; long focused_child_parent_widget_tag; short focused_child_index;
	short local_player_index; };
static struct
{
	boolean initialized;
	struct widget_instance *active_widgets[MAXIMUM_NUMBER_OF_LOCAL_PLAYERS];
	void *widget_stack[MAXIMUM_NUMBER_OF_LOCAL_PLAYERS];
	short pause_game_time_count;
	boolean sound_paused;
} widget_globals;
static long pushes, errors;
#define push_widget(stack, data) (pushes++)
#define error(...) (errors++)
#define match_vassert(file, line, condition, ...) do { if (!(condition)) abort(); } while (0)
#define csmemset memset
#define csstrncmp strncmp
static boolean cache_files_multiplayer_region(char *build) { return TRUE; }
#define cache_files_show_multiplayer_unavailable(message, build) ((void)0)
#define WIDGET_DELETED_PLAYER_CONTROL_INHIBIT_FLAGS 0
#define player_control_inhibit_buttons(player, flags, inhibit) ((void)0)
#define local_player_get_next(player) NONE
static boolean we_are_at_the_main_menu = TRUE;
#define game_time_get_paused() FALSE
#define game_time_set_paused(paused) ((void)0)
#define main_menu_ensure_player_queues_exist() ((void)0)
#define game_time_dispose_from_old_map() ((void)0)
#define game_time_initialize_for_new_map() ((void)0)
#define game_time_start() ((void)0)
#define sound_pause(paused) ((void)0)
#define custom_edition_menu_widget_deleted(widget) ((void)0)
#define ui_widget_port_row_forget(widget) ((void)0)
static struct widget_instance *ui_mouse_hover_row, *ui_widget_port_error_text_box;
typedef struct { short y0, x0, y1, x1; } rectangle2d;
#include "mouse_target.inc"
static struct ui_mouse_target ui_mouse_targets[4];
static long ui_mouse_target_count, ui_mouse_dead_count, ui_mouse_dead_after[1];
static rectangle2d ui_mouse_dead_bounds[1];
wchar_t *ui_widget_port_error_text;
static struct widget_instance *column_remembered_list, *column_remembered_row;

/* a new widget, a child last among its parent's */
static void widget_instance_initialize(struct widget_instance *widget, struct widget_instance *parent,
	struct ui_widget_definition *definition, long tag_index, short local_player_index, short widget_stack)
{
	memset(widget, 0, sizeof(*widget));
	widget->definition_tag_index = tag_index;
	widget->name = definition->name;
	widget->local_player_index = local_player_index;
	widget->type = definition->type;
	widget->parent = parent;
	if (parent)
	{
		struct widget_instance **link = &parent->child;

		while (*link)
		{
			widget->previous = *link;
			link = &(*link)->next;
		}
		*link = widget;
	}
}

void ui_widget_delete(struct widget_instance *widget);
static void ui_widget_delete_children_recursive(struct widget_instance *widget);
static struct widget_instance *ui_widget_launch_widget(struct widget_instance *widget, long new_widget_tag_index);
struct widget_instance *ui_widget_load_by_name_or_tag(char const *name, long tag_index, struct widget_instance *parent,
	short local_player_index, long invoking_widget_tag, long focused_child_parent_widget_tag, short focused_child_index);
struct widget_instance *widget_instance_get_topmost_parent(struct widget_instance *widget);
int widget_instance_get_child_index_from_parent(struct widget_instance *widget);

#include "under_test.inc"

/* a definition whose 'deleted' handler runs its function and opens another */
static void define(long tag, char const *name, long opens)
{
	definitions[tag].type = _ui_widget_type_container;
	definitions[tag].controller_index = _widget_controller_any;
	definitions[tag].name = name;
	definitions[tag].flags = FLAG(_widget_dont_push_history_data_bit);
	if (opens != NONE)
	{
		handlers[tag].event_type = _widget_event_deleted;
		handlers[tag].flags = FLAG(_event_handler_run_function_bit) | FLAG(_event_handler_open_widget_bit);
		handlers[tag].widget_tag.index = opens;
		definitions[tag].event_handlers.count = 1;
		definitions[tag].event_handlers.address = &handlers[tag];
	}
}

static struct widget_instance *open_screen(long tag)
{
	return ui_widget_load_by_name_or_tag(NULL, tag, NULL, NONE, NONE, NONE, NONE);
}

int main(int argc, char **argv)
{
	const char *case_name = argc > 1 ? argv[1] : "";
	struct widget_instance *creating, *saving, *menu, *item, *screen;

	widget_globals.initialized = TRUE;
	define(CREATING, "settings_creating_profile", SAVING);
	define(SAVING, "settings_saving_profile", EDIT);
	define(EDIT, "player_profile_edit_screen", NONE);
	define(MENU, "main_menu_list", NONE);
	define(MENU_ITEM, "main_menu_item", EDIT);
	define(PLAIN, "plain_screen", NONE);

	CASE("hover-after-row-deletion")
	{
		rectangle2d menu_bounds = { 0, 0, 60, 100 };
		rectangle2d row_bounds = { 0, 0, 20, 100 };

		menu = open_screen(PLAIN);
		item = ui_widget_load_by_name_or_tag(NULL, PLAIN, menu, NONE, NONE, NONE, NONE);
		ui_mouse_targets[0] = (struct ui_mouse_target){ .widget = menu, .bounds = menu_bounds, .kind = _ui_mouse_target_item };
		ui_mouse_targets[1] = (struct ui_mouse_target){ .widget = item, .bounds = row_bounds, .kind = _ui_mouse_target_item };
		ui_mouse_targets[2] = ui_mouse_targets[1];
		ui_mouse_target_count = 3;
		ui_mouse_hover_row = item;
		CHECK(ui_mouse_target_at(5, 5)->widget == item, "the drawn row did not receive hover");
		ui_widget_delete(item);
		CHECK(!pool_holds(item), "the row is still in the widget pool");
		CHECK(!ui_mouse_target_at(5, 5), "pending hover hit a deleted row or the menu behind it");
		CHECK(!ui_mouse_hover_row && !ui_mouse_targets[1].widget && !ui_mouse_targets[2].widget,
			"a reference to the deleted row survived");
		CHECK(ui_mouse_target_at(5, 40)->widget == menu, "deleting a row disabled the rest of the menu");
		return 0;
	}
	CASE("deleted-button-label")
	{
		rectangle2d icon = { 0, 0, 20, 20 };
		rectangle2d labeled_button = { 0, 0, 20, 100 };

		menu = open_screen(PLAIN);
		item = ui_widget_load_by_name_or_tag(NULL, PLAIN, menu, NONE, NONE, NONE, NONE);
		ui_mouse_targets[0] = (struct ui_mouse_target){ .widget = menu, .label = item,
			.bounds = labeled_button, .icon_bounds = icon, .kind = _ui_mouse_target_button };
		ui_mouse_target_count = 1;
		ui_widget_delete(item);
		CHECK(!ui_mouse_targets[0].label && !ui_mouse_target_at(50, 5), "deleted label still belongs to the button");
		CHECK(ui_mouse_target_at(5, 5)->widget == menu, "deleting the label disabled the button icon");
		return 0;
	}

	/* the new profile's screens close one after another (auto_close), each
	opening the next: each is deleted once, and the last is shown */
	CASE("new-profile-screens")
	{
		creating = open_screen(CREATING);
		ui_widget_delete(creating);
		saving = widget_globals.active_widgets[0];
		CHECK(saving && saving != creating && saving->definition_tag_index == SAVING,
			"the screen its 'deleted' handler opens is not the active one");
		CHECK(!pool_holds(creating) && pool_holds(saving) && pool_used == 1,
			"%ld widgets held after the first screen closed, not 1", pool_used);
		ui_widget_delete(saving);
		screen = widget_globals.active_widgets[0];
		CHECK(screen && screen->definition_tag_index == EDIT, "the profile's settings are not the active screen");
		CHECK(pool_used == 1 && pool_holds(screen), "%ld widgets held at the settings, not 1", pool_used);
		CHECK(deleted_runs[CREATING] == 1 && deleted_runs[SAVING] == 1, "a 'deleted' handler did not run");
		CHECK(errors == 0, "%ld errors", errors);
		return 0;
	}
	/* a screen's child whose 'deleted' handler opens a screen, while its
	screen is deleted: the screen and its child are deleted once */
	CASE("child-opens-a-screen")
	{
		menu = open_screen(MENU);
		item = ui_widget_load_by_name_or_tag(NULL, MENU_ITEM, menu, NONE, NONE, NONE, NONE);
		CHECK(menu->child == item && pool_used == 2, "the item is not the menu's child");
		ui_widget_delete(menu);
		screen = widget_globals.active_widgets[0];
		CHECK(screen && screen->definition_tag_index == EDIT, "the screen the item opened is not the active one");
		CHECK(pool_used == 1 && pool_holds(screen), "%ld widgets held, not 1", pool_used);
		return 0;
	}
	/* the child closes first; its handler replaces the screen that owns it */
	CASE("child-replaces-parent")
	{
		menu = open_screen(MENU);
		ui_widget_load_by_name_or_tag(NULL, PLAIN, menu, NONE, NONE, NONE, NONE);
		item = ui_widget_load_by_name_or_tag(NULL, MENU_ITEM, menu, NONE, NONE, NONE, NONE);
		ui_widget_load_by_name_or_tag(NULL, PLAIN, menu, NONE, NONE, NONE, NONE);
		menu->focused_child = item;
		closing_child = item;
		ui_widget_delete(item);
		screen = widget_globals.active_widgets[0];
		CHECK(screen && screen->definition_tag_index == EDIT && pool_holds(screen),
			"the child's replacement screen is not active");
		CHECK(!closing_child && pool_used == 1 && deleted_runs[MENU_ITEM] == 1,
			"the child or its old screen did not finish closing");
		return 0;
	}
	/* a screen deleted with nothing opened in its place leaves none active */
	CASE("plain-screen")
	{
		screen = open_screen(PLAIN);
		CHECK(widget_globals.active_widgets[0] == screen, "the screen opened is not the active one");
		ui_widget_delete(screen);
		CHECK(widget_globals.active_widgets[0] == NULL && pool_used == 0, "the deleted screen is still active or held");
		return 0;
	}
	fprintf(stderr, "unknown case: %s\n", case_name);
	return 2;
}
