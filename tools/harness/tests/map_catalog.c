/*
MAP_CATALOG.C

The catalogue is a text file. A damaged update must leave the last
good copy usable, even when the last row alone is damaged.
*/

#include "harness.h"
#include "map_catalog.h"

#define START "# halo map torrents v1\n# serial 109\n# columns\n"
#define DIGEST "1111111111111111111111111111111111111111111111111111111111111111"
#define OTHER "2222222222222222222222222222222222222222222222222222222222222222"
#define ROW(name, checksum, bytes, digest) name "\t" checksum "\t" bytes "\t262144\t" \
	"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\tblake2b:" digest "\tshare:" DIGEST "\thalomaps:5\n"
#define ONE ROW("Ice_bridge.map", "ABCDEF01", "1000000", DIGEST)
#define PARSE(s) map_catalog_parse(s, sizeof(s) - 1)

int main(int argc, char **argv)
{
	char const *case_name = argc > 1 ? argv[1] : "";
	struct map_catalog *catalog;

	CASE("valid")
	{
		catalog = PARSE(START ONE ROW("sounds.map", "00000000", "832000", OTHER)
			ROW("UI.map", "01234567", "103200", OTHER) ROW("loc.map", "00000000", "920000", OTHER)
			ROW("bitmaps.map", "00000000", "102400", OTHER));
		CHECK(catalog && catalog->serial == 109 && catalog->count == 1, "reserved files");
		CHECK(!strcmp(catalog->maps[0].filename, "Ice_bridge.map") &&
			!strcmp(catalog->maps[0].digest, DIGEST) && catalog->maps[0].bytes == 1000000, "identity");
		free(catalog);
	}
	else CASE("invalid")
	{
		CHECK(!PARSE(START ONE "bogus\n") && !PARSE(START ONE "a.map\t") &&
			!PARSE(START ONE "\0\n") && !PARSE(ONE) && !PARSE(START), "structure");
		CHECK(!PARSE(START ROW("../x.map", "AA00AA00", "100000", OTHER)) &&
			!PARSE(START ROW("d:\\x.map", "AA00AA00", "100000", OTHER)) &&
			!PARSE(START ROW("x.exe", "AA00AA00", "100000", OTHER)), "path");
		CHECK(!PARSE(START ROW("\xc0\x80.map", "AA00AA00", "100000", OTHER)) &&
			!PARSE(START ROW("\xe2\x80\xae.map", "AA00AA00", "100000", OTHER)), "bad label");
		CHECK(!PARSE(START ROW("a.map", "BAD", "300000", OTHER)) &&
			!PARSE(START ROW("a.map", "00000000", "310000", "01")), "bad field");
	}
	else CASE("versions")
	{
		catalog = PARSE(START ONE ROW("Ice_bridge.map", "00000000", "1300000", OTHER)
			ROW("alias.map", "ABCDEF01", "1000000", DIGEST));
		CHECK(catalog && catalog->count == 2 && strcmp(catalog->maps[0].digest, catalog->maps[1].digest),
			"versions or alias");
		free(catalog);
		CHECK(!PARSE(START ONE ROW("alias.map", "ABCDEF01", "1100000", DIGEST)), "conflicting size");
	}
	else CASE("limits")
	{
		CHECK(!map_catalog_parse(START ONE, MAP_CATALOG_BYTES + 1) &&
			!PARSE(START ROW("x.map", "00000000", "42949672961", OTHER)), "overflow");
		CHECK(!PARSE(START ROW("x.map", "00000000", "0", OTHER)) &&
			!PARSE("# halo map torrents v1\n# serial 4294967297\n" ONE), "bounds");
	}
	else return 2;
	return 0;
}
