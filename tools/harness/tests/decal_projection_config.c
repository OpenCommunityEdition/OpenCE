/* The configuration of the three decal projection modes and migration from the boolean. */
#include "harness.h"
#include <ctype.h>

#include "types.inc"

enum { TOML_UNKNOWN, TOML_BOOLEAN, TOML_STRING, TOML_INT64, TOML_FP64 };
typedef struct
{
	int type, lineno;
	union { int boolean; const char *s; long long int64; double fp64; } u;
} toml_datum_t;

static toml_datum_t projection, legacy;
static toml_datum_t toml_seek(toml_datum_t table, const char *name)
{
	(void)table;
	if (!strcmp(name, "display.decal_projection"))
		return projection;
	if (!strcmp(name, "display.decals_on_more_surfaces"))
		return legacy;
	return (toml_datum_t){0};
}

#include "setting.inc"
#define NUMBER_OF_CONFIG_SETTINGS (sizeof(config_settings) / sizeof(config_settings[0]))
#define CONFIG_PLATFORM _platform_all
static struct config_value config_values[NUMBER_OF_CONFIG_SETTINGS];
#define platform_log(...) ((void)0)
static int recomplauncher_managed(void) { return 0; }

static const char *new_environment, *old_environment;
static const char *fixture_getenv(const char *name)
{
	if (!strcmp(name, "HALO_DECAL_PROJECTION"))
		return new_environment;
	if (!strcmp(name, "HALO_DECALS_ON_MORE_SURFACES"))
		return old_environment;
	return NULL;
}
#define getenv fixture_getenv
static const char *config_environment_file(const struct config_setting *setting)
{
	(void)setting;
	return NULL;
}
static unsigned long revision;
static unsigned long config_changes(void)
{
	return revision;
}
static const char *config_string(const char *name)
{
	CHECK(!strcmp(name, config_settings[0].name), "wrong config setting");
	return config_values[0].string;
}

static long diagnostic_mode;
static int config_boolean(const char *name)
{
	CHECK(!strcmp(name, "debug.decals_verbose"), "wrong impact log setting");
	return 1;
}
static long config_integer(const char *name)
{
	CHECK(!strcmp(name, "debug.advanced_decals"), "wrong diagnostic mode setting");
	return diagnostic_mode;
}

#include "under_test.inc"

int main(int argc, char **argv)
{
	const char *case_name = argc > 1 ? argv[1] : "";
	toml_datum_t table = {0};
	const char *old_file = "[display]\ndecals_on_more_surfaces = true\n";
	struct config_value *value = &config_values[0];
	const struct config_setting *setting = &config_settings[0];
	char *updated;

	CHECK(!strcmp(setting->default_value, "\"classic\""), "new installations must remain Classic");
	value->string = strdup("classic");
	CASE("legacy")
	{
		legacy.type = TOML_BOOLEAN;
		legacy.u.boolean = 1;
		config_set_from_file(value, setting, table);
		CHECK(!strcmp(value->string, "basic"), "legacy true not migrated in memory");
		updated = config_add_missing(old_file, table);
		CHECK(updated && strstr(updated, "decal_projection = \"basic\"") &&
			strstr(updated, "decals_on_more_surfaces = true"), "legacy true not persisted as Basic");
		free(updated);

		legacy.u.boolean = 0;
		free(value->string);
		value->string = strdup("classic");
		config_set_from_file(value, setting, table);
		CHECK(!strcmp(value->string, "classic"), "legacy false did not remain Classic");
		updated = config_add_missing("[display]\ndecals_on_more_surfaces = false\n", table);
		CHECK(updated && strstr(updated, "decal_projection = \"classic\""), "legacy false not persisted as Classic");
		free(updated);

		legacy.u.boolean = 1;
		projection.type = TOML_STRING;
		projection.u.s = "advanced";
		config_set_from_file(value, setting, table);
		CHECK(!strcmp(value->string, "advanced"), "old boolean overrode explicit new mode");
		CHECK(!config_add_missing("[display]\ndecal_projection = \"advanced\"\n", table),
			"explicit mode overwritten");
	}
	else CASE("environment")
	{
		old_environment = "true";
		CHECK(!strcmp(config_environment(setting), "basic"), "legacy environment true not migrated");
		old_environment = "false";
		CHECK(!strcmp(config_environment(setting), "classic"), "legacy environment false not migrated");
		old_environment = "true";
		new_environment = "advanced";
		CHECK(!strcmp(config_environment(setting), "advanced"), "old environment overrode new environment");
		new_environment = "classic";
		CHECK(!strcmp(config_environment(setting), "classic"), "explicit Classic environment overridden");
	}
	else CASE("diagnostics")
	{
		CHECK(halo_decals_verbose(), "verbose logging ignored");
		for (diagnostic_mode = 0; diagnostic_mode <= 3; diagnostic_mode++)
			CHECK(halo_advanced_decal_debug_mode() == diagnostic_mode, "wrong diagnostic mode");
		diagnostic_mode = 65537;
		CHECK(!halo_advanced_decal_debug_mode(), "large mode wrapped into triangle display");
		diagnostic_mode = -1;
		CHECK(!halo_advanced_decal_debug_mode(), "negative mode enabled diagnostics");
	}
	else CASE("live")
	{
		CHECK(halo_decal_projection_mode() == _decal_projection_classic, "Classic enabled object decals");
		free(value->string);
		value->string = strdup("basic");
		revision++;
		CHECK(halo_decal_projection_mode() == _decal_projection_basic, "Basic disabled object decals");
		free(value->string);
		value->string = strdup("Advanced");
		revision++;
		CHECK(halo_decal_projection_mode() == _decal_projection_advanced, "Advanced mode was not selected");
		free(value->string);
		value->string = strdup("invalid");
		revision++;
		CHECK(halo_decal_projection_mode() == _decal_projection_classic, "unknown mode enabled object decals");
		free(value->string);
		value->string = strdup("classic");
		revision++;
		CHECK(halo_decal_projection_mode() == _decal_projection_classic, "switch to Classic did not disable decals");
	}
	else
		return 2;
	free(value->string);
	return 0;
}
