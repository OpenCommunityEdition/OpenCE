#include "harness.h"

typedef struct { short y0, y1; } rectangle2d;
typedef struct { real y0, y1; } real_rectangle2d;
struct widget_instance
{
	long definition_tag_index;
	char const *name;
	struct widget_instance *parent, *child, *focused_child;
	short vertical_offset;
};

static short row_height = 28;
static real_rectangle2d test_capitals;
static real offset;
static boolean glowing;

#define pc_menu_tag(tag) ((tag) != NONE)
#define menu_draw_selected_text(bounds, text, scale, x, y) (glowing = TRUE, offset = (y))
#define rasterizer_draw_unicode_string_offset(bounds, text, x, y) (glowing = FALSE, offset = (y))
#define rasterizer_unicode_string_ink_bounds(bounds, text, ink) (*(ink) = test_capitals)

static void pc_menu_widget_text_bounds(long tag, rectangle2d *bounds, short *indent)
{
	bounds->y0 = 0;
	bounds->y1 = tag == 1 ? row_height : 22;
	*indent = 0;
}

#include "under_test.inc"

int main(void)
{
	struct widget_instance list = { .name = "options_menu" };
	struct widget_instance row = { .definition_tag_index = 1, .name = "op_pad_1", .parent = &list };
	struct widget_instance label = { .parent = &row };
	struct widget_instance value = { .parent = &row };
	struct widget_instance bar = { .name = "button_bar", .parent = &list };
	struct widget_instance button = { .parent = &bar };
	rectangle2d bounds = { 104, 122 };

	row.child = &label;
	row.focused_child = &value;
	list.focused_child = &row;
	test_capitals = (real_rectangle2d){ 108, 118 };
	CHECK(menu_option_label(&label, &bounds) && glowing && offset == 1, "small label above centre");
	CHECK(!menu_option_label(&value, &bounds), "the value or binding moved");
	label.definition_tag_index = NONE;
	CHECK(!menu_option_label(&label, &bounds), "a map's own label changed");
	label.definition_tag_index = 0;
	list.name = "indicator_options_menu";
	row.name = "op_radar display";
	test_capitals = (real_rectangle2d){ 108, 121 };
	CHECK(menu_option_label(&label, &bounds) && glowing && offset == -0.5f, "large label off centre");
	list.focused_child = &bar;
	bar.child = &button;
	CHECK(menu_option_label(&label, &bounds) && !glowing && offset == -0.5f, "label moved on losing focus");
	CHECK(!menu_option_label(&button, &bounds), "the footer moved");
	row_height = 24;
	bounds.y0 = 102;
	test_capitals = (real_rectangle2d){ 106, 119 };
	CHECK(menu_option_label(&label, &bounds) && offset == -0.5f, "compact row used the full height");
	list.name = "steam_list";
	row.name = "op_steam_1";
	list.focused_child = &row;
	CHECK(!menu_option_label(&label, &bounds), "a Workshop text field moved");
	return 0;
}
