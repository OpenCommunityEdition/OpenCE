/*
GLOW_SEGMENTS.C (test)

The real get_particle_world_position of source/objects/widgets/glow.c, which
finds the segment of a glow's trail a particle is on: a particle at the
trail's end (its time the total, which the boundary effects give) is on the
last segment, not past it, where the debug build halted on the assert.
test_glow_segments.py takes the structures (config.inc) and the code
(under_test.inc).
*/

#include "harness.h"

#include <math.h>

typedef struct { real alpha, red, green, blue; } real_argb_color;
typedef struct real_matrix4x3 { real scale; real_vector3d forward, left, up; real_point3d position; } real_matrix4x3;

#define PIN(value, low, high) ((value) < (low) ? (low) : (value) > (high) ? (high) : (value))
#define NUMBEROF(array) (sizeof(array) / sizeof((array)[0]))

static int assertions_failed;
#define match_vassert(file, line, condition, message) ((void)(assertions_failed += !(condition)))

#define cross_product3d(a, b, out) ((out)->i = (out)->j = (out)->k = 0.0f)

/* the times the spline was given */
static real spline_times[4];
static real spline_t;
#define nonuniform_cubic_spline_vector3d(out, p0, p1, p2, p3, t0, t1, t2, t3, t) \
	((out)->i = (out)->j = (out)->k = 0.0f, \
	spline_t = (t), spline_times[0] = (t0), spline_times[1] = (t1), spline_times[2] = (t2), spline_times[3] = (t3))

#include "config.inc"
#include "under_test.inc"

static struct glow_datum glow;
static struct glow_particle particle;

/* a glow whose markers are at these times along its trail, in order */
static void trail(
	short count,
	real const *times)
{
	short index;

	memset(&glow, 0, sizeof(glow));
	glow.number_of_markers = count;
	for (index = 0; index < count; index++)
	{
		glow.marker_order[index] = index;
		glow.marker_time_index[index] = times[index];
		glow.markers[index].matrix.position.x = times[index];
	}
	glow.total_time = times[count - 1];
}

/* the segment a particle at a time is on; the assertions it failed in
assertions_failed */
static short segment(
	real t)
{
	memset(&particle, 0, sizeof(particle));
	particle.parent_marker_index = NONE;
	particle.t = t;
	assertions_failed = 0;
	get_particle_world_position(&glow, &particle, 0.0f);
	return particle.parent_marker_index;
}

int main(int argc, char **argv)
{
	char const *case_name = argc > 1 ? argv[1] : "";
	static real const two[] = { 0.0f, 6.0f };
	static real const three[] = { 0.0f, 4.0f, 10.0f };
	static real const five[] = { 0.0f, 1.0f, 2.0f, 3.0f, 4.0f };
	short parent;

	/* a time inside the trail is on the segment it is in, a marker's time
	on the segment it starts */
	CASE("inside")
	{
		trail(3, three);
		parent = segment(0.0f);
		CHECK(parent == 0 && !assertions_failed, "t 0: segment %d, %d assertions failed", parent, assertions_failed);
		parent = segment(2.0f);
		CHECK(parent == 0 && !assertions_failed, "t 2: segment %d, %d assertions failed", parent, assertions_failed);
		parent = segment(4.0f);
		CHECK(parent == 1 && !assertions_failed, "t 4: segment %d, %d assertions failed", parent, assertions_failed);
		parent = segment(7.0f);
		CHECK(parent == 1 && !assertions_failed, "t 7: segment %d, %d assertions failed", parent, assertions_failed);
		return 0;
	}
	/* the end of a trail of two markers is on its one segment */
	CASE("end-two-markers")
	{
		trail(2, two);
		parent = segment(glow.total_time);
		CHECK(!assertions_failed, "a time at the trail's end failed %d assertions", assertions_failed);
		CHECK(parent == 0, "a time at the trail's end on segment %d, not 0", parent);
		return 0;
	}
	/* the end of a trail of three markers is on the second segment, whose
	spline has its middle points */
	CASE("end-three-markers")
	{
		trail(3, three);
		parent = segment(glow.total_time);
		CHECK(!assertions_failed, "a time at the trail's end failed %d assertions", assertions_failed);
		CHECK(parent == 1, "a time at the trail's end on segment %d, not 1", parent);
		CHECK(spline_times[0] == 0.0f && spline_times[1] == 2.0f && spline_times[2] == 4.0f && spline_times[3] == 10.0f,
			"the spline's times %g %g %g %g, not 0 2 4 10",
			spline_times[0], spline_times[1], spline_times[2], spline_times[3]);
		return 0;
	}
	/* the end of a longer trail is on its last segment */
	CASE("end-five-markers")
	{
		trail(5, five);
		parent = segment(glow.total_time);
		CHECK(!assertions_failed, "a time at the trail's end failed %d assertions", assertions_failed);
		CHECK(parent == 3, "a time at the trail's end on segment %d, not 3", parent);
		CHECK(spline_times[0] == 1.0f && spline_times[3] == 4.0f, "the spline from %g to %g, not 1 to 4",
			spline_times[0], spline_times[3]);
		return 0;
	}
	/* a time past the trail's end is on the last segment too */
	CASE("past-end")
	{
		trail(2, two);
		parent = segment(glow.total_time + 0.5f);
		CHECK(!assertions_failed && parent == 0, "a time past the trail's end: segment %d, %d assertions failed",
			parent, assertions_failed);
		return 0;
	}
	CASE("outside-five-markers")
	{
		trail(5, five);
		parent = segment(glow.total_time + 0.5f);
		CHECK(!assertions_failed && parent == 3 && spline_t == glow.total_time,
			"past end: segment %d, time %g, %d assertions failed", parent, spline_t, assertions_failed);
		CHECK(spline_times[0] == 1.0f && spline_times[3] == 4.0f, "wrong final spline");
		parent = segment(-0.5f);
		CHECK(!assertions_failed && parent == 0 && spline_t == 0.0f,
			"before start: segment %d, time %g, %d assertions failed", parent, spline_t, assertions_failed);
		return 0;
	}
	fprintf(stderr, "unknown case: %s\n", case_name);
	return 2;
}
