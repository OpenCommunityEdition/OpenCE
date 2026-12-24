#include "harness.h"
#include <wchar.h>

#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define PIN(x, low, high) MAX(low, MIN(high, x))

typedef struct { short x0, y0, x1, y1; } rectangle2d;

/* Ten pixels per letter make the heading widths predictable. */
static void draw_unicode_string_compute_bounds(rectangle2d const *bounds, wchar_t const *text,
	rectangle2d *ink, rectangle2d *cursor)
{
	ink->x1 = (short)(10 * wcslen(text));
}

#include "under_test.inc"

int main(int argc, char **argv)
{
	char const *case_name = argv[1];
	rectangle2d bounds = { 0, 0, 640, 480 };
	rectangle2d row;
	short width = scoreboard_column_width(TRUE, 640, L"Score", L"Kills", L"Deaths");

	CASE("stock")
	{
		scoreboard_fit_columns(640, width, 20);
		width = scoreboard_column_width(FALSE, 640, L"", L"", L"");
		CHECK(width == 340 && scoreboard_layout.scale == 0.75f, "ordinary layout after a narrow game");
		CHECK(!scoreboard_layout.kills_width && !scoreboard_layout.deaths_width, "extra tabs");
	}
	CASE("campaign")
	{
		short campaign_width = scoreboard_column_width(TRUE, 640, NULL, L"Kills", L"Deaths");

		CHECK(!scoreboard_layout.score_width && campaign_width == width - 68 + SCOREBOARD_SCORE_WIDTH,
			"campaign width includes a score");
		CHECK(scoreboard_layout.kills_width && scoreboard_layout.deaths_width, "no kills and deaths");
		CHECK(scoreboard_layout.name_width == SCOREBOARD_NAME_WIDTH + SCOREBOARD_SCORE_WIDTH, "long name clipped");
		scoreboard_column_width(FALSE, 640, NULL, L"", L"");
		CHECK(scoreboard_layout.name_width == SCOREBOARD_NAME_WIDTH, "stock name column widened");
	}
	CASE("wide")
	{
		scoreboard_fit_columns(854, width, 20);
		CHECK(scoreboard_layout.scale == 0.75f, "widescreen shrank");
	}
	CASE("narrow")
	{
		long rows = scoreboard_row_count(&bounds, 20, 1);

		scoreboard_fit_columns(640, width, 20);
		CHECK((2 * width + 20) * scoreboard_layout.scale <= 640, "two columns clipped");
		CHECK(scoreboard_layout.scale >= 0.6f && scoreboard_row_count(&bounds, 20, 1) >= rows, "lost rows");
		scoreboard_rectangle(&row, 0, 80, 20, width + 20, width, 2, 1);
		CHECK(row.x0 > 320 && row.x1 <= 640 && row.y0 > 100 && row.y1 < 130, "wrong row");
		CHECK(scoreboard_point_in(&row, row.x1 - 1, row.y1 - 1), "last pixel missed");
		CHECK(!scoreboard_point_in(&row, row.x1, row.y0) && !scoreboard_point_in(&row, row.x0, row.y1), "edge overlaps");
	}
	CASE("translated")
	{
		width = scoreboard_column_width(TRUE, 640, L"Punkte", L"Eliminierungen", L"Eliminados");
		CHECK(scoreboard_layout.kills_width >= 140 && scoreboard_layout.deaths_width >= 100, "headings overlap");
		scoreboard_fit_columns(640, width, 20);
		CHECK(width * scoreboard_layout.scale < 640 && (2 * width + 20) * scoreboard_layout.scale > 640,
			"long headings should fit one column");
	}
	CASE("overflow")
	{
		width = scoreboard_column_width(TRUE, 640, L"", L"012345678901234567890123456789012345678901234567890123456789", L"");
		CHECK(width == 340 && !scoreboard_layout.kills_width, "oversized heading clipped");
	}
	CASE("scroll")
	{
		CHECK(scoreboard_scroll_position(0, 1, 0, 12, 128) == 3, "wheel");
		CHECK(scoreboard_scroll_position(3, 0, 1, 12, 128) == 15, "page down");
		CHECK(scoreboard_scroll_position(3, 0, -1, 12, 128) == 0, "page up past first");
		CHECK(scoreboard_scroll_position(110, 0, 1, 12, 128) == 116, "last page");
		CHECK(scoreboard_scroll_position(3, 1, 0, 12, 5) == 0, "short list");
	}
	return 0;
}
