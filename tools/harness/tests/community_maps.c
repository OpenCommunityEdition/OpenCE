/*
COMMUNITY_MAPS.C

Two independent sources offer the same title. Only one version is installed.
*/

#include "harness.h"
#include "community_maps.h"

int main(int argc, char **argv)
{
	char const *case_name = argc > 1 ? argv[1] : "";
	struct community_catalogue catalogue = { 0 };
	struct community_filter filter = { 0 };
	short i;
	struct community_map entries[] = {
		{ 1, "arena", "2", L"Arena", L"Anne", L"", L"4-8", 300, 0, 0, NONE, "" },
		{ 2, "arena", "2", L"Arena", L"Sam", L"", L"4-8", 200, 0, 1, NONE, "Friday" },
		{ 2, "arena", "3", L"Arena", L"Sam", L"", L"4-8", 100, 0, 0, NONE, "" },
		{ 1, "beach", "1", L"A beach", L"Anne", L"", NULL, 0, 1, 1, NONE, "" },
	};

	CHECK(community_catalogue_create(&catalogue, 4), "create");
	CHECK(community_source(&catalogue, "a", L"First") == 1 &&
		community_source(&catalogue, "b", L"Second") == 2, "sources");
	for (i = 0; i < 4; i++)
		CHECK(community_add(&catalogue, &entries[i]), "insert");
	community_filter_apply(&catalogue, &filter);
	CASE("identity")
	{
		filter.source = 2;
		community_filter_apply(&catalogue, &filter);
		CHECK(catalogue.matches == 2 && community_selected(&catalogue)->source == 2, "source mixed");
		community_move(&catalogue, 1, 3, FALSE, TRUE);
		filter.sort = COMMUNITY_SMALLEST;
		community_filter_apply(&catalogue, &filter);
		CHECK(!catalogue.chosen && !strcmp(community_selected(&catalogue)->version, "3"), "version changed");
		filter.show = COMMUNITY_INSTALLED;
		community_filter_apply(&catalogue, &filter);
		CHECK(catalogue.matches == 1 && !strcmp(community_selected(&catalogue)->folder, "Friday"), "wrong copy");
	}
	else CASE("filter")
	{
		filter.sort = COMMUNITY_NAME;
		community_filter_apply(&catalogue, &filter);
		CHECK(catalogue.chosen == 1 && catalogue.results[0]->campaign, "stable selection");
		strcpy(filter.query, "aNNe");
		filter.category = COMMUNITY_CAMPAIGN;
		community_filter_apply(&catalogue, &filter);
		CHECK(catalogue.matches == 1 && community_selected(&catalogue)->campaign, "author");
		filter.show = COMMUNITY_AVAILABLE;
		community_filter_apply(&catalogue, &filter);
		CHECK(!community_selected(&catalogue), "no results");
		community_move(&catalogue, -1, 3, TRUE, TRUE);
		CHECK(!catalogue.chosen, "empty page");
		filter.category = COMMUNITY_MULTIPLAYER;
		strcpy(filter.query, "rEn");
		community_filter_apply(&catalogue, &filter);
		CHECK(catalogue.matches == 2, "name");
	}
	else CASE("pages")
	{
		community_move(&catalogue, -1, 3, TRUE, TRUE);
		CHECK(catalogue.chosen == 3 && community_first(&catalogue, 3) == 1, "last group");
		community_move(&catalogue, 1, 3, TRUE, TRUE);
		CHECK(!catalogue.chosen, "next group");
		community_move(&catalogue, -2, 5, FALSE, FALSE);
		CHECK(!catalogue.chosen, "wheel");
		community_move(&catalogue, -1, 5, FALSE, TRUE);
		CHECK(catalogue.chosen == 3 && !community_first(&catalogue, 5), "previous");
	}
	else CASE("bounds")
	{
		CHECK(!community_add(&catalogue, &entries[0]), "too many entries");
		CHECK(community_catalogue_create(&catalogue, 1), "recreate");
		CHECK(!community_add(&catalogue, &entries[0]), "unknown source");
		CHECK(!community_source(&catalogue, "", L"First"), "empty source");
		CHECK(community_source(&catalogue, "a", L"First") == 1 &&
			community_source(&catalogue, "a", L"Alias") == 1, "duplicate source");
		entries[0].version = NULL;
		CHECK(!community_add(&catalogue, &entries[0]), "missing version");
		entries[0].version = "1";
		entries[0].picture = 5;
		strcpy(entries[0].folder, "../maps");
		CHECK(community_add(&catalogue, &entries[0]) && catalogue.entries[0].picture == NONE &&
			!catalogue.entries[0].folder[0], "nonlocal entry supplied local files");
		community_catalogue_free(&catalogue);
		CHECK(!community_selected(&catalogue) && !catalogue.entries, "released");
		CHECK(!community_catalogue_create(&catalogue, -1) &&
			!community_catalogue_create(&catalogue, COMMUNITY_MAP_LIMIT + 1), "limit");
		CHECK(community_catalogue_create(&catalogue, 16384 + 8192 + 1024) &&
			catalogue.capacity == 25600, "full index alongside both local lists");
		CHECK(community_catalogue_create(&catalogue, 0), "empty");
		community_filter_apply(&catalogue, &filter);
		CHECK(!community_selected(&catalogue), "absent");
	}
	else return 2;
	community_catalogue_free(&catalogue);
	return 0;
}
