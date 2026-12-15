/*
CUSTOM_EDITION_EFFECT_FLAGS.C (test)

A Custom Edition map's effects as it loads (cache_file_formats.c's
effect_flags_convert): Halo PC's must be deterministic (its third flag) and
required for gameplay (its second) become this build's must be
deterministic (its second), deleted when inactive (the first of both) is
kept, and nothing else is set; the report counts those made deterministic.
test_custom_edition_effect_flags.py takes the code (under_test.inc).
*/

#include "harness.h"
#include <stdint.h>

struct custom_edition_conversion_report
{
	int32_t effects_made_deterministic;
};
#include "under_test.inc"

static uint8_t effect[8];
static struct custom_edition_conversion_report report;

/* the flags an effect of Halo PC's flags has once converted */
static uint32_t converted(uint32_t flags)
{
	write_u32(effect, flags);
	effect_flags_convert(effect, &report);
	return read_u32(effect);
}

int main(int argc, char **argv)
{
	char const *case_name = argc > 1 ? argv[1] : "";

	/* a frag grenade's explosion (0x4 in every Custom Edition map, 0x2 in
	the Xbox's): must be deterministic */
	CASE("deterministic")
	{
		report.effects_made_deterministic = 0;
		CHECK(converted(0x4) == 0x2, "0x4 became 0x%x", (unsigned)read_u32(effect));
		CHECK(report.effects_made_deterministic == 1, "%d counted", (int)report.effects_made_deterministic);
		return 0;
	}
	/* required for gameplay alone, and with must be deterministic: this
	build's must be deterministic, counted only when it was not already */
	CASE("required")
	{
		report.effects_made_deterministic = 0;
		CHECK(converted(0x2) == 0x2, "0x2 became 0x%x", (unsigned)read_u32(effect));
		CHECK(converted(0x6) == 0x2, "0x6 became 0x%x", (unsigned)read_u32(effect));
		CHECK(report.effects_made_deterministic == 0, "%d counted", (int)report.effects_made_deterministic);
		return 0;
	}
	/* deleted when inactive is the first flag of both, with the others or not */
	CASE("inactive")
	{
		report.effects_made_deterministic = 0;
		CHECK(converted(0x1) == 0x1, "0x1 became 0x%x", (unsigned)read_u32(effect));
		CHECK(converted(0x5) == 0x3, "0x5 became 0x%x", (unsigned)read_u32(effect));
		CHECK(converted(0x0) == 0x0, "0x0 became 0x%x", (unsigned)read_u32(effect));
		CHECK(report.effects_made_deterministic == 1, "%d counted", (int)report.effects_made_deterministic);
		return 0;
	}
	/* flags past Halo PC's three are not this build's: cleared */
	CASE("unknown")
	{
		CHECK(converted(0xF8) == 0x0, "0xf8 became 0x%x", (unsigned)read_u32(effect));
		CHECK(converted(0xFC) == 0x2, "0xfc became 0x%x", (unsigned)read_u32(effect));
		return 0;
	}
	return 0;
}
