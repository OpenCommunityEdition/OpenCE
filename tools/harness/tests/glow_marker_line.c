/*
GLOW_MARKER_LINE.C (test)

The real get_particle_world_position of source/objects/widgets/glow.c, with
its real spline: a particle of a glow with two or three markers on a straight
line is on that line, whatever the markers' y and z are, and is moved off it
along the markers' up vector. The original added the marker's y to the z of
the points and up vectors it puts between the markers.
test_glow_marker_line.py takes the structures (config.inc) and the code
(under_test.inc).
*/

#include "harness.h"

#include <math.h>

typedef struct { real alpha, red, green, blue; } real_argb_color;
typedef struct real_matrix4x3 { real scale; real_vector3d forward, left, up; real_point3d position; } real_matrix4x3;

#define PIN(value, low, high) ((value) < (low) ? (low) : (value) > (high) ? (high) : (value))
#define NUMBEROF(array) (sizeof(array) / sizeof((array)[0]))
#define match_vassert(file, line, condition, message) CHECK(condition, "%s", #condition)

#include "config.inc"
#include "under_test.inc"

#define HALF_PI 1.57079637f

/* a line far from the world's origin, its y and z far apart */
static real_point3d const line_start = { 3.0f, 50.0f, 10.0f };
static real_vector3d const line_direction = { 1.0f, -2.0f, 0.5f };
/* the markers' up vector, its y and z apart */
static real_vector3d const marker_up = { 0.0f, 0.6f, -0.8f };

static struct glow_datum glow;

/* a glow whose markers are at these times along the line, in order */
static void line(
	short count,
	real const *times)
{
	short index;

	memset(&glow, 0, sizeof(glow));
	glow.number_of_markers = count;
	for (index = 0; index < count; index++)
	{
		real_matrix4x3 *matrix = &glow.markers[index].matrix;

		glow.marker_order[index] = index;
		glow.marker_time_index[index] = times[index];
		matrix->position.x = line_start.x + line_direction.i * times[index];
		matrix->position.y = line_start.y + line_direction.j * times[index];
		matrix->position.z = line_start.z + line_direction.k * times[index];
		matrix->forward.i = 1.0f;
		matrix->up = marker_up;
	}
	glow.total_time = times[count - 1];
}

/* particles from one time up to another, on the line and one unit up from it */
static void check(
	real first,
	real last)
{
	short step;
	short up;

	for (step = 0; step < 8; step++)
	{
		for (up = 0; up < 2; up++)
		{
			struct glow_particle particle;
			real x, y, z;

			memset(&particle, 0, sizeof(particle));
			particle.t = first + (last - first) * step / 8.0f;
			particle.initial_angle = HALF_PI;
			particle.distance_to_object = up;
			get_particle_world_position(&glow, &particle, 0.0f);
			x = line_start.x + line_direction.i * particle.t + marker_up.i * up;
			y = line_start.y + line_direction.j * particle.t + marker_up.j * up;
			z = line_start.z + line_direction.k * particle.t + marker_up.k * up;
			CHECK(fabs(particle.position.x - x) < 0.001 && fabs(particle.position.y - y) < 0.001 &&
				fabs(particle.position.z - z) < 0.001,
				"t %g, %d up: at %g %g %g, not %g %g %g", particle.t, up,
				particle.position.x, particle.position.y, particle.position.z, x, y, z);
		}
	}
}

int main(int argc, char **argv)
{
	char const *case_name = argc > 1 ? argv[1] : "";
	static real const two[] = { 0.0f, 6.0f };
	static real const three[] = { 0.0f, 4.0f, 10.0f };
	static real const five[] = { 0.0f, 1.0f, 2.0f, 3.0f, 4.0f };

	CASE("two-markers")
	{
		line(2, two);
		check(0.0f, 6.0f);
		return 0;
	}
	CASE("three-markers-first")
	{
		line(3, three);
		check(0.0f, 4.0f);
		return 0;
	}
	CASE("three-markers-second")
	{
		line(3, three);
		check(4.0f, 10.0f);
		return 0;
	}
	/* a longer trail's points are all markers' */
	CASE("five-markers")
	{
		line(5, five);
		check(0.0f, 4.0f);
		return 0;
	}
	fprintf(stderr, "unknown case: %s\n", case_name);
	return 2;
}
