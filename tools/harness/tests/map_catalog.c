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
	else CASE("hints")
	{
		const char ce[] = "<tr><td><a href=\"/maps/Ice_Bridge.zip\">Ice</a></td><td>CE</td><td>Multiplayer</td></tr>\n";
		char rows[512];

		catalog = PARSE(START ONE);
		snprintf(rows, sizeof(rows), "%s</table>", ce);
		CHECK(!map_catalog_supplement(catalog, rows, strlen(rows), MAP_HALONET) && !*catalog->maps->zip_hint,
			"unsigned hints");
		catalog->authenticated = 1;
		CHECK(map_catalog_supplement(catalog, rows, strlen(rows), MAP_HALONET) &&
			!strcmp(catalog->maps->zip_hint, "Ice_Bridge.zip") && !catalog->maps->in_halonet &&
			!*catalog->maps->halonet && catalog->maps->category == MAP_UNKNOWN, "inferred attribution");
		snprintf(rows, sizeof(rows), "%s%s</table>", ce, ce);
		map_catalog_supplement(catalog, rows, strlen(rows), MAP_HALONET);
		CHECK(!*catalog->maps->zip_hint, "duplicate hints");
		snprintf(rows, sizeof(rows), "%s</table>", ce);
		memcpy(strstr(rows, ">CE<"), ">PC<", 4);
		CHECK(!map_catalog_supplement(catalog, rows, strlen(rows), MAP_HALONET) && !*catalog->maps->zip_hint,
			"other format");
		free(catalog);

		catalog = PARSE(START ONE ROW("ice_bridge.map", "ABCDEF01", "1000000", OTHER));
		catalog->authenticated = 1;
		snprintf(rows, sizeof(rows), "%s</table>", ce);
		CHECK(!map_catalog_supplement(catalog, rows, strlen(rows), MAP_HALONET) &&
			!*catalog->maps[0].zip_hint && !*catalog->maps[1].zip_hint, "ambiguous hint");
		free(catalog);
		catalog = PARSE(START ONE ROW("other.map", "ABCDEF01", "1000000", OTHER));
		catalog->authenticated = 1;
		strcpy(catalog->maps[1].halonet, "Ice_Bridge.zip");
		CHECK(map_catalog_supplement(catalog, rows, strlen(rows), MAP_HALONET) &&
			catalog->maps[1].in_halonet && catalog->maps[1].category == MAP_MULTIPLAYER &&
			!*catalog->maps->zip_hint, "hint masked an explicit reference");
		free(catalog);
	}
	else CASE("metadata")
	{
		char archive[] = "<h2 id=\"sid8\">Custom Single Player Maps <span>\n"
			"<div class=\"card\" data-t=\"wrong\"><a href=\"html/5.html\"><img loading=lazy src=\"img/lg/ice.jpg\"></a>"
			"<div class=\"b\"><a href=\"html/5.html\"><b>Island &amp; Ice</b></a><div class=\"muted\">Author &lt;A&gt; &middot; date</div></div></div>\n</html>";
		char detail[] = "<a href=\"../saved/5.html\">saved page</a>\n<h2>Description</h2><p>Ice &amp; snow.</p>\n";
		char hn[] = "<tr><td><a href=\"/maps/Ice%20Bridge.zip\">Island</a></td><td>CE</td><td>Multiplayer</td></tr>\n</table><script>";
		char description[80];

		catalog = PARSE(START ONE);
		CHECK(catalog && catalog->maps[0].halomaps == 5, "dropped archive reference");
		CHECK(!map_catalog_supplement(catalog, archive, strlen(archive) - 1, MAP_ARCHIVE) &&
			!catalog->maps[0].archived, "partial catalogue");
		CHECK(map_catalog_supplement(catalog, archive, strlen(archive), MAP_ARCHIVE) == strlen(archive), "card");
		CHECK(!strcmp(catalog->maps[0].display, "Island & Ice") && !strcmp(catalog->maps[0].creator, "Author <A>") &&
			!strcmp(catalog->maps[0].image, "ice.jpg") && catalog->maps[0].category == MAP_SOLO, "by archive id");
		CHECK(map_archive_description(detail, strlen(detail), 5, description, sizeof(description)) &&
			!strcmp(description, "Ice & snow."), "description");
		CHECK(!map_archive_description(detail, strlen(detail), 6, description, sizeof(description)), "wrong page");
		strcpy(catalog->maps[0].halonet, "Ice Bridge.zip");
		CHECK(!map_catalog_supplement(catalog, hn, strlen(hn) - 9, MAP_HALONET) &&
			!catalog->maps[0].in_halonet, "partial table");
		CHECK(map_catalog_supplement(catalog, hn, strlen(hn), MAP_HALONET) == strlen(hn) - 8 &&
			catalog->maps[0].category == MAP_UNKNOWN, "contradictory categories");
		CHECK(!map_image_name("../x.jpg") && !map_image_name("%2e%2e%2fx.jpg") &&
			!map_image_name("//elsewhere/x.jpg") && !map_image_name("x.jpg?q") && !map_image_name("x.gif") &&
			map_image_name("Ice_%281%29.PNG"), "unsafe artwork");
		free(catalog);

		catalog = PARSE(START ONE ROW("alt.map", "ABCDEF01", "1000000", OTHER));
		CHECK(catalog && catalog->count == 2, "two different digests");
		strcpy(catalog->maps[0].halonet, "Ice Bridge.zip");
		strcpy(catalog->maps[1].halonet, "Ice Bridge.zip");
		CHECK(!map_catalog_supplement(catalog, archive, strlen(archive), MAP_ARCHIVE) &&
			!map_catalog_supplement(catalog, hn, strlen(hn), MAP_HALONET) &&
			!catalog->maps[0].archived && !catalog->maps[1].archived && !catalog->maps[0].in_halonet &&
			!catalog->maps[1].in_halonet, "ambiguous archive");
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
		CHECK(!catalog->maps[0].shared_name && catalog->maps[1].shared_name, "discarded alias hid shared URL");
		CHECK(map_listing_matches(catalog->maps, 1000000, DIGEST) &&
			!map_listing_matches(catalog->maps, 1000001, DIGEST) &&
			!map_listing_matches(catalog->maps, 1000000, OTHER), "wrong file contents");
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
