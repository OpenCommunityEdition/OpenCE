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
extern short forge_key_state(int vk);
extern short ui_widget_port_multiplayer_maps(char const *const **names, short *last_used);
extern void event_manager_post_button(short controller, short button);

/* Original engine symbols wrapped by Forge hooks */
extern void orig_network_chat_update(void);
extern void orig_network_chat_draw(short local_player_index);
extern boolean orig_network_chat_typing(void);
extern void orig_director_update(real time_delta_sec);
extern director_perspective orig_director_get_perspective(short local_player_index);
extern struct observer_result const *orig_render_interpolation_camera(
	short local_player_index,
	struct observer_result const *fallback);
extern void orig_first_person_weapon_draw(void);
extern void orig_hud_render_weapon_interface(struct player_datum *player);
extern void orig_render_model(
	long model_index,
	real level_of_detail_pixels,
	struct real_matrix4x3 const *node_matrices,
	char const *region_permutation_indices,
	union real_rgb_color const *change_colors,
	real const *function_values,
	struct render_lighting const *lighting,
	union real_point3d const *centroid,
	real radius,
	struct render_model_effect const *model_effect,
	long unique_identifier,
	short forced_shader_permutation_index,
	unsigned long flags);
extern boolean orig_hs_compile_and_evaluate(char const *source);
extern void orig_hs_runtime_update(void);
extern void orig_cinematic_start(void);
extern boolean orig_scenario_trigger_volume_test_object(short trigger_volume_index, long object_index);
extern long orig_game_engine_remap_object_definition(long definition_index);
extern void orig_game_engine_post_rasterize_objects(void);
extern boolean orig_game_engine_should_end_game(void);
extern boolean orig_multiple_teams_alive(void);
extern void orig_menu_tags_loaded(char const *map_name);
extern void orig_menu_tags_unloaded(void);
extern boolean orig_pc_menu_event_function_invoke(
	void *widget,
	void *event,
	long function_index,
	boolean *widget_deleted);
extern void orig_pc_menu_game_data_function_invoke(
	void *widget,
	long function);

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
	int tab; /* 0 = USER CREATED, 1 = DOWNLOADED */
	int count;
	int first;
	int chosen;
	int preserve_on_return;
	int action_choice; /* 0 = OPEN MAP, 1 = DELETE MAP, 2 = BACK */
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
	s_forge_menu.tab = wanted_tab;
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

static void populate_forge_edit_map_right_desc(
	struct forge_widget_instance *desc,
	int map_idx,
	char const *prompt_line)
{
	struct forge_widget_instance *sp_name;
	struct forge_widget_instance *sp_pic;
	struct forge_widget_instance *sp_data;
	struct forge_widget_instance *mp_name;
	struct forge_widget_instance *mp_pic;
	struct forge_widget_instance *mp_data;
	struct forge_widget_instance *mcc_name;
	struct forge_widget_instance *mcc_help;
	long d_idx;

	if (!desc)
		return;

	sp_name = fw_named(desc, "replay_level_right_name", 0);
	sp_pic = fw_named(desc, "replay_level_right_pic", 0);
	sp_data = fw_named(desc, "replay_level_right_data", 0);
	mp_name = fw_named(desc, "mp_map_right_name", 0);
	mp_pic = fw_named(desc, "mp_map_right_pic", 0);
	mp_data = fw_named(desc, "mp_map_right_data", 0);
	mcc_name = fw_named(desc, "mcc_folder_name", 0);
	mcc_help = fw_named(desc, "mcc_folder_help", 0);

	if (sp_name) sp_name->visible = FALSE;
	if (sp_pic) sp_pic->visible = FALSE;
	if (sp_data) sp_data->visible = FALSE;
	for (d_idx = 0; d_idx < 3; d_idx++)
	{
		struct forge_widget_instance *di = fw_named(desc, "difficulty_indicator", d_idx);
		if (di) di->visible = FALSE;
	}

	if (s_forge_menu.count > 0 && map_idx >= 0 && map_idx < s_forge_menu.count)
	{
		char const *leaf = s_forge_menu.map_leaves[map_idx];
		char level_name[128];
		char forge_meta[192];
		char info[255];
		short disp_idx;

		snprintf(level_name, sizeof(level_name), "custom_maps\\%s", leaf);
		disp_idx = custom_edition_maps_display_index(level_name);
		if (custom_edition_map_format_forge_summary("custom_maps\\", leaf, forge_meta, sizeof(forge_meta)) ||
			custom_edition_map_format_forge_summary("OpenCE Forge\\maps\\", leaf, forge_meta, sizeof(forge_meta)))
		{
			snprintf(info, sizeof(info), "%s\r\n%s\r\n\r\n%s",
				s_forge_menu.tab == 0 ? "User Created Map" : "Downloaded Map",
				forge_meta,
				prompt_line ? prompt_line : "Press OK to select.");
		}
		else
		{
			snprintf(info, sizeof(info), "%s\r\nBase Map: %.24s\r\n\r\n%s",
				s_forge_menu.tab == 0 ? "User Created Map" : "Downloaded Map",
				leaf,
				prompt_line ? prompt_line : "Press OK to select.");
		}

		if (disp_idx != NONE)
		{
			wchar_t *desc_w = custom_edition_maps_description(disp_idx);
			if (desc_w)
			{
				int k;
				for (k = 0; info[k] && k < 254; k++)
					desc_w[k] = (wchar_t)(unsigned char)info[k];
				desc_w[k] = 0;
			}
			if (mp_name)
			{
				mp_name->visible = TRUE;
				mp_name->parameters.text_box.string_list_index = disp_idx;
			}
			if (mp_pic)
			{
				mp_pic->visible = TRUE;
				mp_pic->animation.current_frame_index = disp_idx;
			}
			if (mp_data)
			{
				mp_data->visible = TRUE;
				mp_data->parameters.text_box.string_list_index = disp_idx;
			}
			if (mcc_name) mcc_name->visible = FALSE;
			if (mcc_help) mcc_help->visible = FALSE;
		}
		else
		{
			if (mp_name) mp_name->visible = FALSE;
			if (mp_pic) mp_pic->visible = FALSE;
			if (mp_data) mp_data->visible = FALSE;
			if (mcc_name)
			{
				mcc_name->visible = TRUE;
				fw_text_set_ascii(mcc_name, s_forge_menu.map_leaves[map_idx]);
			}
			if (mcc_help)
			{
				mcc_help->visible = TRUE;
				fw_text_set_ascii(mcc_help, info);
			}
		}
	}
	else
	{
		if (mp_name) mp_name->visible = FALSE;
		if (mp_pic) mp_pic->visible = FALSE;
		if (mp_data) mp_data->visible = FALSE;
		if (mcc_name) mcc_name->visible = FALSE;
		if (mcc_help) mcc_help->visible = FALSE;
	}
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
	struct forge_widget_instance *spinner = fw_named(list, "edit_maps_kind_spinner", 0);
	struct forge_widget_instance *desc = list->parameters.list.extended_description;
	struct forge_widget_instance *child;
	int kind = spinner ? (int)spinner->parameters.list.selected_index : 0;
	int row_idx = 0;
	int focused_entry = -1;

	if (kind < 0) kind = 0;
	if (kind > 1) kind = 1;
	if (kind != s_forge_menu.tab)
	{
		scan_forge_edit_maps(kind);
	}

	if (s_forge_menu.chosen >= s_forge_menu.count)
		s_forge_menu.chosen = (s_forge_menu.count > 0) ? (s_forge_menu.count - 1) : 0;
	if (s_forge_menu.chosen < 0)
		s_forge_menu.chosen = 0;

	for (child = list->child; child; child = child->next, row_idx++)
	{
		int item_slot;
		if (row_idx < 1)
			continue;
		if (!child->name || strncmp(child->name, "list_item_", 10) != 0)
			break;
		item_slot = s_forge_menu.first + (row_idx - 1);
		if (s_forge_menu.count == 0)
		{
			child->visible = (row_idx == 1) ? TRUE : FALSE;
			if (row_idx == 1)
			{
				fw_text_set_ascii(
					fw_named(child, "list_item_text", 0),
					kind == 0 ? "(No User Created Maps Yet)" : "(No Downloaded Forge Maps)");
			}
		}
		else
		{
			child->visible = (item_slot < s_forge_menu.count) ? TRUE : FALSE;
			if (item_slot < s_forge_menu.count)
			{
				if (s_forge_menu.base_maps[item_slot][0] != '\0' &&
					(_strnicmp(s_forge_menu.base_maps[item_slot], "mcc_maps\\", 9) == 0 ||
					 _strnicmp(s_forge_menu.base_maps[item_slot], "mcc_maps/", 9) == 0))
				{
					char mcc_label[128];
					snprintf(mcc_label, sizeof(mcc_label), "[MCC] %s", s_forge_menu.map_leaves[item_slot]);
					fw_text_set_ascii(fw_named(child, "list_item_text", 0), mcc_label);
				}
				else
				{
					fw_text_set_ascii(fw_named(child, "list_item_text", 0), s_forge_menu.map_leaves[item_slot]);
				}
				if (child == list->focused_child)
					focused_entry = item_slot;
			}
		}
		if (fw_named(child, "list_item_arrows", 0))
			fw_named(child, "list_item_arrows", 0)->visible =
				(child == list->focused_child || (s_forge_menu.count > 0 && item_slot == s_forge_menu.chosen));
		if (fw_named(child, "scroll_up_button", 0))
			fw_named(child, "scroll_up_button", 0)->visible = FALSE;
		if (fw_named(child, "scroll_down_button", 0))
			fw_named(child, "scroll_down_button", 0)->visible = FALSE;
	}

	if (focused_entry >= 0 && focused_entry < s_forge_menu.count)
		s_forge_menu.chosen = focused_entry;

	populate_forge_edit_map_right_desc(desc, s_forge_menu.chosen, "Press OK to select.");
}

static void update_forge_edit_map_action_widget(struct forge_widget_instance *list)
{
	static char const *const s_action_labels[3] = {
		"OPEN MAP",
		"DELETE MAP",
		"BACK"
	};
	struct forge_widget_instance *screen = list;
	struct forge_widget_instance *hdr;
	struct forge_widget_instance *desc = list ? list->parameters.list.extended_description : NULL;
	struct forge_widget_instance *child;
	int row_idx = 0;

	while (screen && screen->parent)
		screen = screen->parent;
	hdr = fw_named(screen, "forge_edit_map_action_header", 0);
	if (hdr)
	{
		if (s_forge_menu.count > 0 && s_forge_menu.chosen >= 0 && s_forge_menu.chosen < s_forge_menu.count)
		{
			if (s_forge_menu.base_maps[s_forge_menu.chosen][0] != '\0' &&
				(_strnicmp(s_forge_menu.base_maps[s_forge_menu.chosen], "mcc_maps\\", 9) == 0 ||
				 _strnicmp(s_forge_menu.base_maps[s_forge_menu.chosen], "mcc_maps/", 9) == 0))
			{
				char mcc_label[128];
				snprintf(mcc_label, sizeof(mcc_label), "[MCC] %s", s_forge_menu.map_leaves[s_forge_menu.chosen]);
				fw_text_set_ascii(hdr, mcc_label);
			}
			else
			{
				fw_text_set_ascii(hdr, s_forge_menu.map_leaves[s_forge_menu.chosen]);
			}
		}
		else
		{
			fw_text_set_ascii(hdr, "FORGE MAP");
		}
	}

	for (child = list ? list->child : NULL; child && row_idx < 3; child = child->next, row_idx++)
	{
		if (!child->name || strncmp(child->name, "list_item_", 10) != 0)
			break;
		child->visible = TRUE;
		fw_text_set_ascii(fw_named(child, "list_item_text", 0), s_action_labels[row_idx]);
		if (child == list->focused_child)
			s_forge_menu.action_choice = row_idx;
		if (fw_named(child, "list_item_arrows", 0))
			fw_named(child, "list_item_arrows", 0)->visible =
				(child == list->focused_child || s_forge_menu.action_choice == row_idx);
		if (fw_named(child, "scroll_up_button", 0))
			fw_named(child, "scroll_up_button", 0)->visible = FALSE;
		if (fw_named(child, "scroll_down_button", 0))
			fw_named(child, "scroll_down_button", 0)->visible = FALSE;
	}

	populate_forge_edit_map_right_desc(
		desc,
		s_forge_menu.chosen,
		s_forge_menu.action_choice == 1
			? "Delete this Forge .txt\r\nsave (keeps base .map)."
			: (s_forge_menu.action_choice == 2
				? "Return to Edit Maps list."
				: "Open this map in the\r\n3D Forge editor."));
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
	boolean *widget_deleted);

boolean pc_menu_event_function_invoke(
	void *widget_ptr,
	void *event_ptr,
	long function_index,
	boolean *widget_deleted)
{
	struct forge_widget_instance *widget = (struct forge_widget_instance *)widget_ptr;
	char const *fn_name = pc_menu_function_name(function_index);
	char const *w_name = (widget && widget->name) ? widget->name : "";
	char const *p_name = (widget && widget->parent && widget->parent->name) ? widget->parent->name : "";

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
		 strcmp(fn_name, "main menu initialize") == 0))
	{
		g_forge_session_enabled = 0;
	}

	/* Forge -> Edit Maps screen initialization & activation */
	if (fn_name && strcmp(fn_name, "load game menu init") == 0 &&
		strcmp(w_name, "forge_edit_maps_list") == 0)
	{
		struct forge_widget_instance *sp = fw_named(widget, "edit_maps_kind_spinner", 0);
		int saved_tab = s_forge_menu.preserve_on_return ? s_forge_menu.tab : 0;
		int saved_first = s_forge_menu.preserve_on_return ? s_forge_menu.first : 0;
		int saved_chosen = s_forge_menu.preserve_on_return ? s_forge_menu.chosen : 0;
		s_forge_menu.preserve_on_return = 0;
		g_forge_session_enabled = 1;
		dispose_global_network_game_client();
		dispose_global_network_game_server();
		network_game_accept_remote_connections(FALSE);
		custom_edition_maps_look_again();
		scan_forge_edit_maps(saved_tab);
		if (sp)
			sp->parameters.list.selected_index = (short)saved_tab;
		if (saved_chosen >= s_forge_menu.count)
			saved_chosen = (s_forge_menu.count > 0) ? (s_forge_menu.count - 1) : 0;
		if (saved_chosen < 0)
			saved_chosen = 0;
		if (saved_first > saved_chosen)
			saved_first = saved_chosen;
		s_forge_menu.first = saved_first;
		s_forge_menu.chosen = saved_chosen;
		fw_focus_row(widget, (s_forge_menu.count > 0) ? (1 + s_forge_menu.chosen - s_forge_menu.first) : 0);
		return TRUE;
	}
	if (fn_name && strcmp(fn_name, "load game menu init") == 0 &&
		strcmp(w_name, "forge_edit_map_action_list") == 0)
	{
		g_forge_session_enabled = 1;
		s_forge_menu.action_choice = 0;
		if (widget && widget->child)
		{
			widget->focused_child = widget->child;
			widget->parameters.list.selected_index = 0;
		}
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
			s_forge_menu.preserve_on_return = 1;
			s_forge_menu.action_choice = 0;
			ui_play_audio_feedback_sound(2);
			ui_widget_port_open(
				widget_ptr,
				"pc\\main_menu\\forge_select\\forge_edit_map_action_screen",
				widget_deleted);
			return TRUE;
		}
		ui_play_audio_feedback_sound(4);
		return FALSE;
	}
	if (fn_name && strcmp(fn_name, "load game menu activated") == 0 &&
		(strcmp(w_name, "forge_edit_map_action_list") == 0 ||
		 (widget && widget->parent && widget->parent->name && strcmp(widget->parent->name, "forge_edit_map_action_list") == 0)))
	{
		struct forge_widget_instance *lw = (strcmp(w_name, "forge_edit_map_action_list") == 0) ? widget : widget->parent;
		update_forge_edit_map_action_widget(lw);
		if (s_forge_menu.action_choice == 0 &&
			s_forge_menu.count > 0 && s_forge_menu.chosen >= 0 && s_forge_menu.chosen < s_forge_menu.count)
		{
			char level_path[128];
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
			return TRUE;
		}
		if (s_forge_menu.action_choice == 1 &&
			s_forge_menu.count > 0 && s_forge_menu.chosen >= 0 && s_forge_menu.chosen < s_forge_menu.count)
		{
			forge_delete_saved_edit_map(s_forge_menu.chosen);
			custom_edition_maps_look_again();
			scan_forge_edit_maps(s_forge_menu.tab);
			s_forge_menu.preserve_on_return = 1;
			ui_play_audio_feedback_sound(2);
			event_manager_post_button(0, 1);
			return TRUE;
		}
		if (s_forge_menu.action_choice == 2)
		{
			s_forge_menu.preserve_on_return = 1;
			ui_play_audio_feedback_sound(3);
			event_manager_post_button(0, 1);
			return TRUE;
		}
		ui_play_audio_feedback_sound(4);
		return FALSE;
	}

	/* Local Forge map browser (works natively with Original and Filmstrip layouts) */
	if (g_forge_session_enabled && fn_name && strcmp(fn_name, "mp level list initialize") == 0)
	{
		dispose_global_network_game_client();
		dispose_global_network_game_server();
		network_game_accept_remote_connections(FALSE);
		return orig_pc_menu_event_function_invoke(widget_ptr, event_ptr, function_index, widget_deleted);
	}
	if (g_forge_session_enabled && fn_name && strcmp(fn_name, "mp level select") == 0)
	{
		boolean res = orig_pc_menu_event_function_invoke(widget_ptr, event_ptr, function_index, widget_deleted);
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
			return FALSE; /* Start local Forge session without opening gametype select */
		}
		return res;
	}

	/* Settings -> Controls Setup ("FORGE" and "FORGE PAD" tabs) */
	if (fn_name &&
		(strcmp(fn_name, "controls screen init") == 0 ||
		 strcmp(fn_name, "controls screen defaults") == 0 ||
		 strcmp(fn_name, "controls screen change set") == 0 ||
		 strcmp(fn_name, "controls binding slot") == 0 ||
		 strcmp(fn_name, "controls begin binding") == 0))
	{
		if (forge_controls_menu_event(widget, event_ptr, fn_name, function_index, widget_deleted))
			return TRUE;
	}

	return orig_pc_menu_event_function_invoke(widget_ptr, event_ptr, function_index, widget_deleted);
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
	boolean *widget_deleted)
{
	int group = fw_controls_group(widget);
	int i;

	if (strcmp(fn_name, "controls screen init") == 0)
	{
		s_forge_controls_ui.initialized = 0;
		forge_controls_ui_ensure_loaded();
		orig_pc_menu_event_function_invoke(widget, event_ptr, function_index, widget_deleted);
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
		return orig_pc_menu_event_function_invoke(widget, event_ptr, function_index, widget_deleted);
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
		return orig_pc_menu_event_function_invoke(widget, event_ptr, function_index, widget_deleted);
	}
	if (strcmp(fn_name, "controls binding slot") == 0)
	{
		forge_controls_ui_ensure_loaded();
		if (group == 4)
		{
			s_forge_controls_ui.slot = !s_forge_controls_ui.slot;
			orig_pc_menu_event_function_invoke(widget, event_ptr, function_index, widget_deleted);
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
		return orig_pc_menu_event_function_invoke(widget, event_ptr, function_index, widget_deleted);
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
		return orig_pc_menu_event_function_invoke(widget, event_ptr, function_index, widget_deleted);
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

void pc_menu_game_data_function_invoke(
	void *widget_ptr,
	long function)
{
	struct forge_widget_instance *widget = (struct forge_widget_instance *)widget_ptr;
	char const *fn_name = pc_menu_game_data_input_name(function);
	char const *w_name = (widget && widget->name) ? widget->name : "";
	char const *p_name = (widget && widget->parent && widget->parent->name) ? widget->parent->name : "";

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
		return;
	}
	if (fn_name && strcmp(fn_name, "load game list update") == 0 &&
		strcmp(w_name, "forge_edit_map_action_list") == 0)
	{
		update_forge_edit_map_action_widget(widget);
		return;
	}
	if (fn_name && strcmp(fn_name, "controls update menu") == 0)
	{
		int group = fw_controls_group(widget);
		if (group >= 4)
		{
			forge_controls_menu_update(widget);
			return;
		}
		orig_pc_menu_game_data_function_invoke(widget_ptr, function);
		forge_controls_menu_update(widget);
		return;
	}

	orig_pc_menu_game_data_function_invoke(widget_ptr, function);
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

void network_chat_update(void)
{
	unsigned long now = system_milliseconds();
	float dt = 0.016f;
	char const *cur_map = forge_get_active_map_name();

	orig_network_chat_update();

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

void network_chat_draw(short local_player_index)
{
	long font_index;
	struct font_header *font;
	short line_height = 13;
	rectangle2d window;

	orig_network_chat_draw(local_player_index);

	/* Never draw Forge HUD overlay on the main menu (levels\ui\ui) */
	if (forge_is_main_menu_active())
		return;
	if (!g_forge_session_enabled)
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

boolean network_chat_typing(void)
{
	if (orig_network_chat_typing())
		return TRUE;
	/* Only block native keyboard/Escape input when a Forge modal is open on screen! */
	if (g_forge_session_enabled && g_forge.initialized &&
		!forge_is_main_menu_active() &&
		g_forge.active_modal != _forge_modal_none)
	{
		return TRUE;
	}
	return FALSE;
}

void director_update(real time_delta_sec)
{
	orig_director_update(time_delta_sec);
	if (g_forge_session_enabled && g_forge.initialized && !forge_is_main_menu_active())
	{
		forge_3d_apply_monitor_camera(0);
	}
}

director_perspective director_get_perspective(short local_player_index)
{
	if (g_forge_session_enabled && g_forge.initialized && !forge_is_main_menu_active())
	{
		if (g_forge.mode == _forge_mode_3d_monitor && g_forge.third_person_view)
		{
			return _director_perspective_third_person; /* 3rd-person perspective so Monitor is drawn */
		}
	}
	return orig_director_get_perspective(local_player_index);
}

struct observer_result const *render_interpolation_camera(
	short local_player_index,
	struct observer_result const *fallback)
{
	struct observer_result const *base = orig_render_interpolation_camera(local_player_index, fallback);
	if (g_forge_session_enabled && g_forge.initialized && !forge_is_main_menu_active())
	{
		forge_render_begin_monitor_visibility();
	}
	if (base && g_forge_session_enabled && g_forge.initialized &&
		!forge_is_main_menu_active() && local_player_index == 0 &&
		g_forge.mode == _forge_mode_3d_monitor)
	{
		static struct observer_result s_live_obs;
		s_live_obs = *base;
		if (forge_3d_fill_live_observer_result(&s_live_obs))
			return &s_live_obs;
	}
	return base;
}

void first_person_weapon_draw(void)
{
	if (g_forge_session_enabled && g_forge.initialized &&
		g_forge.mode != _forge_mode_play &&
		!forge_is_main_menu_active())
	{
		/* Hide player's first-person hands & weapon model when in Forge Mode */
		return;
	}
	orig_first_person_weapon_draw();
}

void game_engine_post_rasterize_objects(void)
{
	if (g_forge_session_enabled && g_forge.initialized && !forge_is_main_menu_active())
	{
		forge_render_end_monitor_visibility();
	}
	orig_game_engine_post_rasterize_objects();

	if (g_forge_session_enabled && forge_is_local_connection_only() &&
		g_forge.initialized && !forge_is_main_menu_active())
	{
		forge_render_world_3d_overlays(NULL);
	}
}

boolean game_engine_should_end_game(void)
{
	if (g_forge_session_enabled)
		return FALSE;
	return orig_game_engine_should_end_game();
}

boolean multiple_teams_alive(void)
{
	if (g_forge_session_enabled)
		return TRUE;
	return orig_multiple_teams_alive();
}

void hud_render_weapon_interface(struct player_datum *player)
{
	if (g_forge_session_enabled && g_forge.initialized &&
		g_forge.mode != _forge_mode_play &&
		!forge_is_main_menu_active())
	{
		/* Hide weapon HUD, weapon reticle, and 'No Weapon' prompt in Forge mode (unarmed reticle drawn in forge_3d_draw_hud) */
		return;
	}
	orig_hud_render_weapon_interface(player);
}

void render_model(
	long model_index,
	real level_of_detail_pixels,
	struct real_matrix4x3 const *node_matrices,
	char const *region_permutation_indices,
	union real_rgb_color const *change_colors,
	real const *function_values,
	struct render_lighting const *lighting,
	union real_point3d const *centroid,
	real radius,
	struct render_model_effect const *model_effect,
	long unique_identifier,
	short forced_shader_permutation_index,
	unsigned long flags)
{
	if (g_forge_session_enabled && g_forge.initialized && !forge_is_main_menu_active())
	{
		if (unique_identifier != NONE)
		{
			/* Point 10: Hide floating gun or child items attached to any player biped that is in Monitor mode */
			{
				struct object_datum *obj = (struct object_datum *)object_try_and_get_and_verify_type(unique_identifier, (unsigned long)-1);
				if (obj && obj->object.parent_object_index != NONE &&
					forge_is_unit_in_monitor_mode(obj->object.parent_object_index))
				{
					return;
				}
			}
			if (g_forge.mode == _forge_mode_3d_monitor &&
				!g_forge.third_person_view &&
				player_control_get_unit_index(0) == unique_identifier)
			{
				return;
			}

			/* Render active Monitor player unit */
			if (forge_monitor_render_player_unit(unique_identifier, lighting, flags))
				return;

			/* For the currently held Forge object, bypass 30 Hz render interpolation and use live 60+ Hz node matrices */
			if (unique_identifier == g_forge.grabbed_object_index && g_forge.grabbed_live_index >= 0)
			{
				struct object_datum *grab_obj = (struct object_datum *)object_try_and_get_and_verify_type(unique_identifier, (unsigned long)-1);
				if (grab_obj && grab_obj->object.node_matrices.size > 0)
				{
					struct real_matrix4x3 const *live_mats =
						(struct real_matrix4x3 const *)object_header_block_get(unique_identifier, &grab_obj->object.node_matrices);
					if (live_mats)
						node_matrices = live_mats;
				}
			}
		}
	}

	orig_render_model(
		model_index,
		level_of_detail_pixels,
		node_matrices,
		region_permutation_indices,
		change_colors,
		function_values,
		lighting,
		centroid,
		radius,
		model_effect,
		unique_identifier,
		forced_shader_permutation_index,
		flags);
}

boolean hs_compile_and_evaluate(char const *source)
{
	if (source)
	{
		char const *s = source;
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
	}
	return orig_hs_compile_and_evaluate(source);
}

/* ---------- Point 1: Singleplayer Maps Load Straight In (No Cutscenes, No Script Trigger Points) */

void hs_runtime_update(void)
{
	if (g_forge_session_enabled && !forge_is_main_menu_active())
	{
		/* Suppress scenario startup/continuous scripts in Forge mode so SP maps load straight in with no cutscenes */
		return;
	}
	orig_hs_runtime_update();
}

void cinematic_start(void)
{
	if (g_forge_session_enabled && !forge_is_main_menu_active())
	{
		return;
	}
	orig_cinematic_start();
}

boolean scenario_trigger_volume_test_object(short trigger_volume_index, long object_index)
{
	if (g_forge_session_enabled && !forge_is_main_menu_active())
	{
		/* Suppress all script trigger volumes and BSP switch trigger volumes in Forge mode */
		return FALSE;
	}
	return orig_scenario_trigger_volume_test_object(trigger_volume_index, object_index);
}

/* ---------- Point 5: Bypass Multiplayer Gametype Vehicle/Weapon Remapping in Active Local Forge */

long game_engine_remap_object_definition(long definition_index)
{
	if (g_forge_session_enabled && game_connection() == _game_connection_local)
	{
		/* Never remap or reject Scorpion, Banshee, Rocket Warthog, Shade Turret, or custom Forge vehicles while Forge is active. */
		return definition_index;
	}
	return orig_game_engine_remap_object_definition(definition_index);
}

/* ---------- Map Load & Unload Lifecycle */

void menu_tags_unloaded(void)
{
	forge_runtime_on_map_unload();
	g_last_forge_map_name[0] = 0;
	g_forge.live_instance_count = 0;
	forge_reset_transient_session_state(0);
	orig_menu_tags_unloaded();
}

void menu_tags_loaded(char const *map_name)
{
	/* Clean up any leftover LAN/Internet browser client or server only when launching a local Forge session */
	if (g_forge_session_enabled &&
		map_name && _stricmp(map_name, "ui") != 0 && _stricmp(map_name, "levels\\ui\\ui") != 0 &&
		(game_connection() == _game_connection_local || !network_game_is_active()))
	{
		dispose_global_network_game_client();
		dispose_global_network_game_server();
		network_game_accept_remote_connections(FALSE);
	}

	if (map_name && _stricmp(map_name, "ui") != 0 && _stricmp(map_name, "levels\\ui\\ui") != 0)
		forge_disable_if_network_session();

	orig_menu_tags_loaded(map_name);

	g_last_forge_map_name[0] = 0;
	g_forge.live_instance_count = 0;

	if (map_name && (_stricmp(map_name, "ui") == 0 || _stricmp(map_name, "levels\\ui\\ui") == 0))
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

struct forge_sdl_input_state
{
	unsigned char keys[512];
	unsigned char mouse_buttons[8];
	float mouse_dx, mouse_dy;
	float mouse_wheel;
	BOOL focused;
	BOOL mouse_released;
	BOOL ui_pointer;
	BOOL menus;
};

extern void orig_platform_input_read(struct forge_sdl_input_state *state, BOOL consume_motion);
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

void platform_input_read(struct forge_sdl_input_state *state, BOOL consume_motion)
{
	static int s_esc_suppressed_until_up = 0;

	orig_platform_input_read(state, consume_motion);
	if (state && g_forge_session_enabled && g_forge.initialized && !forge_is_main_menu_active())
	{
		/* Suppress SDL_SCANCODE_ESCAPE (41) from opening the native Pause Menu when Escape is pressed
		   to cancel/return a held object on the Physics Beam or close a Forge modal, and keep it
		   suppressed until the Escape key is released. */
		if (state->keys[41])
		{
			if (g_forge.active_modal != _forge_modal_none ||
				(g_forge.mode == _forge_mode_3d_monitor && g_forge.grabbed_live_index >= 0))
			{
				s_esc_suppressed_until_up = 1;
			}
			if (s_esc_suppressed_until_up)
				state->keys[41] = 0;
		}
		else
		{
			s_esc_suppressed_until_up = 0;
		}
	}
}
