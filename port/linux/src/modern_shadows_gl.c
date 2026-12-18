/* Feature-owned point-light depth maps. No stock render target or shader is
   modified. GLES has no shadow resources or shader variants. */
#include "modern_shadows.h"
#include "xgpu.h"
#include <stddef.h>
#include <string.h>

#ifndef HALO_GLES
#include "../game/map_loading.h"
#include <math.h>
#include <stdio.h>
enum { SHADOW_MESHES = 2048, SHADOW_DRAWS = 256, SUN_DRAWS = 2 * SHADOW_DRAWS,
	SHADOW_BYTES = 32 * 1024 * 1024, SHADOW_NODES = 64 };
static struct shadow_mesh
{
	GLuint vertices, indices, array;
	int count, bounded, model;
	int handoff_nodes;
	GLuint handoff_alpha;
	unsigned int nodes[2];
	float minimum[3], maximum[3];
} meshes[SHADOW_MESHES];
static struct
{
	int mesh, nodes, views, faces, sun_detail, distant;
	unsigned long opacity_serial;
	float sort_depth, camouflage;
	float matrices[SHADOW_NODES * 16], uv_transform[8];
	GLuint alpha;
} draws[SUN_DRAWS];
static int mesh_count, draw_count, mesh_bytes, failed, soft_filter, resource_failed;
/* Keep exact pose data for small shared faces. A larger batch draws as usual. */
enum { SHADOW_FACE_NODES = 2 * SHADOW_NODES };
enum { SHADOW_QUERY_UNKNOWN, SHADOW_QUERY_PENDING, SHADOW_QUERY_HIDDEN, SHADOW_QUERY_VISIBLE };
struct shadow_face
{
	GLuint query;
	int count, cutouts;
	struct { int mesh, nodes, opaque; } parts[SHADOW_FACE_NODES];
	float matrices[SHADOW_FACE_NODES * 16];
};
enum { SHADOW_NEARBY = 32 };
struct shadow_enclosure
{
	GLuint query;
	int count, state;
	struct { int mesh, faces; float pose[16]; } parts[SHADOW_NEARBY];
};
struct shadow_rect
{
	int left, bottom, right, top;
};
/* The view cube can outlive a window that did not need it. Remember the
   projection and casters from the last time we actually wrote that cube. */
struct shadow_view
{
	int valid, count;
	float light[4];
	struct { int mesh, faces; float pose[16]; } solid[SHADOW_DRAWS];
	struct shadow_rect moving[6];
};
static struct shadow_map
{
	GLuint depth_cube[2];
	float light[4];
	int valid, view_map;
	struct shadow_face faces[6];
	struct shadow_view view;
	struct shadow_enclosure enclosure;
	int tracked_faces;
	unsigned int clear_faces, view_clear_faces;
} maps[MODERN_SHADOW_LIGHTS];
static struct shadow_map *map = &maps[0];
static GLuint framebuffer, program, vao, alpha_sampler;
static GLint light_uniform, face_uniform, bones_uniform, alpha_uniform, uv_uniform;
static GLuint opaque_program;
static GLint opaque_light, opaque_face, opaque_bones;
static int drawing;
static int environment_drawing;
static int shadow_size;
extern long halo_shadow_resolution_scale(void);

/* A blend of two transformed vertices stays in the union's bounding box.
   Retaining all used bones makes this conservative for animated models too. */
static void mesh_bounds(struct shadow_mesh *mesh, const struct modern_shadow_vertex *vertices, int count)
{
	int i, axis, node;
	mesh->nodes[0] = mesh->nodes[1] = 0;
	mesh->bounded = 0;
	for (i = 0; i < count; i++)
	{
		const struct modern_shadow_vertex *v = &vertices[i];
		if (!(v->weight >= 0 && v->weight <= 1)) return;
		for (axis = 0; axis < 3; axis++)
		{
			float p = v->position[axis];
			if (!(p > -1.e30f && p < 1.e30f)) return;
			if (!i || p < mesh->minimum[axis]) mesh->minimum[axis] = p;
			if (!i || p > mesh->maximum[axis]) mesh->maximum[axis] = p;
		}
		for (axis = 0; axis < 2; axis++)
		{
			if (!(v->nodes[axis] >= 0 && v->nodes[axis] < SHADOW_NODES)) return;
			node = (int)v->nodes[axis];
			if ((axis ? 1.f - v->weight : v->weight) > 0)
				mesh->nodes[node / 32] |= 1U << (node % 32);
		}
	}
	mesh->bounded = count > 0;
}

/* Bounds of all posed mesh nodes relative to origin, including the
   rounding margin used by the point-light and fixture projections. */
static int posed_mesh_bounds_with_error(const struct shadow_mesh *mesh,const float *matrices,int count,
	const float origin[3], float minimum[3], float maximum[3], float *error)
{
	int node, axis, j, first = 1;
	if (!mesh->bounded) return 0;
	for (node = 0; node < SHADOW_NODES; node++)
	{
		const float *m;
		if (!(mesh->nodes[node / 32] & (1U << (node % 32)))) continue;
		if (node >= count) return 0;
		m = matrices + node * 16;
		if (m[3] != 0 || m[7] != 0 || m[11] != 0 || m[15] != 1) return 0;
		for (axis = 0; axis < 3; axis++)
		{
			float low = m[12 + axis], high = low, margin;
			float magnitude = low < 0 ? -low : low;
			for (j = 0; j < 3; j++)
			{
				float a = m[j * 4 + axis] * mesh->minimum[j];
				float b = m[j * 4 + axis] * mesh->maximum[j];
				if (error) magnitude += (a < 0 ? -a : a) + (b < 0 ? -b : b);
				low += a < b ? a : b;
				high += a > b ? a : b;
			}
			if (!(low > -1.e30f && high < 1.e30f)) return 0;
			/* Include cancelling transform terms when proving separation. */
			if (error && magnitude * .0001f > *error) *error = magnitude * .0001f;
			margin = .0001f * (1.f + (low < 0 ? -low : low) + (high < 0 ? -high : high));
			low -= origin[axis] + margin;
			high -= origin[axis] - margin;
			if (first || low < minimum[axis]) minimum[axis] = low;
			if (first || high > maximum[axis]) maximum[axis] = high;
		}
		first = 0;
	}
	return !first;
}

static int posed_mesh_bounds(const struct shadow_mesh *mesh, const float *matrices, int count,
	const float origin[3], float minimum[3], float maximum[3])
{
	return posed_mesh_bounds_with_error(mesh, matrices, count, origin, minimum, maximum, NULL);
}

static int mesh_faces(const struct shadow_mesh *mesh, const float *matrices, int count,
	const float light[4], float *sort_depth, int *distant)
{
	float minimum[3], maximum[3], distance = 0.f, error = 0.f;
	int axis, j, face, faces = 0;
	*sort_depth = 0.f;
	*distant = -1;
	if (!posed_mesh_bounds_with_error(mesh, matrices, count, light, minimum, maximum, &error)) return 63;
	*distant = 0;
	for (axis = 0; axis < 3; axis++)
	{
		float d = minimum[axis] > 0 ? minimum[axis] : maximum[axis] < 0 ? -maximum[axis] : 0;
		/* The largest cube depth bounds this caster from the light on every face. */
		float depth = maximum[axis] > -minimum[axis] ? maximum[axis] : -minimum[axis];
		if (depth > *sort_depth) *sort_depth = depth;
		if (d > .5f + error) *distant = 1;
		distance += d * d;
	}
	if (distance > light[3] * light[3]) return 0;
	for (face = 0; face < 6; face++)
	{
		float depth;
		axis = face / 2;
		depth = face & 1 ? -minimum[axis] : maximum[axis];
		if (depth < .00001f) continue;
		for (j = 0; j < 3; j++)
			if (j != axis && (depth + maximum[j] < 0 || depth - minimum[j] < 0)) break;
		if (j == 3) faces |= 1 << face;
	}
	return faces;
}

static void release_maps(void)
{
	int i, face;
	for (i = 0; i < MODERN_SHADOW_LIGHTS; i++)
	{
		if (maps[i].enclosure.query) glDeleteQueries(1, &maps[i].enclosure.query);
		if (maps[i].depth_cube[0] || maps[i].depth_cube[1]) glDeleteTextures(2, maps[i].depth_cube);
		for (face = 0; face < 6; face++)
			if (maps[i].faces[face].query) glDeleteQueries(1, &maps[i].faces[face].query);
	}
	memset(maps, 0, sizeof(maps));
}

/* The shared setting is committed between frames. Keep immutable meshes
   and programs, but release every old-resolution cube before allocating
   any new one. A setting change can retry a failed allocation. */
static void resize_maps(int size)
{
	if (shadow_size == size) return;
	release_maps();
	shadow_size = size;
	resource_failed = 0;
}

/* Each immutable mesh owns its vertex layout. Adjacent parts often share the
   same pose; avoid uploading identical bones or cutout state across draws. */
static void bind_caster_draw(int draw, int *previous, GLint bones, GLint uv, GLint alpha)
{
	int last = *previous;
	if (last < 0 || draws[last].mesh != draws[draw].mesh)
		glBindVertexArray(meshes[draws[draw].mesh].array);
	if (last < 0 || draws[last].nodes != draws[draw].nodes ||
		memcmp(draws[last].matrices, draws[draw].matrices, draws[draw].nodes * 16 * sizeof(float)))
		glUniformMatrix4fv(bones, draws[draw].nodes, GL_FALSE, draws[draw].matrices);
	if (alpha >= 0 && (last < 0 || !draws[last].alpha != !draws[draw].alpha ||
		draws[last].camouflage != draws[draw].camouflage))
		glUniform2f(alpha, draws[draw].alpha != 0, draws[draw].camouflage);
	if (alpha >= 0 && draws[draw].alpha)
	{
		if (last < 0 || draws[last].alpha != draws[draw].alpha)
			glBindTexture(GL_TEXTURE_2D, draws[draw].alpha);
		if (last < 0 || !draws[last].alpha ||
			memcmp(draws[last].uv_transform, draws[draw].uv_transform, sizeof(draws[draw].uv_transform)))
			glUniform4fv(uv, 2, draws[draw].uv_transform);
	}
	*previous = draw;
}

/* Depth-only passes keep the nearest surface regardless of draw order.
   Submit solid casters together before cutouts, leaving the original queue
   intact for pose comparisons and the world and first-person split. A
   texture replaced since submission must use the sampled path. */
static int shadow_draw_order(int *order, unsigned long serial)
{
	int draw, count = 0, opaque;
	if (serial)
		for (draw = 0; draw < draw_count; draw++)
			if (draws[draw].opacity_serial == serial) order[count++] = draw;
	opaque = count;
	for (draw = 0; draw < draw_count; draw++)
		if (!serial || draws[draw].opacity_serial != serial) order[count++] = draw;
	return opaque;
}

/* Draw nearby solids first so their depth rejects later fragments. Only
   sort indices, keeping equal keys and the pose queue in submission order. */
static void order_by_depth(int *order, int count)
{
	int i, j;
	for (i = 1; i < count; i++)
	{
		int draw = order[i];
		for (j = i; j > 0 && draws[order[j - 1]].sort_depth > draws[draw].sort_depth; j--)
			order[j] = order[j - 1];
		order[j] = draw;
	}
}

/* The posed sun tiles share a light direction. Project each box centre
   once per batch. The common factor of two does not affect the order. */
static void order_sun_casters(int *order, int count, const float *frame)
{
	int i, axis;
	for (i = 0; i < count; i++)
	{
		int draw = order[i];
		float low[3], high[3], depth = 0.f;
		if (posed_mesh_bounds(&meshes[draws[draw].mesh], draws[draw].matrices,
			draws[draw].nodes, frame + 12, low, high))
			for (axis = 0; axis < 3; axis++)
				depth += (low[axis] + high[axis]) * frame[8 + axis];
		draws[draw].sort_depth = depth;
	}
	order_by_depth(order, count);
}

struct shadow_face_draws
{
	int count[2];
	int index[2][SHADOW_DRAWS];
};

static void shadow_face_order(struct shadow_face_draws *order, int bit, int views, int separate, unsigned long serial)
{
	int draw;
	order->count[0] = order->count[1] = 0;
	for (draw = 0; draw < draw_count; draw++)
	{
		int opaque;
		if (!(draws[draw].faces & bit)) continue;
		if (separate ? draws[draw].views != views : !(draws[draw].views & views)) continue;
		opaque = serial && draws[draw].opacity_serial == serial;
		order->index[opaque][order->count[opaque]++] = draw;
	}
	order_by_depth(order->index[1], order->count[1]);
}

/* A saved depth or visibility result requires the same ordered meshes,
   poses and opacity classification. Moving the light invalidates all faces. */
static int unchanged_shadow_face(int face, unsigned long serial)
{
	struct shadow_face *saved = &map->faces[face];
	int bit = 1 << face, matches = map->tracked_faces & bit;
	int draw, count = 0, nodes = 0;
	for (draw = 0; draw < draw_count; draw++)
	{
		int n = draws[draw].nodes;
		int opaque = serial && draws[draw].opacity_serial == serial;
		float *pose;
		if (!(draws[draw].faces & bit) || draws[draw].views != MODERN_SHADOW_BOTH) continue;
		if (nodes + n > SHADOW_FACE_NODES)
		{
			saved->count = 0;
			return 0;
		}
		pose = saved->matrices + 16 * nodes;
		if (!matches || count >= saved->count || saved->parts[count].mesh != draws[draw].mesh ||
			saved->parts[count].opaque != opaque ||
			saved->parts[count].nodes != n || memcmp(pose, draws[draw].matrices, n * 16 * sizeof(float)))
		{
			matches = 0;
			saved->parts[count].mesh = draws[draw].mesh;
			saved->parts[count].nodes = n;
			saved->parts[count].opaque = opaque;
			memcpy(pose, draws[draw].matrices, n * 16 * sizeof(float));
		}
		nodes += n;
		count++;
	}
	if (count != saved->count) matches = 0;
	saved->count = count;
	return matches;
}

/* The query uses the same program, pose and projection as the cutouts,
   but treats every texel as solid. If even that fails the opaque depth
   test, changes to the masks and UVs cannot change this face. */
static void test_shadow_cutouts(struct shadow_face *saved, const int *order, int count)
{
	int i, previous = -1;
	saved->cutouts = SHADOW_QUERY_VISIBLE;
	if (!saved->query)
	{
		glCreateQueries(GL_ANY_SAMPLES_PASSED, 1, &saved->query);
		if (!saved->query || !glIsQuery(saved->query)) return;
	}
	glDepthMask(GL_FALSE);
	glUniform2f(alpha_uniform, 0.f, 0.f);
	glBeginQuery(GL_ANY_SAMPLES_PASSED, saved->query);
	for (i = 0; i < count; i++)
	{
		int draw = order[i];
		bind_caster_draw(draw, &previous, bones_uniform, -1, -1);
		glDrawElements(GL_TRIANGLES, meshes[draws[draw].mesh].count, GL_UNSIGNED_SHORT, NULL);
	}
	glEndQuery(GL_ANY_SAMPLES_PASSED);
	glDepthMask(GL_TRUE);
	if (glGetError() == GL_NO_ERROR) saved->cutouts = SHADOW_QUERY_PENDING;
}

static int shadow_query_hidden(GLuint query, int *state)
{
	if (*state == SHADOW_QUERY_PENDING)
	{
		GLuint ready = 0, visible = 1;
		glGetQueryObjectuiv(query, GL_QUERY_RESULT_AVAILABLE, &ready);
		if (!ready) return 0;
		glGetQueryObjectuiv(query, GL_QUERY_RESULT, &visible);
		*state = visible ? SHADOW_QUERY_VISIBLE : SHADOW_QUERY_HIDDEN;
	}
	return *state == SHADOW_QUERY_HIDDEN;
}

/* A point light can sit inside a solid model. Only the rigid, opaque
   casters that intersect a box around the light can supply the depth that
   seals it. If any one changes, the whole cube must qualify again. */
static int same_light_surroundings(int eligible, unsigned long serial)
{
	struct shadow_enclosure *nearby = &map->enclosure;
	int draw, count = 0, faces = 0;
	int same = nearby->count != 0;
	if (!eligible || !serial) goto invalidate;
	for (draw = 0; draw < draw_count; draw++)
	{
		if (draws[draw].distant < 0) goto invalidate;
		if (draws[draw].distant) continue;
		if (draws[draw].nodes != 1 || draws[draw].opacity_serial != serial ||
			count == SHADOW_NEARBY) goto invalidate;
		if (count >= nearby->count || nearby->parts[count].mesh != draws[draw].mesh ||
			nearby->parts[count].faces != draws[draw].faces ||
			memcmp(nearby->parts[count].pose, draws[draw].matrices, sizeof(nearby->parts[count].pose)))
		{
			same = 0;
			nearby->parts[count].mesh = draws[draw].mesh;
			nearby->parts[count].faces = draws[draw].faces;
			memcpy(nearby->parts[count].pose, draws[draw].matrices, sizeof(nearby->parts[count].pose));
		}
		faces |= draws[draw].faces;
		count++;
	}
	if (faces != 63 || count == draw_count) goto invalidate;
	if (same && count == nearby->count) return 1;
	nearby->count = count;
	nearby->state = SHADOW_QUERY_UNKNOWN;
	return 0;

invalidate:
	nearby->count = 0;
	return 0;
}

/* With reversed depth, a fragment beyond half a world unit on any
   axis has depth at most 0.00001 / 0.5. Test twice that depth over all
   six faces. Even one hole prevents reuse. Leave the cube untouched. */
static void test_light_enclosure(void)
{
	struct shadow_enclosure *nearby = &map->enclosure;
	int face;
	nearby->state = SHADOW_QUERY_VISIBLE;
	if (!nearby->query)
	{
		glCreateQueries(GL_ANY_SAMPLES_PASSED, 1, &nearby->query);
		if (!nearby->query || !glIsQuery(nearby->query)) return;
	}
	glUseProgram(opaque_program);
	glUniform1i(opaque_face, 6);
	glBindVertexArray(vao);
	glDepthMask(GL_FALSE);
	glBeginQuery(GL_ANY_SAMPLES_PASSED, nearby->query);
	for (face = 0; face < 6; face++)
	{
		glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_CUBE_MAP_POSITIVE_X + face,
			map->depth_cube[0], 0);
		glDrawArrays(GL_TRIANGLES, 0, 3);
	}
	glEndQuery(GL_ANY_SAMPLES_PASSED);
	glDepthMask(GL_TRUE);
	if (glGetError() == GL_NO_ERROR) nearby->state = SHADOW_QUERY_PENDING;
}


static void create_depth_cube(GLuint *texture)
{
	int face;
	glGenTextures(1, texture);
	glActiveTexture(GL_TEXTURE0 + 8);
	glBindTexture(GL_TEXTURE_CUBE_MAP, *texture);
	for (face = 0; face < 6; face++)
		glTexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X + face, 0, GL_DEPTH_COMPONENT32F,
			shadow_size, shadow_size, 0, GL_DEPTH_COMPONENT, GL_FLOAT, NULL);
	glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);
}

/* A shared depth map has no per-object colour. An ordered 8x8 mask in
   light texels keeps all surfaces of the same caster in step as it fades. */
static const char shadow_caster_fragment[] =
	"#version 330 core\n"
	"in vec2 texcoord; uniform sampler2D alpha_map; uniform vec2 coverage;\n"
	"void main(){\n"
	" if(coverage.x!=0.0 && texture(alpha_map,texcoord).a<=127.0/255.0) discard;\n"
	" if(coverage.y>0.0){\n"
	"  ivec3 shift=ivec3(0,1,2);\n"
	"  ivec3 x=(ivec3(gl_FragCoord.x)>>shift)&1, y=(ivec3(gl_FragCoord.y)>>shift)&1;\n"
	"  float rank=dot(vec3((x^y)*2+y),vec3(16,4,1));\n"
	"  if(rank+0.5<64.0*coverage.y) discard;\n"
	" }\n"
	"}\n";

static int create_resources(void)
{
	/* Keep the perspective near plane below the receiver tolerance. A 0.005
	   plane clipped valid close casters (stuck projectiles and held geometry).
	   Reversed 32-bit floating depth retains relative precision at distance;
	   mesh_faces and the receiver decoder use the same 0.00001 value. */
	static const char vertex[] =
		"#version 330 core\n"
		"layout(location=0) in vec3 position;\n"
		"layout(location=1) in vec2 nodes;\n"
		"layout(location=2) in float weight;\n"
		"layout(location=3) in vec2 uv;\n"
		"uniform mat4 bones[64]; uniform vec4 light; uniform int face;\n"
		"uniform vec4 uv_transform[2]; out vec2 texcoord;\n"
		"void main() {\n"
		" if(face==6) {\n"
		"   vec2 corner=vec2((gl_VertexID<<1)&2,gl_VertexID&2);\n"
		"   gl_Position=vec4(corner*2-1,.00004,1); return;\n"
		" }\n"
		" vec4 p = mix(bones[int(nodes.y)]*vec4(position,1), bones[int(nodes.x)]*vec4(position,1),weight);\n"
		" texcoord=vec2(dot(vec4(uv,0,1),uv_transform[0]),dot(vec4(uv,0,1),uv_transform[1]));\n"
		" vec3 d=p.xyz-light.xyz; vec3 v;\n"
		" if(face==0) v=vec3(-d.z,-d.y,d.x);\n"
		" else if(face==1) v=vec3(d.z,-d.y,-d.x);\n"
		" else if(face==2) v=vec3(d.x,d.z,d.y);\n"
		" else if(face==3) v=vec3(d.x,-d.z,-d.y);\n"
		" else if(face==4) v=vec3(d.x,-d.y,d.z);\n"
		" else v=vec3(-d.x,-d.y,-d.z);\n"
		" float n=0.00001; float f=light.w;\n"
		" gl_Position=vec4(v.xy,n*(f-v.z)/(f-n),v.z);\n}\n";
	GLuint vs, fs;
	GLenum none = GL_NONE;
	if (program) return 1;
	vs = xgpu_compile_shader(GL_VERTEX_SHADER, vertex, "modern shadow caster");
	fs = xgpu_compile_shader(GL_FRAGMENT_SHADER, shadow_caster_fragment, "modern shadow depth");
	program = vs && fs ? xgpu_link_program(vs, fs, "modern shadow depth") : 0;
	if (program)
	{
		GLuint depth = xgpu_compile_shader(GL_FRAGMENT_SHADER, "#version 330 core\nvoid main(){}",
			"modern opaque shadow depth");
		if (depth)
		{
			opaque_program = xgpu_link_program(vs, depth, "modern opaque shadow depth");
			glDeleteShader(depth);
		}
		if (opaque_program)
		{
			opaque_light = glGetUniformLocation(opaque_program, "light");
			opaque_face = glGetUniformLocation(opaque_program, "face");
			opaque_bones = glGetUniformLocation(opaque_program, "bones");
		}
	}
	if (vs) glDeleteShader(vs);
	if (fs) glDeleteShader(fs);
	if (!program) return 0;
	glGenVertexArrays(1, &vao);
	glGenSamplers(1, &alpha_sampler);
	glSamplerParameteri(alpha_sampler, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glSamplerParameteri(alpha_sampler, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glSamplerParameteri(alpha_sampler, GL_TEXTURE_WRAP_S, GL_REPEAT);
	glSamplerParameteri(alpha_sampler, GL_TEXTURE_WRAP_T, GL_REPEAT);
	glGenFramebuffers(1, &framebuffer);
	glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
	glDrawBuffers(1, &none);
	glReadBuffer(GL_NONE);
	light_uniform = glGetUniformLocation(program, "light");
	face_uniform = glGetUniformLocation(program, "face");
	bones_uniform = glGetUniformLocation(program, "bones");
	alpha_uniform = glGetUniformLocation(program, "coverage");
	uv_uniform = glGetUniformLocation(program, "uv_transform");
	glUseProgram(program);
	glUniform1i(glGetUniformLocation(program, "alpha_map"), 9);
	return 1;
}

/* Keep the same lazy and load-time validation for a complete depth cube. */
static int prepare_depth_cube(GLuint *cube)
{
	GLenum status, error;
	if (*cube) return 1;
	create_depth_cube(cube);
	glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_CUBE_MAP_POSITIVE_X, *cube, 0);
	status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
	error = glGetError();
	if (status == GL_FRAMEBUFFER_COMPLETE && error == GL_NO_ERROR)
		return 1;
	glDeleteTextures(1, cube);
	*cube = 0;
	return 0;
}

int modern_shadow_begin(int slot, const float position[3], float radius, int soft)
{
	if (slot < 0 || slot >= MODERN_SHADOW_LIGHTS || drawing) return 0;
	if (!xgpu_gl_ready() || radius <= 0.01f) return 0;
	resize_maps(128 * (int)halo_shadow_resolution_scale());
	map = &maps[slot];
	map->valid = 0;
	draw_count = 0;
	if (resource_failed) return 0;
	drawing = 1;
	failed = !create_resources() || !prepare_depth_cube(&map->depth_cube[0]);
	if (map->light[3] != radius || memcmp(map->light, position, 3 * sizeof(float)))
		map->tracked_faces = map->enclosure.count = 0;
	memcpy(map->light, position, 3 * sizeof(float));
	map->light[3] = radius;
	soft_filter = soft;
	/* A failed allocation still hands state back through end(). */
	if (failed)
	{
		resource_failed = 1;
		platform_log("GPU: modern shadow resources unavailable; retaining existing lighting until reset");
		modern_shadow_end(0);
		return 0;
	}
	return 1;
}

int modern_shadow_mesh_create(const struct modern_shadow_vertex *vertices, int vertex_count,
	const unsigned short *indices, int index_count, int model)
{
	int size, index;
	if (!drawing || vertex_count < 1 || vertex_count > 65536 || index_count < 1 || index_count > 196608 ||
		mesh_count == SHADOW_MESHES) return 0;
	size = vertex_count * sizeof(*vertices) + index_count * sizeof(*indices);
	if (size > SHADOW_BYTES - mesh_bytes) return 0;
	for (index = 0; index < index_count; index++) if (indices[index] >= vertex_count) return 0;
	meshes[mesh_count].model = model;
	meshes[mesh_count].handoff_nodes = 0;
	mesh_bounds(&meshes[mesh_count], vertices, vertex_count);
	glGenVertexArrays(1, &meshes[mesh_count].array);
	glBindVertexArray(meshes[mesh_count].array);
	glGenBuffers(1, &meshes[mesh_count].vertices);
	glBindBuffer(GL_ARRAY_BUFFER, meshes[mesh_count].vertices);
	glBufferData(GL_ARRAY_BUFFER, vertex_count * sizeof(*vertices), vertices, GL_STATIC_DRAW);
	glGenBuffers(1, &meshes[mesh_count].indices);
	glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, meshes[mesh_count].indices);
	glBufferData(GL_ELEMENT_ARRAY_BUFFER, index_count * sizeof(*indices), indices, GL_STATIC_DRAW);
	glEnableVertexAttribArray(0); glEnableVertexAttribArray(1);
	glEnableVertexAttribArray(2); glEnableVertexAttribArray(3);
	glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(struct modern_shadow_vertex), (void *)offsetof(struct modern_shadow_vertex, position));
	glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(struct modern_shadow_vertex), (void *)offsetof(struct modern_shadow_vertex, nodes));
	glVertexAttribPointer(2, 1, GL_FLOAT, GL_FALSE, sizeof(struct modern_shadow_vertex), (void *)offsetof(struct modern_shadow_vertex, weight));
	glVertexAttribPointer(3, 2, GL_FLOAT, GL_FALSE, sizeof(struct modern_shadow_vertex), (void *)offsetof(struct modern_shadow_vertex, uv));
	if (glGetError() != GL_NO_ERROR)
	{
		glDeleteVertexArrays(1, &meshes[mesh_count].array);
		glDeleteBuffers(1, &meshes[mesh_count].vertices);
		glDeleteBuffers(1, &meshes[mesh_count].indices);
		memset(&meshes[mesh_count], 0, sizeof(meshes[mesh_count]));
		failed = resource_failed = 1;
		platform_log("GPU: modern shadow mesh upload failed; retaining existing lighting until reset");
		return 0;
	}
	meshes[mesh_count].count = index_count;
	mesh_bytes += size;
	return ++mesh_count;
}

static int sun_detail_caster, sun_detail_in_batch;
void modern_environment_sun_detail_caster(int eligible) { sun_detail_caster = eligible; }
static int sun_draw_batch(void);
static int sun_object_batch(void);
static int flush_spot_batch(void);

int modern_shadow_draw(int mesh, const float *matrices, int node_count,
	const void *alpha_texture, const float uv_transform[8], int views, float camouflage)
{
	GLuint alpha = 0;
	GLenum target;
	struct xgpu_texture_description description;
	int faces, opaque;
	int limit = environment_drawing && sun_object_batch() ? SUN_DRAWS : SHADOW_DRAWS;
	if (draw_count == limit && environment_drawing && !flush_spot_batch()) sun_draw_batch();
	if (mesh < 1 || mesh > mesh_count || node_count < 1 || node_count > SHADOW_NODES ||
		draw_count >= limit || !drawing || views < 1 || views > MODERN_SHADOW_BOTH) { failed = 1; return 0; }
	faces = environment_drawing ? 63 : mesh_faces(&meshes[mesh - 1], matrices, node_count,
		map->light, &draws[draw_count].sort_depth, &draws[draw_count].distant);
	if (!faces) return 1;
	if (alpha_texture)
	{
		glActiveTexture(GL_TEXTURE0 + 9);
		alpha = xgpu_texture_get(alpha_texture, NULL, &target, &description);
		if (!alpha || target != GL_TEXTURE_2D) { failed = 1; return 0; }
	}
	opaque = !alpha_texture || (meshes[mesh - 1].model && description.base_opaque);
	if (!opaque && meshes[mesh - 1].model && !description.direct && description.format == D3DFMT_A8R8G8B8)
		alpha = xgpu_mcc_shadow_mask(alpha_texture, alpha);
	draws[draw_count].camouflage = camouflage;
	draws[draw_count].opacity_serial = opaque && camouflage == 0.f ? xgpu_texture_lookup_serial() : 0;
	draws[draw_count].sun_detail = sun_detail_caster;
	sun_detail_in_batch |= sun_detail_caster;
	draws[draw_count].mesh = mesh - 1;
	draws[draw_count].nodes = node_count;
	draws[draw_count].views = views;
	draws[draw_count].faces = faces;
	draws[draw_count].alpha = alpha;
	memcpy(draws[draw_count].matrices, matrices, node_count * 16 * sizeof(float));
	memcpy(draws[draw_count].uv_transform, uv_transform, 8 * sizeof(float));
	draw_count++;
	return 1;
}

static void include_shadow_rect(struct shadow_rect *r, const struct shadow_rect *add)
{
	if (!add->right) return;
	if (!r->right || add->left < r->left) r->left = add->left;
	if (!r->top || add->bottom < r->bottom) r->bottom = add->bottom;
	if (add->right > r->right) r->right = add->right;
	if (add->top > r->top) r->top = add->top;
}

/* The lowest projected coordinate is at the near end for negative
   coordinates and the far end for positive ones. Reflect the opposite
   edge to round both outwards, with room for rasterisation at the rim. */
static int shadow_rect_edge(float x, float near_z, float far_z)
{
	float z = x < 0 ? near_z : far_z;
	int edge;
	if (x <= -z) return 0;
	if (x >= z) return shadow_size - 2;
	edge = (int)((1.f + x / z) * (.5f * shadow_size)) - 2;
	return edge > 0 ? edge : 0;
}

static void include_shadow_caster(struct shadow_rect rects[6], int faces, int mesh,
	const float *pose, int nodes)
{
	/* Signed axes of the point-light vertex shader, in cube face order. */
	static const int axes[6][2] = { {-3,-2}, {3,-2}, {1,3}, {1,-3}, {1,-2}, {-1,-2} };
	float low[3], high[3];
	int face, i, bounded = posed_mesh_bounds(&meshes[mesh], pose, nodes, map->light, low, high);
	for (i = 0; bounded && i < 3; i++)
		if (!(low[i] > -1.e30f && high[i] < 1.e30f)) bounded = 0;
	for (face = 0; face < 6; face++)
	{
		int axis = face / 2, lower[2], upper[2];
		struct shadow_rect rect;
		float near_z, far_z;
		if (!(faces & (1 << face))) continue;
		if (!bounded)
		{
			rects[face].left = rects[face].bottom = 0;
			rects[face].right = rects[face].top = shadow_size;
			continue;
		}
		near_z = face & 1 ? -high[axis] : low[axis];
		far_z = face & 1 ? -low[axis] : high[axis];
		if (near_z < .00001f) near_z = .00001f;
		for (i = 0; i < 2; i++)
		{
			int dir = axes[face][i];
			float a = dir > 0 ? low[dir - 1] : -high[-dir - 1];
			float b = dir > 0 ? high[dir - 1] : -low[-dir - 1];
			lower[i] = shadow_rect_edge(a, near_z, far_z);
			upper[i] = shadow_size - shadow_rect_edge(-b, near_z, far_z);
		}
		rect.left = lower[0]; rect.bottom = lower[1];
		rect.right = upper[0]; rect.top = upper[1];
		include_shadow_rect(&rects[face], &rect);
	}
}

/* Only matching opaque rigid meshes are known to leave the same depth.
   Restore both footprints when one moves or disappears. Animated meshes
   and cutouts always contribute their old and new bounds. The hands only
   need their previous footprint restored before they draw again. */
static int copy_view_regions(int common, unsigned long serial)
{
	struct shadow_view *view = &map->view;
	struct shadow_rect dirty[6];
	int same_light = view->valid && !memcmp(view->light, map->light, sizeof(view->light));
	int draw, count = 0, face, full = common;
	memcpy(dirty, view->moving, sizeof(dirty));
	memset(view->moving, 0, sizeof(view->moving));
	for (draw = 0; draw < draw_count; draw++)
	{
		int mesh = draws[draw].mesh, faces = draws[draw].faces;
		const float *pose = draws[draw].matrices;
		if (draws[draw].views != MODERN_SHADOW_BOTH) continue;
		if (draws[draw].nodes != 1 || !serial || draws[draw].opacity_serial != serial)
		{
			include_shadow_caster(view->moving, faces, mesh, pose, draws[draw].nodes);
			continue;
		}
		if (!same_light || count >= view->count || view->solid[count].mesh != mesh ||
			view->solid[count].faces != faces || memcmp(view->solid[count].pose, pose, 16 * sizeof(float)))
		{
			if (same_light && count < view->count)
				include_shadow_caster(dirty, view->solid[count].faces, view->solid[count].mesh,
					view->solid[count].pose, 1);
			if (same_light) include_shadow_caster(dirty, faces, mesh, pose, 1);
			view->solid[count].mesh = mesh;
			view->solid[count].faces = faces;
			memcpy(view->solid[count].pose, pose, 16 * sizeof(float));
		}
		count++;
	}
	if (same_light)
		for (draw = count; draw < view->count; draw++)
			include_shadow_caster(dirty, view->solid[draw].faces, view->solid[draw].mesh,
				view->solid[draw].pose, 1);
	view->count = count;
	view->valid = 1;
	memcpy(view->light, map->light, sizeof(view->light));
	for (face = 0; face < 6; face++) include_shadow_rect(&dirty[face], &view->moving[face]);
	for (draw = 0; draw < draw_count; draw++)
		if (draws[draw].views == MODERN_SHADOW_VIEW)
			include_shadow_caster(view->moving, draws[draw].faces, draws[draw].mesh,
				draws[draw].matrices, draws[draw].nodes);
	if (!same_light) return common;
	for (face = 0; face < 6; face++)
	{
		const struct shadow_rect *r = &dirty[face];
		int width = r->right - r->left, height = r->top - r->bottom;
		/* Keep large transfers in the contiguous whole-face copies. */
		if (!(common & (1 << face)) || width * height > shadow_size * shadow_size * 3 / 4) continue;
		full &= ~(1 << face);
		if (!width || !height) continue;
		glCopyImageSubData(map->depth_cube[0], GL_TEXTURE_CUBE_MAP, 0, r->left, r->bottom, face,
			map->depth_cube[1], GL_TEXTURE_CUBE_MAP, 0, r->left, r->bottom, face, width, height, 1);
	}
	return full;
}

/* Copying a whole 2048 face moves 16 MiB each way. A short
   list of opaque casters can rebuild it for less. Limit both submissions
   and triangles, and keep copies for expensive or alpha-tested faces. */
static int view_faces_to_redraw(int full)
{
	int face, draw;
	if (shadow_size < 2048) return 0;
	for (face = 0; face < 6; face++)
	{
		int bit = 1 << face, count = 0, indices = 0;
		if (!(full & bit)) continue;
		for (draw = 0; draw < draw_count; draw++)
		{
			if (draws[draw].views != MODERN_SHADOW_BOTH || !(draws[draw].faces & bit)) continue;
			count++;
			indices += meshes[draws[draw].mesh].count;
			if (count > 32 || indices > 3 * 12000)
			{
				full &= ~bit;
				break;
			}
		}
	}
	return full;
}

int modern_shadow_end(int view_receiver)
{
	int previous = -1, using_opaque = -1, light_set[2] = {0, 0};
	unsigned long serial = opaque_program ? xgpu_texture_lookup_serial() : 0;
	struct shadow_face_draws order;
	int redraw_faces = 0;
	int solid_faces = 0, cutout_faces = 0, tracked_faces, test_enclosure = 0;
	int face, draw, pass, shared, common_faces = 0, unique_faces[2] = {0, 0};
	if (!drawing) return 0;
	for (draw = 0; draw < draw_count; draw++)
	{
		if (draws[draw].views != MODERN_SHADOW_BOTH)
			unique_faces[draws[draw].views - 1] |= draws[draw].faces;
		else
		{
			common_faces |= draws[draw].faces;
			if (serial && draws[draw].opacity_serial == serial) solid_faces |= draws[draw].faces;
			else cutout_faces |= draws[draw].faces;
		}
	}
	/* (keep the shared then world-only draw order even if the
	   first-person receiver cannot use this light) */
	shared = unique_faces[1] != 0;
	map->view_map = shared && view_receiver;
	if (!failed && map->view_map && !prepare_depth_cube(&map->depth_cube[1]))
	{
		failed = resource_failed = 1;
		platform_log("GPU: viewmodel shadow map unavailable; retaining existing lighting until reset");
	}
	if (!failed && same_light_surroundings(!unique_faces[0] && !unique_faces[1] && solid_faces == 63, serial))
	{
		if (shadow_query_hidden(map->enclosure.query, &map->enclosure.state))
		{
			map->tracked_faces = 0;
			map->valid = 1;
		}
		else test_enclosure = map->enclosure.state == SHADOW_QUERY_UNKNOWN;
	}
	if (!failed && !map->valid)
	{
		/* Private world depth cannot supply the next shared copy. Test
		   cutouts only on faces with solids and no private casters. */
		tracked_faces = solid_faces & ~(unique_faces[0] | (cutout_faces & unique_faces[1]));
		glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
		glViewport(0, 0, shadow_size, shadow_size);
		/* Reversed floating-point depth keeps distant precision and permits
		   early depth rejection without a fragment-depth override. */
		glClipControl(GL_LOWER_LEFT, GL_ZERO_TO_ONE);
		glDepthRange(0, 1);
		glClearDepth(0);
		glEnable(GL_DEPTH_TEST);
		glDepthFunc(GL_GREATER);
		glDepthMask(GL_TRUE);
		glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
		glDisable(GL_SCISSOR_TEST);
		glDisable(GL_STENCIL_TEST);
		glDisable(GL_BLEND);
		glDisable(GL_CULL_FACE);
		glDisable(GL_POLYGON_OFFSET_FILL);
		glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
		/* Update the view cube before the world pass adds the hidden body.
		   A face rebuilt in the view pass starts clear and includes both
		   common geometry and the hands. Other faces need only the hands. */
		for (pass = 0; pass < 1 + shared + map->view_map; pass++)
		{
			if (map->view_map && pass == 1)
			{
				int full = copy_view_regions(common_faces, serial);
				redraw_faces = view_faces_to_redraw(full & ~cutout_faces);
				full &= ~redraw_faces;
				/* Copy contiguous runs of common geometry. A stale face without
				   shared geometry can be cleared before drawing the viewmodel. */
				for (face = 0; face < 6;)
				{
					int first = face;
					while (face < 6 && (full & (1 << face))) face++;
					if (face > first)
						glCopyImageSubData(map->depth_cube[0], GL_TEXTURE_CUBE_MAP, 0, 0, 0, first,
							map->depth_cube[1], GL_TEXTURE_CUBE_MAP, 0, 0, 0, first,
							shadow_size, shadow_size, face - first);
					else face++;
				}
			}
			for (face = 0; face < 6; face++)
			{
				int bit = 1 << face, opaque, probe = 0;
				int redraw = pass == 2 && (redraw_faces & bit);
				int clear_view = redraw || (pass == 2 && !((common_faces | map->view_clear_faces) & bit));
				int views = pass ? pass : (shared ? MODERN_SHADOW_BOTH : MODERN_SHADOW_WORLD);
				struct shadow_face *saved = &map->faces[face];
				if (!pass && (tracked_faces & bit))
				{
					if (!unchanged_shadow_face(face, serial)) saved->cutouts = SHADOW_QUERY_UNKNOWN;
					else
					{
						if (!(cutout_faces & bit) || shadow_query_hidden(saved->query, &saved->cutouts)) continue;
						probe = saved->cutouts == SHADOW_QUERY_UNKNOWN;
					}
				}
				if (shared && pass && !(unique_faces[pass - 1] & bit) && !clear_view) continue;
				if (!pass && (map->clear_faces & bit) &&
					!((common_faces | (shared ? 0 : unique_faces[0])) & bit)) continue;
				glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_CUBE_MAP_POSITIVE_X + face,
					map->depth_cube[pass == 2], 0);
				if (clear_view || (!pass && !(map->clear_faces & bit))) glClear(GL_DEPTH_BUFFER_BIT);
				shadow_face_order(&order, bit, views, shared && !redraw, serial);
				for (opaque = 1; opaque >= 0; opaque--)
				{
					int i;
					if (!order.count[opaque]) continue;
					if (opaque != using_opaque)
					{
						using_opaque = opaque;
						previous = -1;
						glUseProgram(opaque ? opaque_program : program);
					}
					if (!light_set[opaque])
					{
						glUniform4fv(opaque ? opaque_light : light_uniform, 1, map->light);
						if (!opaque)
						{
							glActiveTexture(GL_TEXTURE0 + 9);
							glBindSampler(9, alpha_sampler);
						}
						light_set[opaque] = 1;
					}
					glUniform1i(opaque ? opaque_face : face_uniform, face);
					if (probe && !opaque)
					{
						test_shadow_cutouts(saved, order.index[0], order.count[0]);
						previous = -1;
					}
					for (i = 0; i < order.count[opaque]; i++)
					{
						draw = order.index[opaque][i];
						if (opaque) bind_caster_draw(draw, &previous, opaque_bones, -1, -1);
						else bind_caster_draw(draw, &previous, bones_uniform, uv_uniform, alpha_uniform);
						glDrawElements(GL_TRIANGLES, meshes[draws[draw].mesh].count, GL_UNSIGNED_SHORT, NULL);
					}
				}
			}
		}
		if (test_enclosure) test_light_enclosure();
		map->tracked_faces = tracked_faces;
		map->clear_faces = 63 & ~(common_faces | unique_faces[0]);
		if (map->view_map) map->view_clear_faces = 63 & ~(common_faces | unique_faces[1]);
		map->valid = 1;
	}
	/* Do not retain a partially allocated high-resolution set after a
	   resource failure. Receivers fall back until reset or a size change. */
	if (resource_failed) release_maps();
	/* Match the renderer's external-pass handoff. Draws and clears bind
	   their own targets; invalidation reapplies the untouched D3D viewport,
	   depth range and render state. Only clip convention is context-global. */
	glBindFramebuffer(GL_FRAMEBUFFER, 0);
	glClipControl(GL_UPPER_LEFT, GL_ZERO_TO_ONE);
	xgpu_gl_end_external_pass();
	drawing = 0;
	return map->valid;
}

void modern_shadow_clear_draws(void)
{
	int i;
	for (i = 0; i < MODERN_SHADOW_LIGHTS; i++) maps[i].valid = 0;
	draw_count = 0;
}

#include "modern_environment_gl.inl"
#include "modern_spots_gl.inl"

/* A loading frame must draw to the game's target, never to a shadow map. */
static void preload_progress(GLint read_fbo, GLint draw_fbo, float progress)
{
	int projecting = sun.projecting;
	if (!map_loading_frame_due()) return;
	sun.projecting = 0;
	glBindFramebuffer(GL_READ_FRAMEBUFFER, read_fbo);
	glBindFramebuffer(GL_DRAW_FRAMEBUFFER, draw_fbo);
	xgpu_gl_end_external_pass();
	map_loading_shadows(progress);
	sun.projecting = projecting;
}

void modern_shadow_preload(int sunlight, int distant_sun, int fixtures, long sun_detail_range, int cheaper_filter)
{
	GLint read_fbo, draw_fbo;
	if (!xgpu_gl_ready()) return;
	glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &read_fbo);
	glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &draw_fbo);
	resize_maps(128 * (int)halo_shadow_resolution_scale());
	/* A full set at 1024 consumes 192 MiB. Keep larger cubes and
	   first-person copies demand-allocated so sparse maps can still run. */
	if (shadow_size <= 1024 && create_resources())
	{
		int slot;
		for (slot = 0; slot < MODERN_SHADOW_LIGHTS; slot++)
		{
			if (!prepare_depth_cube(&maps[slot].depth_cube[0])) break;
			preload_progress(read_fbo, draw_fbo, .12f + .02f * (slot + 1) / MODERN_SHADOW_LIGHTS);
		}
	}
	sun.projecting = sunlight;
	sun.requested_detail_range = sun_detail_range;
	if (environment_resources_for(0))
	{
		int sun_ready;
		if (shadow_size <= 1024) environment_model_resources();
		preload_progress(read_fbo, draw_fbo, .15f);
		/* Reserve the regular sun and local maps before spending memory on extra detail. */
		sun_ready = sunlight && sun_depth_resources(4);
		if (sun_ready && distant_sun) sun_prepare_far();
		preload_progress(read_fbo, draw_fbo, .17f);
		if (fixtures) {
			spot_depth_resources(shadow_size, SPOT_LAYERS);
			spot_receiver_prepare();
			preload_progress(read_fbo, draw_fbo, .19f);
		}
		if (sun_ready) {
			sun_prepare_detail_range(sun_detail_range);
			preload_progress(read_fbo, draw_fbo, .21f);
			sun_prepare_static_detail();
			preload_progress(read_fbo, draw_fbo, .23f);
			sun_prepare_contact(cheaper_filter);
		}
	}
	sun.projecting = 0;
	glBindFramebuffer(GL_READ_FRAMEBUFFER, read_fbo);
	glBindFramebuffer(GL_DRAW_FRAMEBUFFER, draw_fbo);
	xgpu_gl_end_external_pass();
}

static void dispose_shadow_meshes(void)
{
	int i;
	for (i = 0; i < mesh_count; i++)
	{
		glDeleteBuffers(1, &meshes[i].vertices);
		glDeleteBuffers(1, &meshes[i].indices);
		glDeleteVertexArrays(1, &meshes[i].array);
	}
	for (i = 0; i < MODERN_SHADOW_LIGHTS; i++)
	{
		maps[i].tracked_faces = maps[i].enclosure.count = 0;
		maps[i].view.valid = 0;
	}
	mesh_count = mesh_bytes = draw_count = 0;
}

void modern_environment_invalidate_static(void)
{
	sun.valid = spots.valid_static = sun.valid_pose_tiles = 0;
}

void modern_shadow_change_bsp(void)
{
	/* This hook runs between windows. The images may be reused, but no
	   visibility, cutout pointers or immutable mesh belongs to the next BSP. */
	dispose_shadow_meshes();
	modern_shadow_clear_draws();
	modern_environment_window();
	memset(sun.surface_sky, 0, sizeof(sun.surface_sky));
	modern_environment_invalidate_static();
	environment_model.unavailable = environment.failed_size = resource_failed = 0;
}

void modern_shadow_dispose(void)
{
	modern_environment_dispose();
	if (drawing) { failed = 1; modern_shadow_end(0); }
	dispose_shadow_meshes();
	release_maps();
	map = &maps[0];
	if (framebuffer) glDeleteFramebuffers(1, &framebuffer);
	if (opaque_program) glDeleteProgram(opaque_program);
	if (program) glDeleteProgram(program);
	if (vao) glDeleteVertexArrays(1, &vao);
	if (alpha_sampler) glDeleteSamplers(1, &alpha_sampler);
	resource_failed = 0;
	framebuffer = program = opaque_program = vao = alpha_sampler = 0;
}

static void emit_blocker_search(struct xgpu_text *text, int probes, int interior)
{
	int probe;
	if (!probes) xgpu_text_append(text,"    for(int i=0;i<shadow_taps(filter_mode);i++) ");
	for (probe = 0; probe < (probes ? probes : 1); probe++)
	{
		char index[12] = "i";
		if (probes) snprintf(index, sizeof(index), "%d", probe);
		xgpu_text_append(text,
			"{\n"
			"        vec2 offset=limit*shadow_disk(%s,filter_mode);\n", index);
		if (interior)
			xgpu_text_append(text,
				"        vec2 ray=(coord+offset/half_size)/scale;\n"
				"        vec2 cell=floor((ray*.5+.5)*size)+.5-half_size;\n"
				"        vec3 q=sign(axis)+u*cell.x+v*cell.y;\n"
				"        vec2 hit=modern_probe(depth,light.w,q,distance,numerator,n);\n");
		else
			xgpu_text_append(text,
				"        vec2 hit=modern_compare(depth,light.w,direction+u*offset.x+v*offset.y,size,distance,numerator,n);\n");
		xgpu_text_append(text,
			"        sum+=hit.x==0. ? hit.y : 0.; blockers+=1.-hit.x;\n"
			"    }\n");
	}
}

void modern_shadow_emit(struct xgpu_text *text, int receiver, int probe_filter, int early_coverage)
{
	int probes = probe_filter == 2 ? 13 : probe_filter == 1 ? 5 : 0;
	int cutout = probes && (receiver == 3 || receiver == 5);
	int world = probes && !cutout;
	int pcss = world && probe_filter == 2;
	int tap;
	static const char compare[] =
		"vec2 modern_compare(samplerCube depth,float radius,vec3 ray,float size,float distance,float numerator,vec3 normal) {\n"
		" vec3 q=modern_texel_ray(ray,size);\n";
	static const char face_samples[] =
		"        vec2 cell=floor(pos)+.5-half_size;\n"
		"        vec3 q=sign(axis)+u*cell.x+v*cell.y;\n"
		"        vec4 raw=modern_gather(depth,q+.5*(u+v),axis);\n"
		"        vec4 denominator=vec4(dot(q,n),dot(q+u,n),dot(q+v,n),dot(q+u+v,n));\n"
		"        vec4 ray_length=vec4(length(q),length(q+u),length(q+v),length(q+u+v));\n"
		"        vec4 stored;\n"
		"        samples=modern_depth_test(raw,light.w,ray_length,distance,numerator,denominator,stored);\n"
		"        if(dot(n,n)>.5) samples=mix(samples,vec4(1.),lessThanEqual(numerator*denominator,vec4(0.)));\n";
	static const char face_call[] =
		"        samples=modern_face(depth,pos,axis,u,v,n,half_size,distance,numerator,light);\n";

	xgpu_text_append(text,"%s",shadow_filter);
	if (receiver == 4) return;
	xgpu_text_append(text,sun_coverage);
	if (cutout) xgpu_text_append(text,model_sun_search);
	xgpu_text_append(text,sun_lighting);
	if (cutout) xgpu_text_append(text,"#undef shadow_radii\n#undef shadow_ortho_radius\n");
	xgpu_text_append(text,
		"uniform sampler2D modern_environment_depth[2];\n"
		"uniform mat4 modern_environment_frames[2];\n"
		"uniform float modern_environment_radius;\n"
		"uniform int modern_environment_mask;\n"
		"#ifdef HARD_MODEL_SHADOWS\n"
		"const int modern_environment_soft=0, modern_soft=0;\n"
		"#else\n"
		"uniform int modern_environment_soft, modern_soft;\n"
		"#endif\n"
		/* Hard keeps the former Soft filter's weighted visibility sum.
		   Subtracting weighted occlusion from one rounds differently. */
		"float modern_environment_compare(sampler2D map, vec2 uv, float depth, vec2 gradient) {\n"
		" ivec2 size=textureSize(map,0), coord=ivec2(floor(uv*vec2(size)));\n"
		" if(any(lessThan(coord,ivec2(0)))||any(greaterThanEqual(coord,size))) return 1.0;\n"
		" vec2 center=(vec2(coord)+0.5)/vec2(size); float stored=texelFetch(map,coord,0).r;\n"
		" return stored>0 && stored>depth+dot(center-uv,gradient)+0.0001?0.0:1.0;\n"
		"}\n"
		"float modern_environment_visibility(int slot, vec3 position) {\n"
		" if((modern_environment_mask & (1<<slot))==0) return 1.0;\n"
		" mat4 frame=modern_environment_frames[slot];\n"
		" vec3 q=transpose(mat3(frame))*(position-frame[3].xyz)/modern_environment_radius;\n"
		" if(any(greaterThan(abs(q),vec3(1)))) return 1.0;\n"
		" vec2 uv=q.xy*0.5+0.5; float depth=0.5-0.5*q.z;\n"
		" vec3 dx=dFdx(vec3(uv,depth)),dy=dFdy(vec3(uv,depth)); float det=dx.x*dy.y-dx.y*dy.x;\n"
		" vec2 gradient=abs(det)>1.e-12?vec2(dx.z*dy.y-dy.z*dx.y,dx.x*dy.z-dy.x*dx.z)/det:vec2(0);\n"
		"%s"
		" if(modern_environment_soft!=0)\n"
		"    return 1.-shadow_environment(modern_environment_depth[slot],uv,depth,gradient,modern_environment_soft);\n"
		" vec2 size=vec2(textureSize(modern_environment_depth[0],0)), f=fract(uv*size-0.5), base=uv-f/size;\n"
		" float result=0.0;\n"
		" for(int tap=0;tap<4;tap++) {\n"
		"  int x=tap&1, y=tap>>1; vec2 sample_uv=base+vec2(x,y)/size;\n"
		"  float z=depth+dot(sample_uv-uv,gradient);\n"
		"  float v=modern_environment_compare(modern_environment_depth[slot],sample_uv,z,gradient);\n"
		"  result+=v*(x==0?1-f.x:f.x)*(y==0?1-f.y:f.y);\n"
		" }\n"
		" return result;\n"
		"}\n",
		early_coverage ? " if(!model_covered)return 1.;\n" : "");

	xgpu_text_append(text,
		"uniform samplerCube modern_depth[2]; uniform vec4 modern_light, modern_light_other;\n"
		"uniform vec2 modern_slots; uniform float modern_extent;\n"
		/* Compare at the sampled texel's ray on the receiver plane. A fixed
		   depth offset either stripes grazing surfaces or detaches shadows. */
		"vec3 modern_texel_ray(vec3 sample_direction, float size) {\n"
		" vec3 a=abs(sample_direction); float major=max(a.x,max(a.y,a.z));\n"
		" vec3 d=sample_direction/major;\n"
		" vec3 q=(clamp(floor((d*0.5+0.5)*size),vec3(0),vec3(size-1.0))+0.5)*(2.0/size)-1.0;\n"
		" bool x=a.x==major, y=!x && a.y==major; return mix(q,sign(d),bvec3(x,y,!x && !y));\n}\n"
		/* The four neighbours have different receiver-plane intersections.
		   A single blocker probe or seam tap uses just the first lane. */
		"vec4 modern_depth_test(vec4 raw, float radius, vec4 ray_length, float distance,\n"
		"                       float numerator, vec4 denominator, out vec4 stored) {\n"
		" vec4 plane=mix(vec4(distance),numerator/denominator*ray_length,greaterThan(abs(denominator),vec4(.000001)));\n"
		/* An empty texel decodes to 1 even when the plane intersection is
		   beyond the light's range; it must not become an artificial blocker. */
		" vec4 z=min((plane-max(vec4(0.0005),plane*0.00001))/radius,1.0);\n"
		/* Recover radial distance / radius from hardware perspective depth.
		   Clear depth zero remains an empty ray (distance at least radius). */
		" stored=min(0.00001*ray_length/(0.00001+raw*(radius-0.00001)),1.0);\n"
		" return step(z,stored);\n}\n");
	if (world)
		xgpu_text_append(text,
			"vec2 modern_probe(samplerCube depth,float radius,vec3 q,float distance,float numerator,vec3 normal) {\n");
	else
		xgpu_text_append(text,"%s",compare);
	xgpu_text_append(text,
		" float denominator=dot(q,normal);\n"
		" bool away=dot(normal,normal)>0.5 && numerator*denominator<=0.0;\n");
	/* (let the fixed probes issue their reads together, then reject
	   backward rays. Keep the other shaders' cached sources intact.) */
	if (!probes)
		xgpu_text_append(text,
			"#if !defined(WORLD_SHADOW_FILTER) || WORLD_SHADOW_FILTER != 1\n"
			" if(away) return vec2(1,0);\n"
			"#endif\n");
	xgpu_text_append(text,
		" vec4 stored;\n"
		" float lit=modern_depth_test(vec4(textureLod(depth,q,0.).r),radius,vec4(length(q)),distance,\n"
		"                             numerator,vec4(denominator),stored).x;\n"
		" return away?vec2(1,0):vec2(lit,stored.x*radius);\n}\n");
	if (world)
		xgpu_text_append(text,
			"%s return modern_probe(depth,radius,q,distance,numerator,normal);\n}\n", compare);
	xgpu_text_append(text,
		/* The disk axes run in positive world-axis order. Reorder the gather
		   from cube-face S,T order before applying the four original weights. */
		"vec4 modern_gather(samplerCube depth,vec3 center,vec3 axis) {\n"
		" vec4 texels=textureGather(depth,center).wzxy;\n"
		" if(axis.x!=0.) return axis.x>0.?texels.wyzx:texels.zxwy;\n"
		" if(axis.y!=0.) return axis.y>0.?texels:texels.zwxy;\n"
		" return axis.z>0.?texels.zwxy:texels.wzyx;\n}\n");
	if (pcss)
		xgpu_text_append(text,
			"vec4 modern_face(samplerCube depth,vec2 pos,vec3 axis,vec3 u,vec3 v,vec3 n,\n"
			"                 float half_size,float distance,float numerator,vec4 light) {\n"
			"        vec4 samples;\n"
			"%s"
			"        return samples;\n}\n", face_samples);
	xgpu_text_append(text,
		"float modern_visibility_map(samplerCube depth, vec4 light, vec3 d, bool contributes) {\n"
		/* Viewmodels and high-resolution receivers have very small screen
		   derivatives. Test only degeneracy, not world-space triangle size.
		   Evaluate them before skipping an unlit receiver. */
		" vec3 n=cross(dFdx(d),dFdy(d)); float nl=length(n); n=nl>1.0e-20?n/nl:vec3(0);\n"
		" float distance=length(d); if(!contributes || distance<0.00001 || distance>=light.w) return 1.0;\n"
		/* Cube texels hold perspective depth. Average radial blocker distances
		   before projecting the emitter radius onto the receiver. */
		" vec3 a=abs(d);\n"
		" float major=max(a.x,max(a.y,a.z));\n"
		" vec3 direction=d/major, u=vec3(0), v=vec3(0);\n"
		" vec2 coord;\n"
		" if(a.x>=a.y && a.x>=a.z) { u.y=1; v.z=1; coord=direction.yz; }\n"
		" else if(a.y>=a.z) { u.x=1; v.z=1; coord=direction.xz; }\n"
		" else { u.x=1; v.y=1; coord=direction.xy; }\n"
		" float size=float(textureSize(depth,0).x), half_size=size*.5, numerator=dot(d,n);\n"
		" vec3 axis=direction-u*coord.x-v*coord.y;\n"
		" u/=half_size; v/=half_size;\n"
		/* The loaded map fixes the world blocker search and tap counts. */
		"#ifdef WORLD_SHADOW_FILTER\n"
		" const int filter_mode=WORLD_SHADOW_FILTER;\n"
		"#else\n"
		" int filter_mode=modern_soft;\n"
		"#endif\n"
		"%s"
		" float radius=0.;\n"
		" if(filter_mode!=0) {\n"
		"    float limit=shadow_limit(filter_mode), blockers=0., sum=0.;\n",
		world ? " bool interior=max(abs(coord.x),abs(coord.y))*half_size<half_size-(shadow_limit(filter_mode)+1.);\n" : "");
	/* Model programs include the sun and projectors too. Loop over the
	   same cube probes in order to keep those programs small. */
	if (cutout) probes = 0;
	/* When the disk fits inside one face, only the two minor coordinates
	   vary. Keep the projection divisor since d/major can round away from
	   one. Leave a texel of clearance for rounding at the edge. */
	if (probes)
	{
		xgpu_text_append(text,
			"    float scale=max(abs(axis.x),max(abs(axis.y),abs(axis.z)));\n"
			"    if(interior) {\n");
		emit_blocker_search(text, probes, 1);
		xgpu_text_append(text,"    } else {\n");
	}
	emit_blocker_search(text, probes, 0);
	if (probes) xgpu_text_append(text,"    }\n");
	xgpu_text_append(text,
		"    if(blockers>0.) {\n"
		"        float mean=sum/blockers;\n"
		"        float source_radius=clamp(light.w*.018,.004,.04);\n"
		"        radius=clamp(half_size/major*source_radius*(distance-mean)/max(mean,.00001),0.,limit);\n"
		"    }\n"
		" }\n"
		" int taps=radius>0. ? shadow_taps(filter_mode) : 1;\n"
		" float lit=0.;\n");
	/* Constant indices let the PCSS gathers overlap. Bound each offset
	   to the disk before adding it to the centre so the multiply and
	   add round separately, as in the loop. Fast keeps its uniform scale. */
	if (pcss)
	{
		xgpu_text_append(text,
			" if(interior) {\n"
			"    vec2 extent=vec2(shadow_limit(filter_mode));\n"
			"    vec2 pos=coord*half_size+half_size-.5; vec4 samples;\n"
			"%s"
			"    lit=shadow_filter4(samples,fract(pos));\n"
			"    if(taps==1) return lit;\n", face_call);
		for (tap = 1; tap < probes; tap++)
			xgpu_text_append(text,
				"    pos=coord*half_size+half_size-.5+clamp(radius*shadow_disk(%d,modern_soft),-extent,extent);\n"
				"%s"
				"    lit+=shadow_filter4(samples,fract(pos));\n", tap, face_call);
		xgpu_text_append(text,"    return lit/float(taps);\n }\n");
	}
	xgpu_text_append(text,
		" for(int i=0;i<taps;i++) {\n"
		/* Keep the final disk scale uniform. Folding Fast's scale into
		   the variable-radius offsets changes subtexel weights. */
		"    vec2 offset=radius*shadow_disk(i,modern_soft);\n"
		"    vec2 pos=coord*half_size+half_size-.5+offset;\n"
		"    vec2 f=fract(pos);\n"
		"    vec4 samples;\n"
		/* Within one face the integer cell gives all four texel centres.
		   At a seam each neighbour still needs its own face selection. */
		"    if(all(greaterThanEqual(pos,vec2(0))) && all(lessThan(pos,vec2(size-1.)))) {\n"
		"%s"
		"    } else {\n"
		"        vec3 base=(direction+u*offset.x+v*offset.y)-(u*f.x+v*f.y);\n"
		"        for(int j=0;j<4;j++) {\n"
		"            vec3 ray=base; if((j&1)!=0) ray+=u; if(j>=2) ray+=v;\n"
		"            samples[j]=modern_compare(depth,light.w,ray,size,distance,numerator,n).x;\n"
		"        }\n"
		"    }\n"
		"    lit+=shadow_filter4(samples,f);\n"
		" }\n"
		" return lit/float(taps);\n"
		"}\n", pcss ? face_call : face_samples);
	xgpu_text_append(text,
		"float modern_world(vec3 d,vec4 attenuation) { return modern_visibility_map(modern_depth[0],modern_light,d,any(notEqual(attenuation,vec4(0)))); }\n"
		/* The slot masks are uniforms. Keep sampler indices uniform across
		   the draw and compile one copy of each filter for both lights. */
		"vec2 modern_model(vec3 p,vec2 strength,vec2 cone) {\n"
		" vec2 visibility=vec2(1.);\n"
		" int count=modern_slots.y>=.5?2:1;\n"
		" for(int i=0;i<count;i++) {\n"
		"    if(modern_slots[i]<.5) continue;\n"
		"    vec4 light=i==0?modern_light:modern_light_other;\n"
		"    visibility[i]=modern_visibility_map(modern_depth[i],light,p-light.xyz,strength[i]!=0. && cone[i]!=0.);\n"
		" }\n"
		" return visibility;\n"
		"}\n");
}

void modern_shadow_uniforms_initialize(unsigned long linked, struct modern_shadow_uniforms *uniforms)
{
    spot_locations(linked,uniforms);
    uniforms->last_slots = uniforms->last_filter = uniforms->last_environment_mask = -1;
    uniforms->sun_window = 0;
    uniforms->sun_enabled = 0;
    uniforms->sun_frame = glGetUniformLocation(linked,"sun_frame");
    uniforms->sun_color_radius = glGetUniformLocation(linked,"sun_color_radius");
    uniforms->sun_untinted_strength = glGetUniformLocation(linked,"sun_untinted_strength");
    uniforms->sun_soft = glGetUniformLocation(linked,"sun_soft");
    uniforms->sun_contact = glGetUniformLocation(linked,"sun_contact");
    uniforms->sun_close = glGetUniformLocation(linked,"sun_close");
    uniforms->sun_eye = glGetUniformLocation(linked,"sun_eye");
    uniforms->sun_detail = glGetUniformLocation(linked,"sun_detail");
    uniforms->sun_region = glGetUniformLocation(linked,"sun_region[0]");
    glUniform1i(glGetUniformLocation(linked,"sun_far_bsp"),4);
    glUniform1i(glGetUniformLocation(linked,"sun_far_objects"),5);
    glUniform1i(glGetUniformLocation(linked,"sun_bsp"),14);
    glUniform1i(glGetUniformLocation(linked,"sun_objects"),15);
    uniforms->environment_frames = glGetUniformLocation(linked, "modern_environment_frames");
    uniforms->environment_radius = glGetUniformLocation(linked, "modern_environment_radius");
    uniforms->environment_mask = glGetUniformLocation(linked, "modern_environment_mask");
    uniforms->environment_filter = glGetUniformLocation(linked, "modern_environment_soft");
    glUniform1i(glGetUniformLocation(linked, "modern_environment_depth[0]"), 11);
    glUniform1i(glGetUniformLocation(linked, "modern_environment_depth[1]"), 12);
	uniforms->light = glGetUniformLocation(linked, "modern_light");
	uniforms->other_light = glGetUniformLocation(linked, "modern_light_other");
	uniforms->slots = glGetUniformLocation(linked, "modern_slots");
	uniforms->filter = glGetUniformLocation(linked, "modern_soft");
	uniforms->extent = glGetUniformLocation(linked, "modern_extent");
	if (uniforms->light >= 0) glUniform1i(glGetUniformLocation(linked, "modern_depth[0]"), 8);
	if (uniforms->other_light >= 0) glUniform1i(glGetUniformLocation(linked, "modern_depth[1]"), 10);
}

void modern_shadow_bind(struct modern_shadow_uniforms *uniforms)
{
	int enabled = 0;
	int slot;
    spot_bind(uniforms);
    if (uniforms->sun_color_radius >= 0 &&
        (uniforms->sun_enabled != sun.model || (sun.model && uniforms->sun_window != spot_window)))
    {
        uniforms->sun_enabled = sun.model;
        if (sun.model && uniforms->sun_window != spot_window)
        {
            uniforms->sun_window = spot_window;
            glUniformMatrix4fv(uniforms->sun_frame,1,GL_FALSE,sun.frame);
            glUniform1i(uniforms->sun_soft,sun.soft);
            glUniform1f(uniforms->sun_untinted_strength,sun.untinted_strength);
            glUniform4fv(uniforms->sun_close,1,sun.close);
            glUniform4fv(uniforms->sun_contact,1,sun.contact);
            glUniform4fv(uniforms->sun_eye,1,sun.eye);
            glUniform4fv(uniforms->sun_detail,1,sun.detail);
            glUniform4fv(uniforms->sun_region,4,sun.region);
        }
        glUniform4fv(uniforms->sun_color_radius,1,(const float[4]){sun.tint[0],sun.tint[1],sun.tint[2],sun.model ? sun.radius : 0});
    }
    if (uniforms->last_environment_mask != environment_model.enabled)
    {
        glUniform1i(uniforms->environment_mask, environment_model.enabled);
        uniforms->last_environment_mask = environment_model.enabled;
    }
    if (environment_model.enabled)
    {
        glBindTextures(11, 2, environment_model.depth);
        glBindSampler(11, 0); glBindSampler(12, 0);
        glUniformMatrix4fv(uniforms->environment_frames, 2, GL_FALSE, environment_model.frames);
        glUniform1f(uniforms->environment_radius, environment_model.radius);
        glUniform1i(uniforms->environment_filter, environment_model.soft);
    }
	if (uniforms->light < 0 && uniforms->other_light < 0) return;
	for (slot = 0; slot < 2; slot++)
	{
		int index = modern_shadows_map(slot);
		struct shadow_map const *receiver;
		if (index < 0 || index >= MODERN_SHADOW_LIGHTS || !maps[index].valid) continue;
		receiver = &maps[index];
		enabled |= 1 << slot;
		glBindTextures(slot ? 10 : 8, 1, &receiver->depth_cube[receiver->view_map && modern_shadows_view_receiver() ? 1 : 0]);
		glBindSampler(slot ? 10 : 8, 0);
		glUniform4fv(slot ? uniforms->other_light : uniforms->light, 1, receiver->light);
	}
	/* Uniform values belong to each linked program. Texture bindings above
	   still follow the receiver, including first-person and external draws. */
	if (uniforms->last_slots != enabled)
	{
		glUniform2f(uniforms->slots, (enabled & 1) != 0, (enabled & 2) != 0);
		uniforms->last_slots = enabled;
	}
	if (uniforms->last_filter != soft_filter)
	{
		glUniform1i(uniforms->filter, soft_filter);
		uniforms->last_filter = soft_filter;
	}
	glUniform1f(uniforms->extent, modern_shadows_world_extent());
}

#else
void modern_shadow_preload(int sunlight, int distant_sun, int fixtures, long sun_detail_range, int cheaper_filter) { (void)sunlight; (void)distant_sun; (void)fixtures; (void)sun_detail_range; (void)cheaper_filter; }
int modern_spot_mask(void) { return 0; }
void modern_environment_model_clear(void) {}
int modern_environment_model_active(void) { return 0; }
int modern_environment_model_reuse(void) { return 0; }
int modern_environment_model_begin(const float f[32], float r, int s) { return 0; }
void modern_environment_model_end(int c, int m) {}
void modern_environment_receivers(int enabled) {}
int modern_environment_marking(void) { return 0; }
void modern_environment_window(void) {}
void modern_environment_dispose(void) {}
int modern_environment_begin(const float f[16], float r, int s) { return 0; }
int modern_environment_end(int c, const float v[16], const float p[16], const float rgb[3], int handoff) { return 0; }
int modern_shadow_mesh_create(const struct modern_shadow_vertex *v, int nv, const unsigned short *i, int ni, int model) { return 0; }
int modern_shadow_draw(int mesh, const float *m, int n, const void *a, const float uv[8], int views, float camouflage) { return 0; }
int modern_shadow_begin(int slot, const float p[3], float r, int soft) { return 0; }
int modern_shadow_end(int view_receiver) { return 0; }
void modern_shadow_clear_draws(void) {}
void modern_shadow_change_bsp(void) {}
void modern_environment_invalidate_static(void) {}
void modern_shadow_dispose(void) {}
void modern_shadow_emit(struct xgpu_text *text, int receiver, int filter, int early_coverage) {
	(void)text; (void)receiver; (void)filter; (void)early_coverage;
}
void modern_shadow_uniforms_initialize(unsigned long p, struct modern_shadow_uniforms *u) { u->light = -1; }
void modern_shadow_bind(struct modern_shadow_uniforms *u) {}
#endif
