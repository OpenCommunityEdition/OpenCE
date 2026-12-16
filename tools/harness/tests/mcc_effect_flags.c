/*
MCC_EFFECT_FLAGS.C (test)

An MCC map's effects as it loads (mcc_tags.c's mcc_effect_flags): MCC's
must be deterministic (its third flag) and required for gameplay (its
second) become this build's must be deterministic (its second), deleted
when inactive (the first of both) is kept, and nothing else is set; it
answers whether the effect was made deterministic.
test_mcc_effect_flags.py takes the code (under_test.inc).
*/

#include "harness.h"
#include <stdint.h>
#include <string.h>

#include "under_test.inc"

static unsigned char effect[8];
static int made;

/* the flags an effect of MCC's flags has once converted */
static uint32_t converted(uint32_t flags)
{
	memcpy(effect, &flags, 4);
	made = mcc_effect_flags(effect);
	return mcc_word(effect);
}

int main(int argc, char **argv)
{
	char const *case_name = argc > 1 ? argv[1] : "";

	/* Aerowalk's bounce pad (0x4): must be deterministic */
	CASE("deterministic")
	{
		CHECK(converted(0x4) == 0x2, "0x4 became 0x%x", (unsigned)mcc_word(effect));
		CHECK(made, "not made deterministic");
		return 0;
	}
	/* required for gameplay alone, and with must be deterministic: this
	build's must be deterministic, made so only when it was not already */
	CASE("required")
	{
		CHECK(converted(0x2) == 0x2, "0x2 became 0x%x", (unsigned)mcc_word(effect));
		CHECK(!made, "0x2 made deterministic again");
		CHECK(converted(0x6) == 0x2, "0x6 became 0x%x", (unsigned)mcc_word(effect));
		CHECK(!made, "0x6 made deterministic again");
		return 0;
	}
	/* deleted when inactive is the first flag of both, with the others or not */
	CASE("inactive")
	{
		CHECK(converted(0x1) == 0x1, "0x1 became 0x%x", (unsigned)mcc_word(effect));
		CHECK(!made, "0x1 made deterministic");
		CHECK(converted(0x5) == 0x3, "0x5 became 0x%x", (unsigned)mcc_word(effect));
		CHECK(made, "0x5 not made deterministic");
		CHECK(converted(0x0) == 0x0, "0x0 became 0x%x", (unsigned)mcc_word(effect));
		return 0;
	}
	/* flags past MCC's three are not this build's: cleared */
	CASE("unknown")
	{
		CHECK(converted(0xF8) == 0x0, "0xf8 became 0x%x", (unsigned)mcc_word(effect));
		CHECK(converted(0xFC) == 0x2, "0xfc became 0x%x", (unsigned)mcc_word(effect));
		return 0;
	}
	return 0;
}
