/*
CUSTOM_EDITION_ERRORS.C

The first refusal of a Custom Edition load, kept until the caller of
game_load can leave the session. The tag cache can already be gone then.
*/

#include "cseries.h"
#include "errors.h"
#include "custom_edition_cache.h"
#include "custom_edition_errors.h"
#include "main/main.h"
#include "interface/ui_widget.h"
#include "networking/network_game_globals.h"
#include "server_director.h"

/* ---------- globals */

static char const *load_error;

/* ---------- private code */

static char const *cache_explanation(enum cache_file_status status, enum resource_map_type resource)
{
	switch (status)
	{
	case _cache_file_status_ok: return "";
	case _cache_file_status_missing_resource_map:
		switch (resource)
		{
		case _resource_map_bitmaps: return "Install the matching bitmaps.map in custom_maps.";
		case _resource_map_sounds: return "Install the matching sounds.map in custom_maps.";
		case _resource_map_locale: return "Install the matching loc.map in custom_maps.";
		default: return "Install the matching resource maps in custom_maps.";
		}
	case _cache_file_status_bad_resource_map_header:
	case _cache_file_status_wrong_resource_map_type:
	case _cache_file_status_bad_resource_item:
	case _cache_file_status_missing_resource_item:
	case _cache_file_status_bad_resource_layout:
	case _cache_file_status_bad_resource_data_range:
	case _cache_file_status_unexpected_external_tag:
		return "Check that the map and its resource files belong together.";
	case _cache_file_status_read_failed:
		return "Check that the complete map is accessible in custom_maps.";
	case _cache_file_status_out_of_memory:
		return "Not enough memory. Close other applications and try again.";
	case _cache_file_status_tag_cache_overflow:
	case _cache_file_status_file_too_large:
		return "This map exceeds the Custom Edition loader's size limit.";
	case _cache_file_status_opensauce_cache:
		return "This map requires OpenSauce. Use a standard Custom Edition map.";
	case _cache_file_status_unsupported_version:
	case _cache_file_status_compressed_cache:
	case _cache_file_status_bad_signatures:
		return "Install an uncompressed Halo Custom Edition map.";
	case _cache_file_status_bad_file_length:
	case _cache_file_status_file_too_small:
		return "The file size is invalid. Reinstall the complete map.";
	case _cache_file_status_bad_structure_bsp_block:
	case _cache_file_status_bad_structure_bsp_range:
	case _cache_file_status_bad_structure_bsp_header:
	case _cache_file_status_bad_structure_bsp_geometry:
		return "Cannot load level geometry. See debug.txt for details.";
	case _cache_file_status_bad_model_data_range:
	case _cache_file_status_bad_model_part:
		return "Cannot load model geometry. See debug.txt for details.";
	case _cache_file_status_bad_animation_nodes:
		return "Unsupported animation data. See debug.txt for details.";
	case _cache_file_status_bad_shader_type:
		return "Unsupported shader data. See debug.txt for details.";
	default:
		return "Cannot read the map's tags. See debug.txt for details.";
	}
}

/* The dialog has five short lines. Keep the suffix of a versioned name. */
static void load_error_text(char const *name, char const *reason, wchar_t *out)
{
	char text[128];
	char label[25];
	size_t length = strlen(name);
	long i;

	if (length > 24)
		snprintf(label, sizeof(label), "%.10s...%s", name, name + length - 11);
	else
		snprintf(label, sizeof(label), "%s", name);
	snprintf(text, sizeof(text), "CE %.24s - %.80s", label, reason);
	for (i = 0; text[i]; i++)
		out[i] = text[i] >= ' ' && text[i] <= '~' ? text[i] : '?';
	out[i] = 0;
}

/* ---------- public code */

void custom_edition_load_begin(void)
{
	load_error = NULL;
}

boolean custom_edition_load_refuse(char const *reason)
{
	if (!load_error)
		load_error = reason;
	return FALSE;
}

boolean custom_edition_cache_error(enum cache_file_status status, enum resource_map_type resource)
{
	return custom_edition_load_refuse(cache_explanation(status, resource));
}

boolean custom_edition_load_failed(char const *name, boolean network)
{
	wchar_t text[128];
	char const *reason;

	if (!custom_edition_level_name(name))
		return FALSE;
	reason = load_error ? load_error : "Cannot prepare the level. See debug.txt for details.";
	error(_error_silent, "custom edition: refused '%s': %s", name, reason);
	if (halo_server_mode())
		server_director_map_refused(name, reason);
	else
	{
		load_error_text(name + sizeof(CUSTOM_EDITION_LEVEL_NAME_PREFIX) - 1, reason, text);
		display_error_text_when_main_menu_loaded(text);
	}
	load_error = NULL;
	errors_clear();
	/* A receive callback still owns the game and connection until it
	   returns. Queue the abort and menu together before the next input. */
	if (network)
		network_game_abort();
	main_goto_main_menu();
	if (!network)
		main_menu_load();
	return TRUE;
}
