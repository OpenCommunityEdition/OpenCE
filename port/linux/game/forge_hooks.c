/*
FORGE_HOOKS.C

Engine, menu, camera, and rendering hooks connecting the local 3D Forge
editor and sidecar map loader to the game loop.
*/

#ifndef HALO_RELEASE
#define HALO_RELEASE
#endif
#include "cseries.h"
#include "bitmaps/bitmap_group.h"
#include "game/game.h"
#include "game/players.h"
#include "camera/director.h"
#include "interface/hud.h"
#include "interface/hud_draw.h"
#include "interface/ui_widget.h"
#include "main/main.h"
#include "main/console.h"
#include "render/render.h"
#include "scenario/scenario.h"
#include "scenario/scenario_definitions.h"
#include "saved games/player_profile.h"
#include "text/draw_string.h"
#include "text/font_group.h"
#include "text/unicode.h"
#include "network_chat.h"
#include "custom_edition_maps.h"
#include "mcc_maps.h"
#include "mcc_package.h"
#include "menu_map_selection.h"
#include "menu_map_vote.h"
#include "network_lobby.h"
#include "../src/p2p.h"
#include <xtl.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "forge_engine.h"
#include "forge_sidecar.h"

#undef fopen
#undef fclose
#undef fread
#undef fseek
#undef malloc
#undef free

#include "game/game_engine.h"
#include "objects/objects.h"
#include "units/units.h"
#include "networking/network_client_manager.h"
#include "networking/network_game_globals.h"
#include "networking/network_game_manager.h"

extern void platform_translate_path(char const *xbox_path, char *out, unsigned long out_size);
extern unsigned long system_milliseconds(void);
extern long hud_get_font_index(void);
extern char const *pc_menu_function_name(long function_index);
extern char const *pc_menu_game_data_input_name(long function_index);
extern void main_menu_switch_to_single_player(void);
extern void game_connection_set(short connection);
extern void dispose_global_network_game_client(void);
extern void dispose_global_network_game_server(void);
extern void network_game_accept_remote_connections(boolean accept);
extern boolean network_game_is_active(void);
extern void player_ui_set_single_player_local_player_controller(short local_player_index, short controller_index);
extern void player_ui_remember_player1_profile(boolean remember);
extern void ui_play_audio_feedback_sound(short index);
extern boolean ui_widget_port_open(void *widget, char const *name, boolean *widget_deleted);
extern void ui_widget_port_go_back(struct widget_instance *widget);
extern short forge_key_state(int vk);
extern short ui_widget_port_multiplayer_maps(char const *const **names, short *last_used);
extern void event_manager_post_button(short controller, short button);

/* the stock menu handlers the Forge menus extend (menu_functions.c) */
struct widget_instance;
struct event_record;
extern boolean pc_menu_event_function_invoke(struct widget_instance *widget, struct event_record *event,
	long function_index, boolean *widget_deleted);
extern void pc_menu_game_data_function_invoke(struct widget_instance *widget, long function);

static unsigned long g_last_forge_frame_ms = 0;
static char g_last_forge_map_name[128] = "";

/* ---------- Widget Instance Layout (matches port/linux/game/menu_functions.c) */

struct forge_widget_instance
{
	long definition_tag_index;
	char const *name;
	short local_player_index;
	short horizontal_offset;
	short vertical_offset;
	short type;
	boolean visible;
	boolean render_regardless_of_controller_index;
	boolean disabled;
	boolean pause_game_time;
	boolean delete_recursion_lock;
	boolean widget_is_error_dialog;
	boolean close_if_local_player_controller_present;
	byte pad17;
	long creation_time;
	unsigned long milliseconds_to_auto_close;
	unsigned long auto_close_fade_time;
	real alpha_modifier;
	struct forge_widget_instance *previous;
	struct forge_widget_instance *next;
	struct forge_widget_instance *parent;
	struct forge_widget_instance *child;
	struct forge_widget_instance *focused_child;
	union
	{
		struct
		{
			wchar_t *text;
			short string_list_index;
		} text_box;
		struct
		{
			short selected_index;
			short last_list_tab_direction;
			void *list_items;
			word number_of_items;
			struct forge_widget_instance *extended_description;
			wchar_t *item_text;
		} list;
	} parameters;
	struct
	{
		short current_frame_index;
		short first_frame_index;
		short last_frame_index;
		short number_of_sprite_frames;
	} animation;
};

static struct forge_widget_instance *fw_descendant(struct forge_widget_instance *w, char const *name, long *nth)
{
	struct forge_widget_instance *c;
	for (c = w ? w->child : NULL; c; c = c->next)
	{
		struct forge_widget_instance *found;
		if (c->name && !strcmp(c->name, name) && (*nth)-- == 0)
			return c;
		found = fw_descendant(c, name, nth);
		if (found)
			return found;
	}
	return NULL;
}

static struct forge_widget_instance *fw_named(struct forge_widget_instance *w, char const *name, long nth)
{
	return w ? fw_descendant(w, name, &nth) : NULL;
}

static void fw_text_set_ascii(struct forge_widget_instance *tb, char const *ascii)
{
	int i;
	if (!tb || !ascii)
		return;
	if (!tb->parameters.text_box.text)
	{
		tb->parameters.text_box.text = (wchar_t *)ui_widget_realloc(NULL, 256 * sizeof(wchar_t), __FILE__, __LINE__);
	}
	if (tb->parameters.text_box.text)
	{
		for (i = 0; ascii[i] && i < 254; i++)
			tb->parameters.text_box.text[i] = (wchar_t)(unsigned char)ascii[i];
		tb->parameters.text_box.text[i] = 0;
	}
}

/* ---------- Forge Edit Maps (User Created / Downloaded) Native Menus */

#define FORGE_MAX_EDIT_MAPS 64

static struct
{
	short tab; /* 0 = USER CREATED, 1 = DOWNLOADED */
	short count;
	short first;
	short chosen;
	int confirm_delete;
	char map_leaves[FORGE_MAX_EDIT_MAPS][64];
	char base_maps[FORGE_MAX_EDIT_MAPS][128]; /* Non-empty for MCC Forge saves stored as custom_maps/<leaf>.txt */
} s_forge_menu;

static int forge_resolve_mcc_sidecar_base_map(char const *level_name, char *out_base_map, size_t out_base_sz, char *out_leaf, size_t out_leaf_sz);

#ifdef HALO_WINDOWS
extern FILE *halo_windows_fopen(char const *filename, char const *mode);
#define forge_platform_fopen halo_windows_fopen
#else
extern FILE *halo_linux_fopen(char const *filename, char const *mode);
#define forge_platform_fopen halo_linux_fopen
#endif

static FILE *forge_open_data_file_rb(char const *rel_path)
{
	FILE *f;
	char d_path[512];

	if (!rel_path || !rel_path[0])
		return NULL;
	f = (FILE *)forge_host_fopen(rel_path, "rb");
	if (f)
		return f;
	if (_strnicmp(rel_path, "d:\\", 3) == 0 || _strnicmp(rel_path, "d:/", 3) == 0)
		return forge_platform_fopen(rel_path, "rb");
	snprintf(d_path, sizeof(d_path), "d:\\%s", rel_path);
	return forge_platform_fopen(d_path, "rb");
}

static int is_forge_created_map_file(char const *map_path, char const *leaf_no_ext, int *out_is_user_created)
{
	FILE *f;
	char txt_path[512];
	int has_forge = 0;
	int user_created = 0;

	(void)map_path;
	if (leaf_no_ext && leaf_no_ext[0] && forge_validate_map_leaf(leaf_no_ext))
	{
		snprintf(txt_path, sizeof(txt_path), "custom_maps/%s.txt", leaf_no_ext);
		f = forge_open_data_file_rb(txt_path);
		if (f)
		{
			char buf[1024];
			size_t n = fread(buf, 1, sizeof(buf) - 1, f);
			buf[n] = 0;
			fclose(f);
			if (strstr(buf, "[OpenCE Forge Map]") != NULL)
				has_forge = 1;
			if (has_forge && strstr(buf, "ForgeSource=UserCreated") != NULL)
				user_created = 1;
		}
	}

	if (out_is_user_created)
		*out_is_user_created = user_created;
	return has_forge;
}

static short find_mp_level_index_for_base_map(
	char const *const *names,
	short total,
	short xbox_cnt,
	short skip_index,
	char const *base_map)
{
	char const *bm_leaf = base_map;
	int prefer_ce = 0;
	short k;

	if (!names || total <= 0 || !base_map || !base_map[0])
		return -1;

	if (_strnicmp(base_map, "custom_maps\\", 12) == 0 || _strnicmp(base_map, "custom_maps/", 12) == 0)
		prefer_ce = 1;

	{
		char const *bs = strrchr(base_map, '\\');
		char const *fs = strrchr(base_map, '/');
		if (bs && (!fs || bs > fs))
			bm_leaf = bs + 1;
		else if (fs)
			bm_leaf = fs + 1;
	}

	for (k = 0; k < total; k++)
	{
		if (k == skip_index || !names[k])
			continue;
		if (_stricmp(names[k], base_map) == 0)
			return k;
	}

	if (!prefer_ce)
	{
		for (k = 0; k < xbox_cnt && k < total; k++)
		{
			char const *nl;
			if (k == skip_index || !names[k])
				continue;
			nl = strrchr(names[k], '\\');
			if (!nl)
				nl = strrchr(names[k], '/');
			nl = nl ? (nl + 1) : names[k];
			if (_stricmp(nl, bm_leaf) == 0)
				return k;
		}
	}

	for (k = 0; k < total; k++)
	{
		char const *nl;
		if (k == skip_index || !names[k])
			continue;
		nl = strrchr(names[k], '\\');
		if (!nl)
			nl = strrchr(names[k], '/');
		nl = nl ? (nl + 1) : names[k];
		if (_stricmp(nl, bm_leaf) == 0)
			return k;
	}

	return -1;
}

static void normalize_sidecar_base_for_main_set_map(char const *sidecar_base, char *out_level_path, size_t out_sz)
{
	char const *const *names = NULL;
	short last_used = 0;
	short total, all_ce, xbox_cnt, idx;

	if (!out_level_path || out_sz == 0)
		return;
	if (!sidecar_base || !sidecar_base[0])
	{
		snprintf(out_level_path, out_sz, "levels\\test\\bloodgulch\\bloodgulch");
		return;
	}
	if (_strnicmp(sidecar_base, "mcc_maps\\", 9) == 0 ||
		_strnicmp(sidecar_base, "mcc_maps/", 9) == 0 ||
		_strnicmp(sidecar_base, "custom_maps\\", 12) == 0 ||
		_strnicmp(sidecar_base, "custom_maps/", 12) == 0 ||
		_strnicmp(sidecar_base, "levels\\", 7) == 0 ||
		_strnicmp(sidecar_base, "levels/", 7) == 0)
	{
		size_t i;
		snprintf(out_level_path, out_sz, "%s", sidecar_base);
		for (i = 0; out_level_path[i]; i++)
		{
			if (out_level_path[i] == '/')
				out_level_path[i] = '\\';
		}
		return;
	}

	total = ui_widget_port_multiplayer_maps(&names, &last_used);
	all_ce = custom_edition_maps_count(FALSE);
	xbox_cnt = (short)(total > all_ce ? (total - all_ce) : 13);
	idx = find_mp_level_index_for_base_map(names, total, xbox_cnt, -1, sidecar_base);
	if (idx >= 0 && names && names[idx])
	{
		snprintf(out_level_path, out_sz, "%s", names[idx]);
		return;
	}

	{
		char check_ce[256];
		FILE *f;
		snprintf(check_ce, sizeof(check_ce), "custom_maps/%s.map", sidecar_base);
		f = forge_open_data_file_rb(check_ce);
		if (f)
		{
			fclose(f);
			snprintf(out_level_path, out_sz, "custom_maps\\%s", sidecar_base);
			return;
		}
	}
	snprintf(out_level_path, out_sz, "levels\\test\\%s\\%s", sidecar_base, sidecar_base);
}

static int forge_resolve_mcc_sidecar_base_map(char const *level_name, char *out_base_map, size_t out_base_sz, char *out_leaf, size_t out_leaf_sz)
{
	char const *leaf = level_name;
	char map_check_path[512];
	char txt_path[512];
	FILE *mf;
	FILE *tf;

	if (!level_name || !level_name[0] ||
		(_strnicmp(level_name, "custom_maps\\", 12) != 0 && _strnicmp(level_name, "custom_maps/", 12) != 0))
		return 0;
	leaf = level_name + 12;
	if (!leaf[0])
		return 0;

	if (out_leaf && out_leaf_sz > 0)
		snprintf(out_leaf, out_leaf_sz, "%s", leaf);

	/* If a standalone custom_maps/<leaf>.map exists on disk, it is not a sidecar-only overlay */
	snprintf(map_check_path, sizeof(map_check_path), "custom_maps/%s.map", leaf);
	mf = forge_open_data_file_rb(map_check_path);
	if (mf)
	{
		fclose(mf);
		return 0;
	}

	snprintf(txt_path, sizeof(txt_path), "custom_maps/%s.txt", leaf);
	tf = forge_open_data_file_rb(txt_path);
	if (!tf)
		return 0;
	{
		char buf[1024];
		size_t n = fread(buf, 1, sizeof(buf) - 1, tf);
		char const *bp;
		buf[n] = 0;
		fclose(tf);
		if (!strstr(buf, "[OpenCE Forge Map]"))
			return 0;
		bp = strstr(buf, "Base Map:");
		if (bp)
		{
			char bm[128];
			size_t bi = 0;
			bp += 9;
			while (*bp == ' ' || *bp == '\t')
				bp++;
			while (*bp && *bp != '\r' && *bp != '\n' && bi + 1 < sizeof(bm))
				bm[bi++] = *bp++;
			bm[bi] = 0;
			if (!bm[0])
				return 0;
			if (out_base_map && out_base_sz > 0)
				snprintf(out_base_map, out_base_sz, "%s", bm);
			if (_strnicmp(bm, "mcc_maps\\", 9) == 0 || _strnicmp(bm, "mcc_maps/", 9) == 0)
				return 1;
			return 2;
		}
	}
	return 0;
}

static void scan_forge_edit_maps(int wanted_tab)
{
	s_forge_menu.tab = (short)wanted_tab;
	s_forge_menu.count = 0;
	s_forge_menu.first = 0;
	s_forge_menu.chosen = 0;

	/* Scan Custom Edition maps discovered by the engine (works regardless of CWD) */
	{
		short total_ce = custom_edition_maps_count(FALSE);
		short i;
		for (i = 0; i < total_ce; i++)
		{
			short disp = custom_edition_maps_display_index_of(FALSE, i);
			char const *lvl = custom_edition_maps_level_name(disp);
			char const *leaf = lvl;
			char full_path[512];
			int is_user = 0;
			int k, already_listed = 0;

			if (!lvl || !lvl[0])
				continue;
			{
				char const *bs = strrchr(lvl, '\\');
				char const *fs = strrchr(lvl, '/');
				if (bs && (!fs || bs > fs))
					leaf = bs + 1;
				else if (fs)
					leaf = fs + 1;
			}
			if (!leaf || !leaf[0])
				continue;

			for (k = 0; k < s_forge_menu.count; k++)
			{
				if (_stricmp(s_forge_menu.map_leaves[k], leaf) == 0)
				{
					already_listed = 1;
					break;
				}
			}
			if (already_listed)
				continue;

			snprintf(full_path, sizeof(full_path), "custom_maps/%s.map", leaf);
			if (is_forge_created_map_file(full_path, leaf, &is_user))
			{
				if ((wanted_tab == 0 && is_user) || (wanted_tab == 1 && !is_user))
				{
					if (s_forge_menu.count < FORGE_MAX_EDIT_MAPS)
					{
						int idx = s_forge_menu.count++;
						char sidecar_base[128];
						snprintf(s_forge_menu.map_leaves[idx], sizeof(s_forge_menu.map_leaves[0]), "%s", leaf);
						s_forge_menu.base_maps[idx][0] = 0;
						if (forge_resolve_mcc_sidecar_base_map(lvl, sidecar_base, sizeof(sidecar_base), NULL, 0))
							snprintf(s_forge_menu.base_maps[idx], sizeof(s_forge_menu.base_maps[0]), "%s", sidecar_base);
					}
				}
			}
		}
	}

	/* Also scan custom_maps\*.txt sidecar files for MCC Forge saves (which have no .map copy in custom_maps\) */
	{
		WIN32_FIND_DATAA fd;
		char pat[512];
		HANDLE h = FindFirstFileA("d:\\custom_maps\\*.txt", &fd);
		if (h == INVALID_HANDLE_VALUE)
		{
			pat[0] = 0;
			platform_translate_path("d:\\custom_maps\\*.txt", pat, sizeof(pat));
			if (pat[0])
				h = FindFirstFileA(pat, &fd);
		}
		if (h == INVALID_HANDLE_VALUE)
			h = FindFirstFileA("custom_maps\\*.txt", &fd);
		if (h != INVALID_HANDLE_VALUE)
		{
			do
			{
				char leaf[64];
				char txt_path[512];
				char base_map[128];
				char *dot;
				FILE *tf;
				int is_user = 0;
				int has_forge = 0;
				int k, already_listed = 0;

				if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
					continue;
				snprintf(leaf, sizeof(leaf), "%s", fd.cFileName);
				dot = strrchr(leaf, '.');
				if (dot)
					*dot = 0;
				if (!leaf[0] || !forge_validate_map_leaf(leaf))
					continue;

				for (k = 0; k < s_forge_menu.count; k++)
				{
					if (_stricmp(s_forge_menu.map_leaves[k], leaf) == 0)
					{
						already_listed = 1;
						break;
					}
				}
				if (already_listed)
					continue;

				base_map[0] = 0;
				snprintf(txt_path, sizeof(txt_path), "custom_maps/%s.txt", leaf);
				tf = forge_open_data_file_rb(txt_path);
				if (tf)
				{
					char buf[1024];
					size_t n = fread(buf, 1, sizeof(buf) - 1, tf);
					char const *bp;
					buf[n] = 0;
					fclose(tf);
					if (strstr(buf, "[OpenCE Forge Map]") != NULL)
						has_forge = 1;
					if (strstr(buf, "ForgeSource=UserCreated") != NULL)
						is_user = 1;
					bp = strstr(buf, "Base Map:");
					if (bp)
					{
						size_t bi = 0;
						bp += 9;
						while (*bp == ' ' || *bp == '\t')
							bp++;
						while (*bp && *bp != '\r' && *bp != '\n' && bi + 1 < sizeof(base_map))
							base_map[bi++] = *bp++;
						base_map[bi] = 0;
					}
				}
				if (has_forge && base_map[0] != 0)
				{
					if ((wanted_tab == 0 && is_user) || (wanted_tab == 1 && !is_user))
					{
						if (s_forge_menu.count < FORGE_MAX_EDIT_MAPS)
						{
							int idx = s_forge_menu.count++;
							snprintf(s_forge_menu.map_leaves[idx], sizeof(s_forge_menu.map_leaves[0]), "%s", leaf);
							snprintf(s_forge_menu.base_maps[idx], sizeof(s_forge_menu.base_maps[0]), "%s", base_map);
						}
					}
				}
			} while (FindNextFileA(h, &fd));
			CloseHandle(h);
		}
	}
}

static void fw_focus_row(struct forge_widget_instance *list, int row);
static void update_forge_edit_maps_widget(struct forge_widget_instance *list);

static void fw_text_copy_wide(wchar_t *out, short out_len, char const *ascii)
{
	short i;

	if (!out || out_len <= 0)
		return;
	if (!ascii)
	{
		out[0] = 0;
		return;
	}
	for (i = 0; ascii[i] && i + 1 < out_len; i++)
		out[i] = (wchar_t)(unsigned char)ascii[i];
	out[i] = 0;
}

static void forge_edit_maps_clamp_scroll(void)
{
	short max_rows = menu_map_selection_rows();
	short max_first;

	if (max_rows <= 0)
		max_rows = 10;
	if (s_forge_menu.count <= 0)
	{
		s_forge_menu.first = 0;
		s_forge_menu.chosen = 0;
		return;
	}
	if (s_forge_menu.chosen >= s_forge_menu.count)
		s_forge_menu.chosen = (short)(s_forge_menu.count - 1);
	if (s_forge_menu.chosen < 0)
		s_forge_menu.chosen = 0;
	if (s_forge_menu.chosen < s_forge_menu.first)
		s_forge_menu.first = s_forge_menu.chosen;
	if (s_forge_menu.chosen >= s_forge_menu.first + max_rows)
		s_forge_menu.first = (short)(s_forge_menu.chosen - max_rows + 1);
	max_first = (short)(s_forge_menu.count > max_rows ? s_forge_menu.count - max_rows : 0);
	if (s_forge_menu.first > max_first)
		s_forge_menu.first = max_first;
	if (s_forge_menu.first < 0)
		s_forge_menu.first = 0;
}

static void forge_edit_maps_focus_bar(struct forge_widget_instance *list)
{
	struct forge_widget_instance *bar = fw_named(list, "forge_browser_button_bar", 0);

	if (bar && list)
	{
		list->focused_child = bar;
		list->parameters.list.selected_index = 11;
	}
}

/* port: Forge Edit Maps callbacks consumed by menu_functions.c / menu_map_selection.c */
short forge_edit_maps_tab(void)
{
	return s_forge_menu.tab;
}

void forge_edit_maps_select_state(short **first, short **chosen, short *count)
{
	*first = &s_forge_menu.first;
	*chosen = &s_forge_menu.chosen;
	*count = s_forge_menu.count;
}

void forge_edit_maps_on_selection_changed(void)
{
	s_forge_menu.confirm_delete = 0;
}

boolean forge_edit_maps_confirming_delete(void)
{
	return s_forge_menu.confirm_delete != 0;
}

boolean forge_edit_maps_change_tab(struct widget_instance *list, short tab)
{
	short next;
	struct forge_widget_instance *lw = (struct forge_widget_instance *)list;

	if (tab < 0 || tab >= 2)
		next = (short)((s_forge_menu.tab + 1) & 1);
	else
		next = tab;
	if (next == s_forge_menu.tab)
		return TRUE;
	s_forge_menu.confirm_delete = 0;
	scan_forge_edit_maps(next);
	s_forge_menu.first = 0;
	s_forge_menu.chosen = 0;
	if (s_forge_menu.count > 0)
		fw_focus_row(lw, 1);
	else
		forge_edit_maps_focus_bar(lw);
	update_forge_edit_maps_widget(lw);
	ui_play_audio_feedback_sound(0);
	return TRUE;
}

void forge_edit_maps_entry_visual(short entry, short *picture, short *format)
{
	char base_path[128];
	char ce_leaf[128];
	short disp;

	*picture = NONE;
	*format = P2P_MAP_XBOX;
	if (entry < 0 || entry >= s_forge_menu.count)
		return;
	if (s_forge_menu.base_maps[entry][0] != 0)
		normalize_sidecar_base_for_main_set_map(s_forge_menu.base_maps[entry], base_path, sizeof(base_path));
	else
		snprintf(base_path, sizeof(base_path), "custom_maps\\%s", s_forge_menu.map_leaves[entry]);
	*format = (short)network_lobby_map_format(base_path);
	snprintf(ce_leaf, sizeof(ce_leaf), "custom_maps\\%s", s_forge_menu.map_leaves[entry]);
	disp = custom_edition_maps_display_index(ce_leaf);
	if (disp == NONE)
		disp = menu_map_display_index(base_path);
	*picture = disp;
}

void forge_edit_maps_entry_description(short entry, wchar_t *out, short out_len)
{
	char const *leaf;
	char forge_meta[192];
	char info[512];
	char const *hint;

	if (!out || out_len <= 0)
		return;
	if (entry < 0 || entry >= s_forge_menu.count)
	{
		fw_text_copy_wide(
			out,
			out_len,
			s_forge_menu.tab == 0
				? "No user created Forge maps yet.\r\n\r\nSave a map in Forge Single Player to edit it here."
				: "No downloaded Forge maps found.");
		return;
	}
	leaf = s_forge_menu.map_leaves[entry];
	hint = (s_forge_menu.confirm_delete && entry == s_forge_menu.chosen)
		? "Press DELETE again to remove .txt save (keeps .map).\r\nPress BACK to cancel."
		: "Press OPEN to edit, or DELETE to remove .txt save.";
	if (custom_edition_map_format_forge_summary("custom_maps\\", leaf, forge_meta, sizeof(forge_meta)) ||
		custom_edition_map_format_forge_summary("OpenCE Forge\\maps\\", leaf, forge_meta, sizeof(forge_meta)))
	{
		snprintf(info, sizeof(info), "%s\r\n%s\r\n\r\n%s",
			s_forge_menu.tab == 0 ? "User Created Map" : "Downloaded Map",
			forge_meta,
			hint);
	}
	else
	{
		char const *base_label = s_forge_menu.base_maps[entry][0] ? s_forge_menu.base_maps[entry] : leaf;
		snprintf(info, sizeof(info), "%s\r\nBase Map: %.48s\r\n\r\n%s",
			s_forge_menu.tab == 0 ? "User Created Map" : "Downloaded Map",
			base_label,
			hint);
	}
	fw_text_copy_wide(out, out_len, info);
}

static int forge_delete_sidecar_leaf(char const *leaf)
{
	static char const *const s_sidecar_exts[3] = { ".txt", ".txt.prev", ".txt.tmp" };
	char rel_path[256];
	char d_path[256];
	char host_path[512];
	int i;

	if (!leaf || !leaf[0] || !forge_validate_map_leaf(leaf))
		return 0;

	/* Remove only .txt sidecar files; preserve original base/custom .map and .bmp thumbnail. */
	for (i = 0; i < 3; i++)
	{
		snprintf(rel_path, sizeof(rel_path), "custom_maps/%s%s", leaf, s_sidecar_exts[i]);
		forge_host_remove(rel_path);
		remove(rel_path);
		snprintf(d_path, sizeof(d_path), "d:\\custom_maps\\%s%s", leaf, s_sidecar_exts[i]);
		host_path[0] = 0;
		platform_translate_path(d_path, host_path, sizeof(host_path));
		if (host_path[0])
			remove(host_path);

		snprintf(rel_path, sizeof(rel_path), "OpenCE Forge/maps/%s%s", leaf, s_sidecar_exts[i]);
		forge_host_remove(rel_path);
		remove(rel_path);
	}
	return 1;
}

static void forge_delete_saved_edit_map(int map_idx)
{
	if (map_idx < 0 || map_idx >= s_forge_menu.count)
		return;
	forge_delete_sidecar_leaf(s_forge_menu.map_leaves[map_idx]);
}

static void update_forge_edit_maps_widget(struct forge_widget_instance *list)
{
	struct forge_widget_instance *child;
	struct forge_widget_instance *bar;
	struct forge_widget_instance *del_btn;
	struct forge_widget_instance *open_btn;
	int max_rows = menu_map_selection_rows();
	int row_idx = 0;

	if (!list)
		return;
	forge_edit_maps_clamp_scroll();

	for (child = list->child; child; child = child->next, row_idx++)
	{
		int item_slot;
		if (row_idx == 0)
		{
			child->visible = FALSE;
			continue;
		}
		if (!child->name || strncmp(child->name, "list_item_", 10) != 0)
			break;
		item_slot = s_forge_menu.first + (row_idx - 1);
		if (s_forge_menu.count > 0 && row_idx <= max_rows && item_slot < s_forge_menu.count)
		{
			child->visible = TRUE;
			fw_text_set_ascii(fw_named(child, "list_item_text", 0), s_forge_menu.map_leaves[item_slot]);
			if (child == list->focused_child && item_slot != s_forge_menu.chosen)
			{
				s_forge_menu.chosen = (short)item_slot;
				s_forge_menu.confirm_delete = 0;
			}
		}
		else
		{
			child->visible = FALSE;
		}
	}

	bar = fw_named(list, "forge_browser_button_bar", 0);
	if (bar)
	{
		del_btn = fw_named(bar, "forge_button_delete", 0);
		open_btn = fw_named(bar, "forge_button_open", 0);
		if (del_btn)
		{
			del_btn->disabled = (s_forge_menu.count == 0) ? TRUE : FALSE;
			fw_text_set_ascii(del_btn, s_forge_menu.confirm_delete ? "CONFIRM DEL" : "DELETE");
		}
		if (open_btn)
		{
			open_btn->disabled = (s_forge_menu.count == 0) ? TRUE : FALSE;
			fw_text_set_ascii(open_btn, "OPEN");
		}
	}
}

static void fw_focus_row(struct forge_widget_instance *list, int row)
{
	struct forge_widget_instance *child = list ? list->child : NULL;
	int idx;
	for (idx = 0; child && child->next && idx < row; idx++)
		child = child->next;
	if (row < 0)
	{
		while (child && child->next)
			child = child->next;
	}
	if (child && list)
	{
		list->focused_child = child;
		list->parameters.list.selected_index = (short)(row < 0 ? 0 : row);
	}
}

static boolean forge_controls_menu_event(
	struct forge_widget_instance *widget,
	void *event_ptr,
	char const *fn_name,
	long function_index,
	boolean *widget_deleted,
	boolean *result);

/* (the stock handler of the event a Forge handler is extending runs once,
without coming back through forge_menu_event: menu_functions.c calls that
first) */
static long s_stock_menu_function = NONE;
static long s_stock_game_data_function = NONE;

static boolean forge_stock_menu_event(
	void *widget,
	void *event,
	long function_index,
	boolean *widget_deleted)
{
	long previous = s_stock_menu_function;
	boolean result;

	s_stock_menu_function = function_index;
	result = pc_menu_event_function_invoke(
		(struct widget_instance *)widget,
		(struct event_record *)event,
		function_index,
		widget_deleted);
	s_stock_menu_function = previous;
	return result;
}

static void forge_stock_game_data(void *widget, long function)
{
	long previous = s_stock_game_data_function;

	s_stock_game_data_function = function;
	pc_menu_game_data_function_invoke((struct widget_instance *)widget, function);
	s_stock_game_data_function = previous;
}

/* (menu_functions.c, before the stock handlers): whether a Forge handler took
the event, and what it gave back */
boolean forge_menu_event(
	struct widget_instance *widget_ptr,
	struct event_record *event_ptr,
	long function_index,
	boolean *widget_deleted,
	boolean *result)
{
	struct forge_widget_instance *widget = (struct forge_widget_instance *)widget_ptr;
	char const *fn_name;
	char const *w_name = (widget && widget->name) ? widget->name : "";
	char const *p_name = (widget && widget->parent && widget->parent->name) ? widget->parent->name : "";

	if (function_index == s_stock_menu_function)
		return FALSE;
	fn_name = pc_menu_function_name(function_index);

	/* Scope Forge session strictly to Multiplayer -> Forge flows */
	if ((fn_name && strcmp(fn_name, "gamemode select forge") == 0) ||
		strncmp(w_name, "forge_", 6) == 0 ||
		strncmp(p_name, "forge_", 6) == 0)
	{
		g_forge_session_enabled = 1;
		forge_runtime_init();
	}
	else if (fn_name &&
		(strcmp(fn_name, "gamemode select standard") == 0 ||
		 strcmp(fn_name, "new campaign decision") == 0 ||
		 strcmp(fn_name, "campaign menu init") == 0 ||
		 strcmp(fn_name, "port coop begin") == 0 ||
		 /* (the menu tag's own spelling) */
		 strcmp(fn_name, "main menu intialize") == 0))
	{
		g_forge_session_enabled = 0;
	}

	/* Forge -> Edit Maps screen initialization, direct open, 2-step delete & back */
	if (fn_name && strcmp(fn_name, "load game menu init") == 0 &&
		strcmp(w_name, "forge_edit_maps_list") == 0)
	{
		g_forge_session_enabled = 1;
		s_forge_menu.confirm_delete = 0;
		dispose_global_network_game_client();
		dispose_global_network_game_server();
		network_game_accept_remote_connections(FALSE);
		custom_edition_maps_look_again();
		scan_forge_edit_maps(0);
		if (s_forge_menu.count > 0)
			fw_focus_row(widget, 1);
		else
			forge_edit_maps_focus_bar(widget);
		update_forge_edit_maps_widget(widget);
		*result = TRUE;
		return TRUE;
	}
	if (fn_name && strcmp(fn_name, "load game menu activated") == 0 &&
		(strcmp(w_name, "forge_edit_maps_list") == 0 ||
		 (widget && widget->parent && widget->parent->name && strcmp(widget->parent->name, "forge_edit_maps_list") == 0)))
	{
		struct forge_widget_instance *lw = (strcmp(w_name, "forge_edit_maps_list") == 0) ? widget : widget->parent;
		update_forge_edit_maps_widget(lw);
		if (s_forge_menu.count > 0 && s_forge_menu.chosen >= 0 && s_forge_menu.chosen < s_forge_menu.count)
		{
			char level_path[128];
			s_forge_menu.confirm_delete = 0;
			g_forge_session_enabled = 1;
			dispose_global_network_game_client();
			dispose_global_network_game_server();
			network_game_accept_remote_connections(FALSE);
			custom_edition_maps_look_again();
			if (s_forge_menu.base_maps[s_forge_menu.chosen][0] != 0)
			{
				forge_set_pending_sidecar_leaf(s_forge_menu.map_leaves[s_forge_menu.chosen]);
				normalize_sidecar_base_for_main_set_map(
					s_forge_menu.base_maps[s_forge_menu.chosen],
					level_path,
					sizeof(level_path));
			}
			else
			{
				forge_set_pending_sidecar_leaf(NULL);
				snprintf(level_path, sizeof(level_path), "custom_maps\\%s", s_forge_menu.map_leaves[s_forge_menu.chosen]);
			}
			player_ui_set_single_player_local_player_controller(0, 0);
			main_set_map_name(level_path);
			main_set_difficulty(1);
			game_connection_set(0);
			main_menu_switch_to_single_player();
			player_ui_remember_player1_profile(TRUE);
			ui_play_audio_feedback_sound(2);
			*result = TRUE;
			return TRUE;
		}
		ui_play_audio_feedback_sound(4);
		*result = FALSE;
		return TRUE;
	}
	if (fn_name && strcmp(fn_name, "load game menu delete request") == 0 &&
		(strcmp(w_name, "forge_edit_maps_list") == 0 ||
		 (widget && widget->parent && widget->parent->name && strcmp(widget->parent->name, "forge_edit_maps_list") == 0)))
	{
		struct forge_widget_instance *lw = (strcmp(w_name, "forge_edit_maps_list") == 0) ? widget : widget->parent;
		update_forge_edit_maps_widget(lw);
		if (s_forge_menu.count <= 0 || s_forge_menu.chosen < 0 || s_forge_menu.chosen >= s_forge_menu.count)
		{
			ui_play_audio_feedback_sound(4);
			*result = FALSE;
			return TRUE;
		}
		if (!s_forge_menu.confirm_delete)
		{
			s_forge_menu.confirm_delete = 1;
			ui_play_audio_feedback_sound(2);
			update_forge_edit_maps_widget(lw);
			*result = TRUE;
			return TRUE;
		}
		{
			short prev_chosen = s_forge_menu.chosen;
			forge_delete_saved_edit_map(s_forge_menu.chosen);
			s_forge_menu.confirm_delete = 0;
			custom_edition_maps_look_again();
			scan_forge_edit_maps(s_forge_menu.tab);
			s_forge_menu.chosen = (s_forge_menu.count > 0)
				? (prev_chosen < s_forge_menu.count ? prev_chosen : (short)(s_forge_menu.count - 1))
				: 0;
			forge_edit_maps_clamp_scroll();
			if (s_forge_menu.count > 0)
				fw_focus_row(lw, 1 + s_forge_menu.chosen - s_forge_menu.first);
			else
				forge_edit_maps_focus_bar(lw);
			update_forge_edit_maps_widget(lw);
			ui_play_audio_feedback_sound(2);
			*result = TRUE;
			return TRUE;
		}
	}
	if (fn_name && strcmp(fn_name, "port map list back") == 0 &&
		(strcmp(w_name, "forge_edit_maps_screen") == 0 || strcmp(w_name, "forge_edit_maps_list") == 0))
	{
		ui_play_audio_feedback_sound(3);
		if (s_forge_menu.confirm_delete)
		{
			struct forge_widget_instance *lw = strcmp(w_name, "forge_edit_maps_list") == 0
				? widget
				: fw_named(widget, "forge_edit_maps_list", 0);
			s_forge_menu.confirm_delete = 0;
			if (lw)
				update_forge_edit_maps_widget(lw);
			*result = TRUE;
			return TRUE;
		}
		ui_widget_port_go_back(widget_ptr);
		*widget_deleted = TRUE;
		*result = TRUE;
		return TRUE;
	}

	/* Local Forge map browser (works with the Original, Filmstrip and Xbox layouts) */
	if (g_forge_session_enabled && fn_name && strcmp(fn_name, "mp level list initialize") == 0)
	{
		dispose_global_network_game_client();
		dispose_global_network_game_server();
		network_game_accept_remote_connections(FALSE);
		return FALSE;
	}
	if (g_forge_session_enabled && fn_name && strcmp(fn_name, "mp level select") == 0)
	{
		boolean res = forge_stock_menu_event(widget_ptr, event_ptr, function_index, widget_deleted);
		if (res)
		{
			char const *sel_leaf = forge_sidecar_get_selected_leaf();
			char leaf_copy[64];
			char const *cur = main_get_multiplayer_map_name();
			char cur_map_copy[128];

			snprintf(leaf_copy, sizeof(leaf_copy), "%s", sel_leaf ? sel_leaf : "");
			forge_sidecar_clear_selection();
			forge_set_pending_sidecar_leaf(leaf_copy[0] ? leaf_copy : NULL);

			snprintf(cur_map_copy, sizeof(cur_map_copy), "%s", (cur && cur[0]) ? cur : "levels\\test\\bloodgulch\\bloodgulch");
			dispose_global_network_game_client();
			dispose_global_network_game_server();
			network_game_accept_remote_connections(FALSE);
			player_ui_set_single_player_local_player_controller(0, 0);
			main_set_map_name(cur_map_copy);
			main_set_difficulty(1);
			game_connection_set(0);
			main_menu_switch_to_single_player();
			player_ui_remember_player1_profile(TRUE);
			ui_play_audio_feedback_sound(2);
			*result = FALSE; /* Start local Forge session without opening gametype select */
			return TRUE;
		}
		*result = res;
		return TRUE;
	}

	/* Settings -> Controls Setup ("FORGE" and "FORGE PAD" tabs) */
	if (fn_name &&
		(strcmp(fn_name, "controls screen init") == 0 ||
		 strcmp(fn_name, "controls screen defaults") == 0 ||
		 strcmp(fn_name, "controls screen change set") == 0 ||
		 strcmp(fn_name, "controls binding slot") == 0 ||
		 strcmp(fn_name, "controls begin binding") == 0))
	{
		if (forge_controls_menu_event(widget, event_ptr, fn_name, function_index, widget_deleted, result))
			return TRUE;
	}

	return FALSE;
}

/* ---------- Settings -> Controls Setup ("FORGE" & "FORGE PAD" Tabs) Implementation */

static struct
{
	int initialized;
	int32_t pending_vk[FORGE_BIND_COUNT];
	int32_t pending_gp[FORGE_BIND_COUNT];
	float pending_look_sens;
	float pending_fly_speed;
	int pending_hold_to_delete;
	int pending_held_facing;
	float pending_grab_min;
	float pending_grab_max;
	int slot; /* 0 = Keyboard/Mouse, 1 = Controller */
	int capturing_action; /* -1 when idle, 0..FORGE_BIND_COUNT-1 when waiting for input */
	int capturing_slot;
	unsigned long capture_start_ms;
	int prev_vk_down[256];
	int prev_gp_down[FORGE_GP_COUNT];
} s_forge_controls_ui = { 0, { 0 }, { 0 }, 1.0f, 1.0f, 0, 0, 1.5f, 25.0f, 0, -1, 0, 0, { 0 }, { 0 } };

static char const *const s_forge_bind_labels[FORGE_BIND_COUNT] = {
	"FORGE / SPARTAN",
	"OBJECT PALETTE",
	"3RD-PERSON VIEW",
	"QUICK SAVE MAP",
	"ROTATE ITEM",
	"SNAP TO FLOOR",
	"SNAP TO SURFACE",
	"ROTATION SNAP",
	"OBJECT OPTIONS",
	"DELETE OBJECT",
	"COPY OBJECT"
};

static struct forge_widget_instance *fw_screen_of(struct forge_widget_instance *w)
{
	while (w && w->parent)
		w = w->parent;
	return w;
}

static struct forge_widget_instance *fw_control_row(struct forge_widget_instance *w)
{
	for (; w; w = w->parent)
	{
		if (w->name && strncmp(w->name, "op_command_", 11) == 0)
			return w;
	}
	return NULL;
}

static int fw_controls_group(struct forge_widget_instance *w)
{
	struct forge_widget_instance *sp = fw_named(fw_screen_of(w), "group_spinner", 0);
	return sp ? (int)sp->parameters.list.selected_index : 0;
}

static void forge_controls_ui_ensure_loaded(void)
{
	int i;
	if (g_forge.bind_vk[0] == 0 && g_forge.bind_gp[0] == 0)
	{
		forge_controls_init_defaults();
		forge_controls_load();
	}
	if (!s_forge_controls_ui.initialized)
	{
		for (i = 0; i < FORGE_BIND_COUNT; i++)
		{
			s_forge_controls_ui.pending_vk[i] = g_forge.bind_vk[i];
			s_forge_controls_ui.pending_gp[i] = g_forge.bind_gp[i];
		}
		s_forge_controls_ui.pending_look_sens = (g_forge.controller_look_sens >= 0.25f) ? g_forge.controller_look_sens : 1.0f;
		s_forge_controls_ui.pending_fly_speed = (g_forge.controller_fly_speed >= 0.25f) ? g_forge.controller_fly_speed : 1.0f;
		s_forge_controls_ui.pending_hold_to_delete = g_forge.hold_to_delete_enabled ? 1 : 0;
		s_forge_controls_ui.pending_held_facing = g_forge.held_facing_mode ? 1 : 0;
		s_forge_controls_ui.pending_grab_min = (g_forge.grab_min_distance >= 0.5f && g_forge.grab_min_distance <= 8.0f) ? g_forge.grab_min_distance : 1.5f;
		s_forge_controls_ui.pending_grab_max = (g_forge.grab_max_distance >= 6.0f && g_forge.grab_max_distance <= 60.0f) ? g_forge.grab_max_distance : 25.0f;
		s_forge_controls_ui.capturing_action = -1;
		s_forge_controls_ui.initialized = 1;
	}
}

static void forge_controls_snapshot_input(void)
{
	int vk, gp;
	float lx, ly, rx, ry, lt, rt;
	forge_poll_controller_state(&lx, &ly, &rx, &ry, &lt, &rt);
	for (vk = 1; vk < 255; vk++)
		s_forge_controls_ui.prev_vk_down[vk] = (GetAsyncKeyState(vk) & 0x8000) != 0;
	for (gp = 1; gp < FORGE_GP_COUNT; gp++)
		s_forge_controls_ui.prev_gp_down[gp] = forge_gp_button_down(gp);
}

static boolean forge_controls_menu_event(
	struct forge_widget_instance *widget,
	void *event_ptr,
	char const *fn_name,
	long function_index,
	boolean *widget_deleted,
	boolean *result)
{
	int group = fw_controls_group(widget);
	int i;

	*result = TRUE;

	if (strcmp(fn_name, "controls screen init") == 0)
	{
		s_forge_controls_ui.initialized = 0;
		forge_controls_ui_ensure_loaded();
		forge_stock_menu_event(widget, event_ptr, function_index, widget_deleted);
		return TRUE;
	}
	if (strcmp(fn_name, "controls screen defaults") == 0)
	{
		forge_controls_ui_ensure_loaded();
		if (group == 4 || group == 5)
		{
			int32_t saved_vk[FORGE_BIND_COUNT];
			int32_t saved_gp[FORGE_BIND_COUNT];
			float saved_ls = g_forge.controller_look_sens;
			float saved_fs = g_forge.controller_fly_speed;
			int saved_hd = g_forge.hold_to_delete_enabled;
			int saved_hf = g_forge.held_facing_mode;
			float saved_gmin = g_forge.grab_min_distance;
			float saved_gmax = g_forge.grab_max_distance;
			float saved_gdef = g_forge.grab_default_distance;
			for (i = 0; i < FORGE_BIND_COUNT; i++)
			{
				saved_vk[i] = g_forge.bind_vk[i];
				saved_gp[i] = g_forge.bind_gp[i];
			}
			forge_controls_init_defaults();
			for (i = 0; i < FORGE_BIND_COUNT; i++)
			{
				s_forge_controls_ui.pending_vk[i] = g_forge.bind_vk[i];
				s_forge_controls_ui.pending_gp[i] = g_forge.bind_gp[i];
				g_forge.bind_vk[i] = saved_vk[i];
				g_forge.bind_gp[i] = saved_gp[i];
			}
			s_forge_controls_ui.pending_look_sens = 1.0f;
			s_forge_controls_ui.pending_fly_speed = 1.0f;
			s_forge_controls_ui.pending_hold_to_delete = 0;
			s_forge_controls_ui.pending_held_facing = 0;
			s_forge_controls_ui.pending_grab_min = 1.5f;
			s_forge_controls_ui.pending_grab_max = 25.0f;
			g_forge.controller_look_sens = saved_ls;
			g_forge.controller_fly_speed = saved_fs;
			g_forge.hold_to_delete_enabled = saved_hd;
			g_forge.held_facing_mode = saved_hf;
			g_forge.grab_min_distance = saved_gmin;
			g_forge.grab_max_distance = saved_gmax;
			g_forge.grab_default_distance = saved_gdef;
			s_forge_controls_ui.capturing_action = -1;
			return TRUE;
		}
		*result = forge_stock_menu_event(widget, event_ptr, function_index, widget_deleted);
		return TRUE;
	}
	if (strcmp(fn_name, "controls screen change set") == 0)
	{
		forge_controls_ui_ensure_loaded();
		for (i = 0; i < FORGE_BIND_COUNT; i++)
		{
			g_forge.bind_vk[i] = s_forge_controls_ui.pending_vk[i];
			g_forge.bind_gp[i] = s_forge_controls_ui.pending_gp[i];
		}
		g_forge.controller_look_sens = s_forge_controls_ui.pending_look_sens;
		g_forge.controller_fly_speed = s_forge_controls_ui.pending_fly_speed;
		g_forge.hold_to_delete_enabled = s_forge_controls_ui.pending_hold_to_delete;
		g_forge.held_facing_mode = s_forge_controls_ui.pending_held_facing;
		g_forge.grab_min_distance = s_forge_controls_ui.pending_grab_min;
		g_forge.grab_max_distance = s_forge_controls_ui.pending_grab_max;
		if (g_forge.grab_default_distance < g_forge.grab_min_distance)
			g_forge.grab_default_distance = g_forge.grab_min_distance;
		if (g_forge.grab_default_distance > g_forge.grab_max_distance)
			g_forge.grab_default_distance = g_forge.grab_max_distance;
		forge_controls_save();
		*result = forge_stock_menu_event(widget, event_ptr, function_index, widget_deleted);
		return TRUE;
	}
	if (strcmp(fn_name, "controls binding slot") == 0)
	{
		forge_controls_ui_ensure_loaded();
		if (group == 4)
		{
			s_forge_controls_ui.slot = !s_forge_controls_ui.slot;
			forge_stock_menu_event(widget, event_ptr, function_index, widget_deleted);
			return TRUE;
		}
		if (group == 5)
		{
			struct forge_widget_instance *row = fw_control_row(widget);
			int row_idx = row ? (atoi(row->name + 11) - 1) : -1;
			int dir = 1;
			if ((GetAsyncKeyState(VK_LEFT) & 0x8000) || (GetAsyncKeyState('A') & 0x8000) || forge_gp_button_down(FORGE_GP_DPAD_LEFT))
			{
				dir = -1;
			}
			else if (event_ptr)
			{
				short const *ev_s = (short const *)event_ptr;
				if ((ev_s[0] == 2 && ev_s[2] == 14) || (ev_s[0] == 0 && ev_s[2] < 0))
					dir = -1;
			}
			if (row_idx == 0)
			{
				s_forge_controls_ui.pending_look_sens += (float)dir * 0.25f;
				if (s_forge_controls_ui.pending_look_sens < 0.25f) s_forge_controls_ui.pending_look_sens = 0.25f;
				if (s_forge_controls_ui.pending_look_sens > 2.50f) s_forge_controls_ui.pending_look_sens = 2.50f;
				return TRUE;
			}
			if (row_idx == 1)
			{
				s_forge_controls_ui.pending_fly_speed += (float)dir * 0.25f;
				if (s_forge_controls_ui.pending_fly_speed < 0.25f) s_forge_controls_ui.pending_fly_speed = 0.25f;
				if (s_forge_controls_ui.pending_fly_speed > 2.50f) s_forge_controls_ui.pending_fly_speed = 2.50f;
				return TRUE;
			}
			if (row_idx == 2)
			{
				s_forge_controls_ui.pending_hold_to_delete = !s_forge_controls_ui.pending_hold_to_delete;
				return TRUE;
			}
			if (row_idx == 3)
			{
				s_forge_controls_ui.pending_held_facing = !s_forge_controls_ui.pending_held_facing;
				return TRUE;
			}
			if (row_idx == 4)
			{
				s_forge_controls_ui.pending_grab_min += (float)dir * 0.5f;
				if (s_forge_controls_ui.pending_grab_min < 0.5f) s_forge_controls_ui.pending_grab_min = 0.5f;
				if (s_forge_controls_ui.pending_grab_min > 8.0f) s_forge_controls_ui.pending_grab_min = 8.0f;
				if (s_forge_controls_ui.pending_grab_min > s_forge_controls_ui.pending_grab_max - 1.0f)
					s_forge_controls_ui.pending_grab_min = s_forge_controls_ui.pending_grab_max - 1.0f;
				return TRUE;
			}
			if (row_idx == 5)
			{
				s_forge_controls_ui.pending_grab_max += (float)dir * 2.5f;
				if (s_forge_controls_ui.pending_grab_max < 6.0f) s_forge_controls_ui.pending_grab_max = 6.0f;
				if (s_forge_controls_ui.pending_grab_max > 60.0f) s_forge_controls_ui.pending_grab_max = 60.0f;
				if (s_forge_controls_ui.pending_grab_max < s_forge_controls_ui.pending_grab_min + 1.0f)
					s_forge_controls_ui.pending_grab_max = s_forge_controls_ui.pending_grab_min + 1.0f;
				return TRUE;
			}
			s_forge_controls_ui.slot = 1;
			return TRUE;
		}
		s_forge_controls_ui.slot = !s_forge_controls_ui.slot;
		*result = forge_stock_menu_event(widget, event_ptr, function_index, widget_deleted);
		return TRUE;
	}
	if (strcmp(fn_name, "controls begin binding") == 0)
	{
		forge_controls_ui_ensure_loaded();
		if (group == 4)
		{
			struct forge_widget_instance *row = fw_control_row(widget);
			int row_idx = row ? (atoi(row->name + 11) - 1) : -1;
			if (row_idx >= 0 && row_idx < FORGE_BIND_COUNT)
			{
				s_forge_controls_ui.capturing_action = row_idx;
				s_forge_controls_ui.capturing_slot = s_forge_controls_ui.slot;
				s_forge_controls_ui.capture_start_ms = system_milliseconds();
				forge_controls_snapshot_input();
				return TRUE;
			}
		}
		else if (group == 5)
		{
			struct forge_widget_instance *row = fw_control_row(widget);
			int row_idx = row ? (atoi(row->name + 11) - 1) : -1;
			if (row_idx == 0)
			{
				s_forge_controls_ui.pending_look_sens += 0.25f;
				if (s_forge_controls_ui.pending_look_sens > 2.50f)
					s_forge_controls_ui.pending_look_sens = 0.25f;
				return TRUE;
			}
			if (row_idx == 1)
			{
				s_forge_controls_ui.pending_fly_speed += 0.25f;
				if (s_forge_controls_ui.pending_fly_speed > 2.50f)
					s_forge_controls_ui.pending_fly_speed = 0.25f;
				return TRUE;
			}
			if (row_idx == 2)
			{
				s_forge_controls_ui.pending_hold_to_delete = !s_forge_controls_ui.pending_hold_to_delete;
				return TRUE;
			}
			if (row_idx == 3)
			{
				s_forge_controls_ui.pending_held_facing = !s_forge_controls_ui.pending_held_facing;
				return TRUE;
			}
			if (row_idx == 4)
			{
				s_forge_controls_ui.pending_grab_min += 0.5f;
				if (s_forge_controls_ui.pending_grab_min > 8.0f || s_forge_controls_ui.pending_grab_min > s_forge_controls_ui.pending_grab_max - 1.0f)
					s_forge_controls_ui.pending_grab_min = 0.5f;
				return TRUE;
			}
			if (row_idx == 5)
			{
				s_forge_controls_ui.pending_grab_max += 2.5f;
				if (s_forge_controls_ui.pending_grab_max > 60.0f)
					s_forge_controls_ui.pending_grab_max = (s_forge_controls_ui.pending_grab_min + 1.0f > 6.0f) ? (s_forge_controls_ui.pending_grab_min + 1.0f) : 6.0f;
				return TRUE;
			}
		}
		*result = forge_stock_menu_event(widget, event_ptr, function_index, widget_deleted);
		return TRUE;
	}
	return FALSE;
}

static void forge_controls_menu_update(struct forge_widget_instance *list)
{
	int group = fw_controls_group(list);
	struct forge_widget_instance *row;
	struct forge_widget_instance *focused_row = fw_control_row(list ? list->focused_child : NULL);
	float lx, ly, rx, ry, lt, rt;

	forge_controls_ui_ensure_loaded();

	if (group < 4)
	{
		s_forge_controls_ui.capturing_action = -1;
		for (row = list ? list->child : NULL; row; row = row->next)
		{
			if (row->name && strncmp(row->name, "op_command_", 11) == 0)
			{
				int idx = atoi(row->name + 11) - 1;
				if (idx >= 0 && idx < 7)
				{
					row->vertical_offset = (short)(103 + idx * 30);
				}
				else if (idx >= 7)
				{
					row->visible = FALSE;
					if (list->focused_child == row)
					{
						list->focused_child = list->child;
						list->parameters.list.selected_index = 0;
					}
				}
			}
		}
		return;
	}

	forge_poll_controller_state(&lx, &ly, &rx, &ry, &lt, &rt);

	/* Poll for new Keyboard/Mouse or Controller button press when capturing */
	if (s_forge_controls_ui.capturing_action >= 0 && s_forge_controls_ui.capturing_action < FORGE_BIND_COUNT)
	{
		unsigned long now_ms = system_milliseconds();
		int act = s_forge_controls_ui.capturing_action;
		int vk, gp;

		if (now_ms - s_forge_controls_ui.capture_start_ms >= 120)
		{
			int esc_down = (GetAsyncKeyState(VK_ESCAPE) & 0x8000) != 0;
			int del_down = ((GetAsyncKeyState(VK_DELETE) & 0x8000) || (GetAsyncKeyState(VK_BACK) & 0x8000)) != 0;

			if (esc_down && !s_forge_controls_ui.prev_vk_down[VK_ESCAPE])
			{
				s_forge_controls_ui.capturing_action = -1;
			}
			else if (del_down && (!s_forge_controls_ui.prev_vk_down[VK_DELETE] && !s_forge_controls_ui.prev_vk_down[VK_BACK]))
			{
				if (s_forge_controls_ui.capturing_slot == 0)
					s_forge_controls_ui.pending_vk[act] = 0;
				else
					s_forge_controls_ui.pending_gp[act] = FORGE_GP_NONE;
				s_forge_controls_ui.capturing_action = -1;
			}
			else
			{
				/* Check physical gamepad buttons first -> binds Controller column (slot 1) */
				for (gp = 1; gp < FORGE_GP_COUNT; gp++)
				{
					int down = forge_gp_button_down(gp);
					if (down && !s_forge_controls_ui.prev_gp_down[gp])
					{
						int other;
						for (other = 0; other < FORGE_BIND_COUNT; other++)
						{
							if (s_forge_controls_ui.pending_gp[other] == gp)
							{
								if ((act == FORGE_BIND_PALETTE && other == FORGE_BIND_OBJECT_OPTIONS) ||
									(act == FORGE_BIND_OBJECT_OPTIONS && other == FORGE_BIND_PALETTE))
								{
									continue;
								}
								s_forge_controls_ui.pending_gp[other] = FORGE_GP_NONE;
							}
						}
						s_forge_controls_ui.pending_gp[act] = gp;
						s_forge_controls_ui.capturing_action = -1;
						break;
					}
				}

				/* Check keyboard & mouse buttons -> binds Key/Mouse column (slot 0) */
				if (s_forge_controls_ui.capturing_action >= 0)
				{
					for (vk = 1; vk < 254; vk++)
					{
						int down;
						if (vk == VK_ESCAPE || vk == VK_DELETE || vk == VK_BACK)
							continue;
						if (vk == VK_SHIFT || vk == VK_CONTROL || vk == 0x12 /* VK_MENU */)
							continue;
						if ((vk == VK_LBUTTON || vk == VK_RETURN) && (now_ms - s_forge_controls_ui.capture_start_ms < 260))
							continue;
						down = (GetAsyncKeyState(vk) & 0x8000) != 0;
						if (down && !s_forge_controls_ui.prev_vk_down[vk])
						{
							char const *vname = forge_vk_display_name(vk);
							if (vname && strcmp(vname, "-") != 0)
							{
								int other;
								for (other = 0; other < FORGE_BIND_COUNT; other++)
								{
									if (s_forge_controls_ui.pending_vk[other] == vk)
										s_forge_controls_ui.pending_vk[other] = 0;
								}
								s_forge_controls_ui.pending_vk[act] = vk;
								s_forge_controls_ui.capturing_action = -1;
								break;
							}
						}
					}
				}
			}
		}

		for (vk = 1; vk < 255; vk++)
			s_forge_controls_ui.prev_vk_down[vk] = (GetAsyncKeyState(vk) & 0x8000) != 0;
		for (gp = 1; gp < FORGE_GP_COUNT; gp++)
			s_forge_controls_ui.prev_gp_down[gp] = forge_gp_button_down(gp);
	}

	/* Populate rows for group == 4 (FORGE) or group == 5 (FORGE PAD) */
	for (row = list ? list->child : NULL; row; row = row->next)
	{
		int idx;
		struct forge_widget_instance *lbl_w;
		struct forge_widget_instance *bind0_w;
		struct forge_widget_instance *bind1_w;
		char col0[64], col1[64];

		if (!row->name || strncmp(row->name, "op_command_", 11) != 0)
			continue;
		idx = atoi(row->name + 11) - 1;
		lbl_w = fw_named(row, "command_label", 0);
		bind0_w = fw_named(row, "command_binding", 0);
		bind1_w = fw_named(row, "command_binding", 1);

		if (group == 4)
		{
			if (idx < 0 || idx >= FORGE_BIND_COUNT)
			{
				row->visible = FALSE;
				continue;
			}
			row->visible = TRUE;
			row->vertical_offset = (short)(98 + idx * 24);
			fw_text_set_ascii(lbl_w, s_forge_bind_labels[idx]);

			if (s_forge_controls_ui.capturing_action == idx && s_forge_controls_ui.capturing_slot == 0)
				snprintf(col0, sizeof(col0), "PRESS KEY/PAD");
			else if (row == focused_row && s_forge_controls_ui.slot == 0)
				snprintf(col0, sizeof(col0), "> %s <", forge_vk_display_name(s_forge_controls_ui.pending_vk[idx]));
			else
				snprintf(col0, sizeof(col0), "%s", forge_vk_display_name(s_forge_controls_ui.pending_vk[idx]));

			if (s_forge_controls_ui.capturing_action == idx && s_forge_controls_ui.capturing_slot == 1)
				snprintf(col1, sizeof(col1), "PRESS KEY/PAD");
			else if (row == focused_row && s_forge_controls_ui.slot == 1)
				snprintf(col1, sizeof(col1), "> %s <", forge_gp_display_name(s_forge_controls_ui.pending_gp[idx]));
			else
				snprintf(col1, sizeof(col1), "%s", forge_gp_display_name(s_forge_controls_ui.pending_gp[idx]));

			fw_text_set_ascii(bind0_w, col0);
			fw_text_set_ascii(bind1_w, col1);
		}
		else if (group == 5)
		{
			if (idx >= 0 && idx <= 5)
			{
				char raw_val[48];
				char const *row_title = "";
				char const *row_hint = "LEFT / RIGHT";
				if (idx == 0)
				{
					int pct = (int)(s_forge_controls_ui.pending_look_sens * 100.0f + 0.5f);
					row_title = "PAD LOOK SENS";
					snprintf(raw_val, sizeof(raw_val), "%d%%", pct);
				}
				else if (idx == 1)
				{
					int pct = (int)(s_forge_controls_ui.pending_fly_speed * 100.0f + 0.5f);
					row_title = "PAD FLY SPEED";
					snprintf(raw_val, sizeof(raw_val), "%d%%", pct);
				}
				else if (idx == 2)
				{
					row_title = "HOLD TO DELETE";
					snprintf(raw_val, sizeof(raw_val), "%s", s_forge_controls_ui.pending_hold_to_delete ? "ON (0.5S)" : "OFF");
				}
				else if (idx == 3)
				{
					row_title = "HELD FACING";
					snprintf(raw_val, sizeof(raw_val), "%s", s_forge_controls_ui.pending_held_facing ? "FOLLOW YAW" : "KEEP ROT");
				}
				else if (idx == 4)
				{
					row_title = "GRAB MIN RANGE";
					snprintf(raw_val, sizeof(raw_val), "%.1fM", s_forge_controls_ui.pending_grab_min);
				}
				else
				{
					row_title = "GRAB MAX RANGE";
					snprintf(raw_val, sizeof(raw_val), "%.1fM", s_forge_controls_ui.pending_grab_max);
				}
				row->visible = TRUE;
				row->vertical_offset = (short)(103 + idx * 30);
				fw_text_set_ascii(lbl_w, row_title);
				if (row == focused_row)
					snprintf(col0, sizeof(col0), "< %s >", raw_val);
				else
					snprintf(col0, sizeof(col0), "%s", raw_val);
				snprintf(col1, sizeof(col1), "%s", row_hint);
				fw_text_set_ascii(bind0_w, col0);
				fw_text_set_ascii(bind1_w, col1);
			}
			else
			{
				row->visible = FALSE;
				if (list->focused_child == row)
				{
					list->focused_child = list->child;
					list->parameters.list.selected_index = 0;
				}
			}
		}
	}

	if (list && list->parameters.list.extended_description)
	{
		list->parameters.list.extended_description->parameters.text_box.string_list_index =
			(s_forge_controls_ui.capturing_action >= 0) ? 2 : (focused_row ? 1 : 0);
	}
}

/* (menu_functions.c, before the stock updates): whether a Forge update took
the call */
boolean forge_menu_game_data(
	struct widget_instance *widget_ptr,
	long function)
{
	struct forge_widget_instance *widget = (struct forge_widget_instance *)widget_ptr;
	char const *fn_name;
	char const *w_name = (widget && widget->name) ? widget->name : "";
	char const *p_name = (widget && widget->parent && widget->parent->name) ? widget->parent->name : "";

	if (function == s_stock_game_data_function)
		return FALSE;
	fn_name = pc_menu_game_data_input_name(function);

	if (strncmp(w_name, "forge_", 6) == 0 || strncmp(p_name, "forge_", 6) == 0)
	{
		g_forge_session_enabled = 1;
	}
	else if (fn_name && strcmp(fn_name, "gamemode menu update") == 0 &&
		strcmp(w_name, "forge_menu_select_list") != 0)
	{
		g_forge_session_enabled = 0;
	}

	if (fn_name && strcmp(fn_name, "load game list update") == 0 &&
		strcmp(w_name, "forge_edit_maps_list") == 0)
	{
		update_forge_edit_maps_widget(widget);
		return TRUE;
	}
	if (fn_name && strcmp(fn_name, "controls update menu") == 0)
	{
		int group = fw_controls_group(widget);
		if (group >= 4)
		{
			forge_controls_menu_update(widget);
			return TRUE;
		}
		forge_stock_game_data(widget_ptr, function);
		forge_controls_menu_update(widget);
		return TRUE;
	}

	return FALSE;
}

/* ---------- Frame Update, HUD, Camera & Console Hooks */

static void forge_reset_transient_session_state(int clear_saved_map_state)
{
	g_forge.monitor_cam_initialized = 0;
	g_forge.grabbed_live_index = -1;
	g_forge.grabbed_object_index = NONE;
	g_forge.hovered_object_index = NONE;
	g_forge.hovered_live_index = -1;
	g_forge.hovered_object_label[0] = 0;
	forge_3d_reset_session_tracking();
	if (clear_saved_map_state)
	{
		g_forge.live_instance_count = 0;
		g_forge.has_saved_map_once = 0;
		g_forge.save_map_name[0] = 0;
		g_forge.save_map_name_len = 0;
		memset(&g_forge.edit_state, 0, sizeof(g_forge.edit_state));
	}
}

int forge_is_main_menu_active(void)
{
	struct scenario *scen = global_scenario_try_and_get();
	char const *cur_map = forge_get_active_map_name();
	if (!scen || scen->type == 2 /* _scenario_type_main_menu */)
		return 1;
	if (cur_map && (_stricmp(cur_map, "levels\\ui\\ui") == 0 || _stricmp(cur_map, "ui") == 0))
		return 1;
	return 0;
}

static int forge_is_local_connection_only(void)
{
	return (game_connection() == _game_connection_local &&
		global_network_game_client_get() == NULL &&
		global_network_game_server_get() == NULL) ? 1 : 0;
}

static void forge_disable_if_network_session(void)
{
	if (!forge_is_local_connection_only())
	{
		g_forge_session_enabled = 0;
		g_forge.mode = _forge_mode_play;
		g_forge.active_modal = _forge_modal_none;
	}
}

/* ---------- Engine hooks (each called from a port: line in the game's sources
or a port module, so the original functions keep their names) */

static int forge_session_active(void)
{
	return (g_forge_session_enabled && g_forge.initialized && !forge_is_main_menu_active()) ? 1 : 0;
}

/* (main.c, after network_chat_update: the chat has taken its keys) */
void forge_frame_update(void)
{
	unsigned long now = system_milliseconds();
	float dt = 0.016f;
	char const *cur_map = forge_get_active_map_name();

	/* When on the UI main menu (levels\ui\ui), main_load_ui_scenario leaves main_get_map_name()
	   set to the previous playable map while global_scenario_get()->type == _scenario_type_main_menu (2).
	   Reset Forge monitor/modal state and never run Forge camera/update hooks on the UI background scene! */
	if (forge_is_main_menu_active())
	{
		g_last_forge_map_name[0] = 0;
		g_forge.active_modal = _forge_modal_none;
		g_forge.mode = _forge_mode_play;
		forge_reset_transient_session_state(0);
		return;
	}

	/* Phase 2 is strictly local-only; ensure Forge stays disabled in any network session. */
	forge_disable_if_network_session();
	if (!g_forge_session_enabled || !forge_is_local_connection_only())
		return;

	if (cur_map && cur_map[0] && _stricmp(cur_map, g_last_forge_map_name) != 0)
	{
		snprintf(g_last_forge_map_name, sizeof(g_last_forge_map_name), "%s", cur_map);
		g_forge.active_modal = _forge_modal_none;
	}

	if (g_last_forge_frame_ms != 0)
	{
		unsigned long diff = now - g_last_forge_frame_ms;
		if (diff > 0 && diff < 250)
			dt = (float)diff / 1000.0f;
	}
	g_last_forge_frame_ms = now;

	forge_3d_update(dt);
}

/* (hud.c, after network_chat_draw) */
void forge_hud_draw(short local_player_index)
{
	long font_index;
	struct font_header *font;
	short line_height = 13;
	rectangle2d window;

	/* Never draw Forge HUD overlay on the main menu (levels\ui\ui) */
	if (forge_is_main_menu_active() || !g_forge_session_enabled)
		return;

	font_index = hud_get_font_index();
	if (font_index != NONE)
	{
		font = font_definition_get(font_index);
		if (font)
			line_height = (short)(font->ascending_height + font->descending_height + font->leading_height);
	}
	if (line_height <= 0)
		line_height = 13;

	window = render.camera.window_bounds;
	offset_rectangle2d(&window, -render.camera.viewport_bounds.x0, -render.camera.viewport_bounds.y0);

	forge_3d_draw_hud(
		local_player_index,
		window.x0,
		window.y0,
		window.x1,
		window.y1,
		font_index,
		line_height);
}

/* (network_chat_typing): an open Forge panel holds the keyboard, so the
game's own keys and Escape stay out of it */
int forge_editor_owns_keyboard(void)
{
	return (forge_session_active() && g_forge.active_modal != _forge_modal_none) ? 1 : 0;
}

/* (director.c, director_update) */
void forge_director_update(void)
{
	if (forge_session_active())
		forge_3d_apply_monitor_camera(0);
}

/* (director.c, director_get_perspective): third person so the Monitor is drawn */
int forge_monitor_third_person(void)
{
	return (forge_session_active() &&
		g_forge.mode == _forge_mode_3d_monitor &&
		g_forge.third_person_view) ? 1 : 0;
}

/* (render_interpolation.c, render_interpolation_camera) */
struct observer_result const *forge_monitor_camera(
	short local_player_index,
	struct observer_result const *observer)
{
	static struct observer_result s_live_obs;

	if (!forge_session_active())
		return observer;
	forge_render_begin_monitor_visibility();
	if (observer && local_player_index == 0 && g_forge.mode == _forge_mode_3d_monitor)
	{
		s_live_obs = *observer;
		if (forge_3d_fill_live_observer_result(&s_live_obs))
			return &s_live_obs;
	}
	return observer;
}

/* (first_person_weapons.c, hud_weapon.c): no hands, weapon or weapon HUD
while flying the Monitor; forge_3d_draw_hud draws its own reticle */
int forge_monitor_hides_player_view(void)
{
	return (forge_session_active() && g_forge.mode != _forge_mode_play) ? 1 : 0;
}

/* (game_engine.c, game_engine_post_rasterize_objects) */
void forge_post_rasterize_objects_begin(void)
{
	if (forge_session_active())
		forge_render_end_monitor_visibility();
}

void forge_post_rasterize_objects_end(void)
{
	if (forge_session_active() && forge_is_local_connection_only())
		forge_render_world_3d_overlays(NULL);
}

/* (models.c, render_model): whether the model is not drawn, and the live
node matrices of the object held on the beam */
int forge_render_model(
	long unique_identifier,
	struct render_lighting const *lighting,
	unsigned long flags,
	struct real_matrix4x3 const **node_matrices)
{
	struct object_datum *obj;

	if (unique_identifier == NONE || !forge_session_active())
		return 0;

	/* Hide floating gun or child items attached to any player biped that is in Monitor mode */
	obj = (struct object_datum *)object_try_and_get_and_verify_type(unique_identifier, (unsigned long)-1);
	if (obj && obj->object.parent_object_index != NONE &&
		forge_is_unit_in_monitor_mode(obj->object.parent_object_index))
	{
		return 1;
	}
	if (g_forge.mode == _forge_mode_3d_monitor &&
		!g_forge.third_person_view &&
		player_control_get_unit_index(0) == unique_identifier)
	{
		return 1;
	}

	/* Render active Monitor player unit */
	if (forge_monitor_render_player_unit(unique_identifier, lighting, flags))
		return 1;

	/* For the currently held Forge object, bypass 30 Hz render interpolation and use live 60+ Hz node matrices */
	if (unique_identifier == g_forge.grabbed_object_index && g_forge.grabbed_live_index >= 0 &&
		obj && obj->object.node_matrices.size > 0)
	{
		struct real_matrix4x3 const *live_mats =
			(struct real_matrix4x3 const *)object_header_block_get(unique_identifier, &obj->object.node_matrices);
		if (live_mats)
			*node_matrices = live_mats;
	}
	return 0;
}

/* (hs.c, hs_compile_and_evaluate): whether the command was a Forge one */
int forge_console_command(char const *expression)
{
	char const *s = expression;

	if (!s)
		return FALSE;
	while (*s == ' ' || *s == '\t')
		s++;
	if (g_forge_session_enabled && forge_is_local_connection_only() && !forge_is_main_menu_active() &&
		(_stricmp(s, "third_person") == 0 ||
		 _stricmp(s, "forge_third_person") == 0 ||
		 _stricmp(s, "3rd_person") == 0))
	{
		g_forge.third_person_view = !g_forge.third_person_view;
		console_printf(
			FALSE,
			"Forge 3rd-Person View: %s",
			g_forge.third_person_view ? "ON" : "OFF");
		forge_set_status(
			"3rd-Person Forge View: %s",
			g_forge.third_person_view ? "ON" : "OFF");
		return TRUE;
	}
	if (_stricmp(s, "forge") == 0 || _stricmp(s, "forge_mode") == 0)
	{
		if (!forge_is_local_connection_only() || forge_is_main_menu_active())
		{
			console_printf(FALSE, "Forge mode is local-only in this build.");
			return TRUE;
		}
		g_forge_session_enabled = 1;
		forge_runtime_init();
		g_forge.mode = (g_forge.mode == _forge_mode_play) ? _forge_mode_3d_monitor : _forge_mode_play;
		console_printf(
			FALSE,
			"Mode: %s",
			g_forge.mode == _forge_mode_3d_monitor ? "Forge Mode" : "Spartan Play");
		return TRUE;
	}
	return FALSE;
}

/* (hs_runtime.c, cinematics.c, scenario.c): single player maps load straight
into the editor, with no scripts, cutscenes or trigger volumes */
int forge_suppresses_scripts(void)
{
	return (g_forge_session_enabled && !forge_is_main_menu_active()) ? 1 : 0;
}

/* (game_engine.c, game_engine_remap_object_definition): the gametype does not
swap or refuse a local Forge session's vehicles and weapons */
int forge_keeps_object_definition(void)
{
	return (g_forge_session_enabled && game_connection() == _game_connection_local) ? 1 : 0;
}

/* ---------- Map Load & Unload Lifecycle */

/* (menu_tags.c, menu_tags_unloaded) */
void forge_map_unloaded(void)
{
	forge_runtime_on_map_unload();
	g_last_forge_map_name[0] = 0;
	g_forge.live_instance_count = 0;
	forge_reset_transient_session_state(0);
}

/* (menu_tags.c, menu_tags_loaded) */
void forge_map_loaded(char const *map_name)
{
	int ui_map = (map_name && (_stricmp(map_name, "ui") == 0 || _stricmp(map_name, "levels\\ui\\ui") == 0)) ? 1 : 0;

	/* Clean up any leftover LAN/Internet browser client or server only when launching a local Forge session */
	if (g_forge_session_enabled && map_name && !ui_map &&
		(game_connection() == _game_connection_local || !network_game_is_active()))
	{
		dispose_global_network_game_client();
		dispose_global_network_game_server();
		network_game_accept_remote_connections(FALSE);
	}

	g_last_forge_map_name[0] = 0;
	g_forge.live_instance_count = 0;

	if (ui_map)
	{
		forge_reset_transient_session_state(1);
		forge_sidecar_clear_selection();
		forge_set_pending_sidecar_leaf(NULL);
		forge_prespawn_reset();
		g_forge_session_enabled = 0;
		g_forge.mode = _forge_mode_play;
		g_forge.active_modal = _forge_modal_none;
		custom_edition_maps_look_again();
	}
	else
	{
		forge_disable_if_network_session();
		forge_reset_transient_session_state(1);
		if (g_forge_session_enabled)
			forge_prespawn_load_for_map(map_name);
		snprintf(g_last_forge_map_name, sizeof(g_last_forge_map_name), "%s", forge_get_active_map_name());
	}

	/* Ensure active-map catalog and Forge state are initialized for local Forge sessions */
	if (g_forge_session_enabled)
		forge_runtime_init();
}

/* ---------- Disable Menu, Mouse, Keyboard & Controller Interaction When halo.exe Is Unfocused */

extern int platform_window_is_focused(void);
extern short platform_vk_key_down(int vk);

int forge_window_is_focused(void)
{
	return platform_window_is_focused();
}

short forge_key_state(int vk)
{
	if (!forge_window_is_focused())
		return 0;
	return platform_vk_key_down(vk);
}

/* (sdl_platform.c, platform_input_read): Escape that closes a Forge panel or
drops the held object stays away from the pause menu until it is let go */
void forge_filter_escape_key(unsigned char *escape_key)
{
	static int s_esc_suppressed_until_up = 0;

	if (!escape_key || !forge_session_active())
		return;
	if (*escape_key)
	{
		if (g_forge.active_modal != _forge_modal_none ||
			(g_forge.mode == _forge_mode_3d_monitor && g_forge.grabbed_live_index >= 0))
		{
			s_esc_suppressed_until_up = 1;
		}
		if (s_esc_suppressed_until_up)
			*escape_key = 0;
	}
	else
	{
		s_esc_suppressed_until_up = 0;
	}
}
