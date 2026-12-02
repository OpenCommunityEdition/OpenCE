/* A CE pause menu that supplies Halo PC's Change Settings action keeps
its own widgets and layout. Adding the generated Settings button would
obscure that screen and can move authored controls out of their artwork. */
static boolean custom_edition_pause_has_settings(struct tag_block const *screens, long quit_function)
{
	long screen;

	if (!custom_edition_cache_tags_loaded() || mcc_cache_tags_loaded())
		return FALSE;
	for (screen = 0; screen < screens->count; screen++)
	{
		long tag = ((struct tag_reference const *)screens->address)[screen].index;
		struct ui_widget_definition const *definition;
		long child;

		if (tag == NONE)
			continue;
		definition = tag_get(UI_WIDGET_DEFINITION_TAG, tag);
		child = pause_list_child(definition, quit_function);
		if (child != NONE)
		{
			struct ui_widget_child_reference const *children = definition->child_widgets.address;
			struct ui_widget_definition const *list = tag_get(UI_WIDGET_DEFINITION_TAG, children[child].widget_tag.index);

			if (pause_quit_button(list, 137) != NONE)
				return TRUE;
		}
	}
	return FALSE;
}

/* a pause panel's visible edges belong to its bitmap pieces. Its container
can be shorter and wider than the artwork. Rows likewise draw at their own
bounds, including the offset in the list. */
struct pause_extent
{
	long left, top, right, bottom;
};

static boolean pause_child_extent(struct ui_widget_definition const *parent, boolean panel, struct pause_extent *extent)
{
	struct ui_widget_child_reference const *children = parent->child_widgets.address;
	long i;

	if (!parent->child_widgets.count || (panel && parent->child_widgets.count != 3))
		return FALSE;
	for (i = 0; i < parent->child_widgets.count; ++i)
	{
		struct ui_widget_definition const *child;
		long left, top, right, bottom;

		if (children[i].widget_tag.index == NONE)
			return FALSE;
		child = tag_get(UI_WIDGET_DEFINITION_TAG, children[i].widget_tag.index);
		left = children[i].horizontal_offset + child->bounds.x0;
		right = children[i].horizontal_offset + child->bounds.x1;
		top = children[i].vertical_offset + child->bounds.y0;
		bottom = children[i].vertical_offset + child->bounds.y1;
		if (right <= left || bottom <= top)
			return FALSE;
		if (panel && (child->background_bitmap.index == NONE ||
			(i && (left != extent->right || top != extent->top || bottom != extent->bottom))))
		{
			return FALSE;
		}
		extent->left = i ? MIN(extent->left, left) : left;
		extent->right = i ? MAX(extent->right, right) : right;
		extent->top = i ? MIN(extent->top, top) : top;
		extent->bottom = i ? MAX(extent->bottom, bottom) : bottom;
	}
	return TRUE;
}

static boolean custom_edition_pause_center(struct ui_widget_definition *screen, long list_child)
{
	struct ui_widget_child_reference *children = screen->child_widgets.address;
	struct ui_widget_definition const *list = tag_get(UI_WIDGET_DEFINITION_TAG, children[list_child].widget_tag.index);
	struct pause_extent rows, panel;
	long i, box = NONE, key = NONE, key_height = 0, span, x, y;

	if (screen->child_widgets.count > 3 || !pause_child_extent(list, FALSE, &rows))
		return FALSE;
	for (i = 0; i < screen->child_widgets.count; ++i)
	{
		struct ui_widget_definition const *part;
		struct pause_extent pieces;

		if (i == list_child || children[i].widget_tag.index == NONE)
			continue;
		part = tag_get(UI_WIDGET_DEFINITION_TAG, children[i].widget_tag.index);
		if (pause_child_extent(part, TRUE, &pieces))
		{
			if (box != NONE)
				return FALSE;
			box = i;
			panel = pieces;
		}
		else
		{
			if (children[i].vertical_offset <= children[list_child].vertical_offset || key != NONE)
				return FALSE;
			key = i;
			key_height = part->bounds.y1 - part->bounds.y0;
		}
	}
	if (box == NONE)
		return FALSE;
	span = rows.bottom - rows.top + (key == NONE ? 0 : 4 + key_height);
	if (span > panel.bottom - panel.top || rows.right - rows.left > panel.right - panel.left)
		return FALSE;
	x = (screen->bounds.x0 + screen->bounds.x1 - panel.left - panel.right) / 2;
	y = (screen->bounds.y0 + screen->bounds.y1 - panel.top - panel.bottom) / 2;
	if (key != NONE)
	{
		struct ui_widget_definition const *prompt = tag_get(UI_WIDGET_DEFINITION_TAG, children[key].widget_tag.index);

		children[key].horizontal_offset += (short)(x - children[box].horizontal_offset);
		children[key].vertical_offset = (short)(y + (panel.top + panel.bottom + span) / 2 - key_height - prompt->bounds.y0);
	}
	children[box].horizontal_offset = (short)x;
	children[box].vertical_offset = (short)y;
	children[list_child].horizontal_offset = (short)(x + (panel.left + panel.right - rows.left - rows.right) / 2);
	children[list_child].vertical_offset = (short)(y + (panel.top + panel.bottom - span) / 2 - rows.top);
	return TRUE;
}
