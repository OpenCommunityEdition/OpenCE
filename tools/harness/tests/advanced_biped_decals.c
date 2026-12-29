/* Run the actual mesh projection, skinning, attachment pool and view gate in
an asset-free two-node biped. The model and GPU buffers below are fixtures. */
#include "harness.h"
#include <math.h>

typedef unsigned long pixel32;
typedef struct { real scale; real_vector3d forward, left, up; real_point3d position; } real_matrix4x3;
typedef struct { real x0, x1, y0, y1; } real_rectangle2d;
typedef struct { real_vector3d n; real d; } real_plane3d;
#define _real_epsilon .0001f
#define VALID_INDEX(i,n) ((i)>=0 && (i)<(n))
#define MIN(a,b) ((a)<(b)?(a):(b))
#define MAX(a,b) ((a)>(b)?(a):(b))
#define PIN(x,a,b) ((x)<(a)?(a):((x)>(b)?(b):(x)))
#define valid_real(x) isfinite(x)
#define HALO_PORT_MAXIMUM_EFFECTS 64
#define HALO_PORT_MAXIMUM_OBJECTS_PER_MAP 64
#define MAXIMUM_REGIONS_PER_OBJECT 8
#define TICKS_PER_SECOND 30
#define TAG_BLOCK_GET_ELEMENT(block,index,type) (&((type *)(block)->address)[index])
#include "object_types.inc"
#define _object_invisible_bit 0
#define _object_forge_phased_bit 1
#define _object_no_collisions_bit 2
#define _collision_result_object 3
#define _collision_result_structure 2
#define _collision_result_media 1
#define _material_thick_metal 7
#define EFFECT_DEFINITION_TAG 1
#define DECAL_GROUP_TAG 2
#define MAXIMUM_EFFECT_EVENTS 32
#define MAXIMUM_EFFECT_PARTS_PER_EVENT 32

struct tag_block { long count; void *address; };
struct tag_reference { long index; };
struct projectile_material_response_definition { struct tag_reference default_effect; };
struct projectile_definition { struct { struct tag_block material_responses; } projectile; };
struct effect_definition { struct tag_block events; };
struct effect_event_definition { struct tag_block parts; };
struct effect_part_definition { unsigned long runtime_base_class_tag; struct tag_reference reference; real radius_modifier_lower_bound, radius_modifier_upper_bound; };
static struct effect_definition debug_effect;
static unsigned long random_seed = 123;
static int debug_parts;
static long debug_references[8];
static short debug_receiver;
short debug_advanced_decals;
static void *tag_get(long group, long index)
{ CHECK(group==EFFECT_DEFINITION_TAG && index==70,"wrong effect looked up"); return &debug_effect; }
static unsigned long *get_global_local_random_seed_address(void) { return &random_seed; }
static real real_seed_random_range(unsigned long *seed, real lower, real upper)
{ (*seed)++; return (lower+upper)*.5f; }
struct vertex_buffer { long count, offset; void *hardware_format; };
struct triangle_buffer { long count; void *hardware_format; };
struct model_geometry_part { struct vertex_buffer vertex_buffer; struct triangle_buffer triangle_buffer; };
struct model_geometry { struct tag_block parts; };
struct model_node { real_matrix4x3 runtime_default_inverse_matrix; };
struct model_region_permutation { short geometry_indices[5]; };
struct model_region { struct tag_block permutations; };
struct model { struct tag_block nodes, geometries, regions; };
struct object_definition { struct { struct { long index; } model; } object; };
struct object_datum { long definition_index; struct { unsigned long flags; short type; byte region_permutations[MAXIMUM_REGIONS_PER_OBJECT]; real bounding_sphere_radius; struct { short size; } node_matrices; } object; };
struct unit_datum { struct { real active_camouflage; } unit; };
struct collision_result { short type, node_index; long object_index; real_point3d point; real_plane3d plane; short region_index; };
struct fixture_headers { boolean valid; long maximum_count; };
static struct fixture_headers headers = { TRUE, 64 };
static struct fixture_headers *object_header_data = &headers;
static struct object_datum object;
static struct unit_datum unit;
static struct object_definition definition;
static struct model model;
static struct model_node nodes[2];
static struct model_geometry geometries[2];
static struct model_geometry_part parts[3];
static real_matrix4x3 pose[2];
static long object_index = 0x12340000, tick = 10;
static boolean decals_enabled = TRUE;
static struct { long scene_index; } render = {1};
static int forwarded;
static struct collision_result forwarded_collision;
static void decal_new_from_collision(long d, struct collision_result const *c, real_vector3d const *v,
	real r, boolean permanent, short sequence, void *editor)
{ (void)d; (void)v; (void)r; (void)permanent; (void)sequence; (void)editor; forwarded++; forwarded_collision = *c; }
static void decal_debug_impact_from_collision(long index, struct collision_result const *collision,
	real_vector3d const *direction, real radius)
{
	CHECK(debug_parts<8 && radius==1.f && direction->k==-1.f,"invalid test decal");
	debug_receiver=collision->type;
	debug_references[debug_parts++]=index;
	random_seed++;
}
static struct object_datum *object_try_and_get_and_verify_type(long index, unsigned long type)
{ return index == object_index && TEST_FLAG(type, object.object.type) ? &object : NULL; }
static struct unit_datum *unit_try_and_get(long index)
{
	CHECK(TEST_FLAG(_object_mask_unit, object.object.type), "nonunit queried as a unit");
	return index == object_index ? &unit : NULL;
}
static struct object_definition *object_definition_get(long index) { return index == object.definition_index ? &definition : NULL; }
static struct model *model_definition_get(long index) { return index == definition.object.model.index ? &model : NULL; }
static real_matrix4x3 *object_get_node_matrices(long index) { CHECK(index == object_index, "wrong object pose"); return pose; }
static long game_time_get(void) { return tick; }
static real dot_product3d(real_vector3d const *a, real_vector3d const *b) { return a->i*b->i + a->j*b->j + a->k*b->k; }
static real magnitude_squared3d(real_vector3d const *v) { return dot_product3d(v,v); }
static real reciprocal_square_root(real v) { return 1.f/sqrtf(v); }
static void scale_vector3d(real_vector3d const *v, real scale, real_vector3d *out) { out->i=v->i*scale; out->j=v->j*scale; out->k=v->k*scale; }
static real normalize3d(real_vector3d *v) { real m=sqrtf(magnitude_squared3d(v)); if (m < .0001f) return 0.f; scale_vector3d(v,1.f/m,v); return m; }
static void vector_from_points3d(real_point3d const *a, real_point3d const *b, real_vector3d *out) { out->i=b->x-a->x; out->j=b->y-a->y; out->k=b->z-a->z; }
static void cross_product3d(real_vector3d const *a, real_vector3d const *b, real_vector3d *out)
{ out->i=a->j*b->k-a->k*b->j; out->j=a->k*b->i-a->i*b->k; out->k=a->i*b->j-a->j*b->i; }
static void point_from_line3d(real_point3d const *p, real_vector3d const *v, real t, real_point3d *out)
{ out->x=p->x+t*v->i; out->y=p->y+t*v->j; out->z=p->z+t*v->k; }
static real distance_squared3d(real_point3d const *a, real_point3d const *b) { real_vector3d v; vector_from_points3d(a,b,&v); return magnitude_squared3d(&v); }
#include "matrix.inc"
/* All fixture inverse matrices are identity; real transform_point is compiled below. */
static void matrix4x3_multiply(real_matrix4x3 const *a, real_matrix4x3 const *b, real_matrix4x3 *out)
{ CHECK(b->scale==1.f && b->position.x==0.f && b->position.y==0.f && b->position.z==0.f, "fixture inverse changed"); *out=*a; }
#include "object_mesh.h"
#include "advanced_decals.h"
#include "advanced_biped_decals.h"
#include "advanced_decal_geometry.h"
static struct object_mesh mesh;
static struct object_mesh_vertex mesh_vertices[10];
static real weights[10];
/* The engine treats clockwise model triangles as front-facing. */
static unsigned short triangles[4][3] = {{0,2,1},{1,2,3},{4,6,5},{0,0,0}};
static struct object_mesh_triangle_source sources[4] = {{0,0,0,0},{0,0,0,0},{0,0,0,1},{0,0,0,0}};
static struct object_mesh lod_mesh;
static boolean lod_enabled;
static struct object_mesh_vertex lod_vertices[3];
static real lod_weights[3] = {1.f,1.f,1.f};
static unsigned short lod_triangles[1][3] = {{0,2,1}};
static struct object_mesh_triangle_source lod_sources[1] = {{0,0,1,0}};
#include "mesh_lod.inc"
struct object_mesh const *object_mesh_get_for_decals(long index) { return index == object_index ? &mesh : NULL; }
struct object_mesh const *object_mesh_get_for_decals_lod(long index, short level)
{ return index == object_index && lod_enabled && (level==3 || level==2) ? &lod_mesh : NULL; }
/* The engine debug allocator rejects null frees, unlike the C heap. */
static int mesh_allocations, mesh_fail_at = -1, mesh_allocation_attempts;
static void *mesh_malloc(size_t size)
{
	void *pointer;
	if (mesh_allocation_attempts++ == mesh_fail_at) return NULL;
	pointer = malloc(size);
	if (pointer) mesh_allocations++;
	return pointer;
}
static void mesh_free(void *pointer)
{
	CHECK(pointer && mesh_allocations > 0, "invalid debug allocator free");
	mesh_allocations--;
	free(pointer);
}
static struct object_datum *object_try_and_get(long index)
{ return index == object_index ? &object : NULL; }
/* The GPU reader is not needed to exercise the real cache's allocation. */
static boolean object_mesh_build(struct object_mesh *mesh, long model_index, byte const *permutations, short level)
{
	(void)permutations; (void)level;
	mesh->model_index = model_index;
	mesh->triangle_count = 1;
	return TRUE;
}
#define malloc(size) mesh_malloc(size)
#define free(pointer) mesh_free(pointer)
#include "mesh_cache.inc"
#undef free
#undef malloc
#include "advanced_decals.inc"
#include "advanced_decal_geometry.inc"
#include "advanced_biped_decals.inc"

static real_point3d camera = {.09f,.09f,1.f};
static short drawn_count;
static struct advanced_biped_draw_vertex captured[BIPED_DECAL_MAX_DRAW_VERTICES];
static byte drawn_alpha;
static void capture(struct advanced_biped_decal_style const *style, byte alpha, struct advanced_biped_draw_vertex const *v, short count)
{ CHECK(style->definition_index==42 && style->bitmap_index==2, "wrong decal style"); memcpy(captured,v,count*sizeof(*v)); drawn_count=count; drawn_alpha=alpha; }

static void setup(void)
{
	static real_point3d const positions[7] = {{0,0,0},{.2f,0,0},{0,.2f,0},{.2f,.2f,0},
		{.05f,.05f,-.002f},{.15f,.05f,-.002f},{.05f,.15f,-.002f}};
	real_matrix4x3 identity = {1,{1,0,0},{0,1,0},{0,0,1},{0,0,0}};
	short i;
	object.definition_index = 11; object.object.type = _object_type_biped; object.object.bounding_sphere_radius = .4f; object.object.node_matrices.size = sizeof(pose);
	definition.object.model.index = 12; model.nodes.count=2; model.nodes.address=nodes;
	model.geometries.count=1; model.geometries.address=geometries; geometries[0].parts.count=2; geometries[0].parts.address=parts;
	parts[0].vertex_buffer.hardware_format=&parts[0]; parts[0].triangle_buffer.hardware_format=&triangles[0];
	parts[0].vertex_buffer.count=4; parts[0].triangle_buffer.count=2;
	parts[1].vertex_buffer.hardware_format=&parts[1]; parts[1].triangle_buffer.hardware_format=&triangles[2];
	parts[1].vertex_buffer.count=3; parts[1].triangle_buffer.count=1;
	pose[0]=pose[1]=identity; nodes[0].runtime_default_inverse_matrix=nodes[1].runtime_default_inverse_matrix=identity;
	mesh.model_index=12; mesh.node_count=2; mesh.vertex_count=7; mesh.triangle_count=3;
	mesh.vertices=mesh_vertices; mesh.triangles=triangles; mesh.sources=sources; mesh.decal_weights=weights;
	for (i=0;i<7;i++) { mesh_vertices[i].position=positions[i]; mesh_vertices[i].nodes[0]=0; mesh_vertices[i].nodes[1]=1; weights[i]=(i==1 || i==3) ? 0.f : 1.f; }
	advanced_decals_begin_map(_decal_projection_advanced);
}

static void setup_lod(real z)
{
	static real_point3d const positions[3] = {{-.1f,-.1f,0},{.5f,-.1f,0},{-.1f,.5f,0}};
	short i;
	lod_enabled=TRUE;
	model.geometries.count=2; geometries[1].parts.count=1; geometries[1].parts.address=&parts[2];
	parts[2].vertex_buffer.hardware_format=&parts[2]; parts[2].triangle_buffer.hardware_format=&lod_triangles[0];
	parts[2].vertex_buffer.count=3; parts[2].triangle_buffer.count=1;
	lod_mesh.model_index=12; lod_mesh.node_count=2; lod_mesh.vertex_count=3; lod_mesh.triangle_count=1;
	lod_mesh.vertices=lod_vertices; lod_mesh.triangles=lod_triangles; lod_mesh.sources=lod_sources; lod_mesh.decal_weights=lod_weights;
	for(i=0;i<3;i++) { lod_vertices[i].position=positions[i]; lod_vertices[i].position.z=z; lod_vertices[i].nodes[0]=0; lod_vertices[i].nodes[1]=1; }
}

static boolean create_mark(void)
{
	struct collision_result collision = {_collision_result_object, 0, 0x12340000, {.09f,.09f,.1f}, {{0,0,1},.1f}}, hit;
	real_vector3d velocity = {0,0,-1};
	real_matrix4x3 basis = {1,{1,0,0},{0,1,0},{0,0,1},{0,0,0}};
	real_rectangle2d extent = {-.065f,.065f,-.065f,.065f}, sprite = {0,1,0,1};
	struct advanced_biped_decal_style style = {42,2,0,10,5.f,1.f,0xffffffffUL};
	CHECK(advanced_biped_prepare(&collision,&velocity,&hit), "no render hit");
	CHECK(fabsf(hit.point.z)<.00001f, "projection stayed on collision hull");
	basis.position=hit.point;
	return advanced_biped_store(&style,&basis,&extent,&sprite,.065f);
}

int main(int argc, char **argv)
{
	const char *case_name=argc>1?argv[1]:"";
	setup();
	CASE("deform")
	{
		short i, count;
		real_point3d before[BIPED_DECAL_MAX_DRAW_VERTICES];
		CHECK(create_mark(), "could not create mark");
		CHECK(advanced_decals_statistics()->count==1, "wrong pool count");
		CHECK(((struct biped_decal *)advanced_decals_get(advanced_decals_first())->data)->triangle_count==2, "mark leaked onto disconnected layer or lost seam");
		advanced_biped_record_depth(object_index,&parts[0].vertex_buffer,&parts[0].triangle_buffer,pose,2);
		advanced_biped_draw(0,0.f,&camera,capture);
		CHECK(drawn_count>3, "no clipped polygon submission");
		count=drawn_count;
		for(i=0;i<count;i++) { before[i]=captured[i].position; CHECK(fabsf(before[i].z)<.00001f,"floating decal"); }
		pose[1].position.z=.2f;
		render.scene_index++;
		advanced_biped_record_depth(object_index,&parts[0].vertex_buffer,&parts[0].triangle_buffer,pose,2);
		drawn_count=0; advanced_biped_draw(0,0.f,&camera,capture);
		CHECK(drawn_count==count,"animated geometry count changed");
		for(i=0;i<count;i++) CHECK(fabsf(captured[i].position.z-before[i].x)<.0001f,"decal did not deform with two-node triangle");
	}
	else CASE("render_pose")
	{
		short i, count;
		real_point3d before[BIPED_DECAL_MAX_DRAW_VERTICES];
		real_matrix4x3 render_pose[2];
		CHECK(create_mark(), "could not create mark");
		advanced_biped_record_depth(object_index,&parts[0].vertex_buffer,&parts[0].triangle_buffer,pose,2);
		advanced_biped_draw(0,0.f,&camera,capture);
		CHECK(drawn_count>3,"no initial mark");
		count=drawn_count;
		for(i=0;i<count;i++) before[i]=captured[i].position;
		render.scene_index++;
		render_pose[0]=pose[0]; render_pose[1]=pose[1]; render_pose[1].position.z=.2f;
		advanced_biped_record_depth(object_index,&parts[0].vertex_buffer,&parts[0].triangle_buffer,render_pose,2);
		render_pose[1].position.z=99.f; /* Renderer storage may have been reused. */
		drawn_count=0; advanced_biped_draw(0,0.f,&camera,capture);
		CHECK(drawn_count==count,"render pose not captured");
		for(i=0;i<count;i++) CHECK(fabsf(captured[i].position.z-before[i].x)<.0001f,"draw did not use captured skinning matrices");
		render.scene_index++;
		advanced_biped_record_depth(object_index,&parts[0].vertex_buffer,&parts[0].triangle_buffer,pose,1);
		drawn_count=0; advanced_biped_draw(0,0.f,&camera,capture);
		CHECK(!drawn_count,"incomplete node pose accepted");
	}
	else CASE("seams")
	{
		short i,j,count,first_triangle_vertices,shared=0;
		real_point3d before[BIPED_DECAL_MAX_DRAW_VERTICES];
		real fraction;
		/* The second triangle shares an edge with the first but bends away. */
		mesh_vertices[3].position.z=.03f;
		CHECK(create_mark(), "could not create mark");
		CHECK(((struct biped_decal *)advanced_decals_get(advanced_decals_first())->data)->triangle_count==2,"fixture lost adjoining triangle");
		first_triangle_vertices=(((struct biped_decal *)advanced_decals_get(advanced_decals_first())->data)->triangles[0].count-2)*3;
		pose[1].position.z=.2f;
		advanced_biped_record_depth(object_index,&parts[0].vertex_buffer,&parts[0].triangle_buffer,pose,2);
		advanced_biped_draw(0,0.f,&camera,capture);
		CHECK(drawn_count>3,"no unshifted mark");
		count=drawn_count;
		for(i=0;i<count;i++) before[i]=captured[i].position;
		advanced_biped_draw(0,1.f/256.f,&camera,capture);
		CHECK(drawn_count==count,"bias changed geometry count");
		fraction=(captured[0].position.z-before[0].z)/(camera.z-before[0].z);
		CHECK(fraction>0.f && fraction<.1f,"bias not towards camera");
		for(i=0;i<count;i++)
		{
			real_vector3d direction;
			real_point3d expected;
			vector_from_points3d(&before[i],&camera,&direction);
			point_from_line3d(&before[i],&direction,fraction,&expected);
			CHECK(distance_squared3d(&expected,&captured[i].position)<1.e-12f,"biased vertex left common view ray");
			for(j=0;j<i;j++)
				if(distance_squared3d(&before[i],&before[j])<1.e-12f)
				{
					CHECK(distance_squared3d(&captured[i].position,&captured[j].position)<1.e-12f,"shared edge separated");
					if (i>=first_triangle_vertices && j<first_triangle_vertices) shared++;
				}
		}
		CHECK(shared>0,"fixture did not contain shared vertices");
	}
	else CASE("split_seam")
	{
		struct biped_decal const *mark;
		real_point3d posed[10];
		short i;
		/* A mirrored boundary is duplicated, with a slightly displaced
		midpoint splitting one long edge into two short edges. */
		mesh.vertex_count=10; mesh.triangle_count=4;
		mesh_vertices[7].position=(real_point3d){.2002f,0,0};
		mesh_vertices[8].position=(real_point3d){.1001f,.1001f,0};
		mesh_vertices[9].position=(real_point3d){0,.2002f,0};
		for(i=7;i<10;i++) { mesh_vertices[i].nodes[0]=0; mesh_vertices[i].nodes[1]=1; weights[i]=1.f; }
		triangles[1][0]=8; triangles[1][1]=3; triangles[1][2]=7;
		triangles[3][0]=9; triangles[3][1]=3; triangles[3][2]=8;
		CHECK(create_mark(),"could not project split seam");
		mark=advanced_decals_get(advanced_decals_first())->data;
		CHECK(mark->triangle_count==3,"cut off at split edge or leaked onto disconnected layer");
		advanced_biped_record_depth(object_index,&parts[0].vertex_buffer,&parts[0].triangle_buffer,pose,2);
		advanced_biped_draw(0,0.f,&camera,capture);
		CHECK(drawn_count>6,"split seam missing submitted triangles");
		for(i=0;i<10;i++) posed[i]=mesh_vertices[i].position;
		CHECK(biped_triangles_share_edge(&mesh,posed,0,1),"near duplicated edge refused");
		for(i=7;i<10;i++) mesh_vertices[i].position.z=.003f;
		CHECK(!biped_triangles_share_edge(&mesh,posed,0,1),"unrelated pieces touching in pose connected");
	}
	else CASE("impact_side")
	{
		struct collision_result collision = {_collision_result_object,0,0x12340000,{.09f,.09f,-.03f},{{0,0,1},-.03f}}, hit;
		real_vector3d direction = {0,0,-1};
		real_matrix4x3 basis = {1,{1,0,0},{0,1,0},{0,0,1},{0,0,0}};
		real_rectangle2d extent = {-.025f,.025f,-.025f,.025f}, sprite = {0,1,0,1};
		struct advanced_biped_decal_style style = {42,2,0,10,5.f,1.f,0xffffffffUL};
		struct biped_decal const *mark;
		short i;
		/* Two oppositely facing walls, both inside the search segment.
		The collision hull may be slightly inside the drawn body. */
		for(i=4;i<7;i++) mesh_vertices[i].position.z=-.10f;
		triangles[2][1]=5; triangles[2][2]=6;
		CHECK(advanced_biped_prepare(&collision,&direction,&hit),"no chest hit");
		CHECK(fabsf(hit.point.z)<.0001f && hit.plane.n.k>.999f,"chest impact selected the back");
		basis.position=hit.point;
		CHECK(advanced_biped_store(&style,&basis,&extent,&sprite,.025f),"no chest mark");
		mark=advanced_decals_get(advanced_decals_first())->data;
		CHECK(mark->triangle_count>0,"no chest triangles");
		for(i=0;i<mark->triangle_count;i++) CHECK(mark->triangles[i].source.part_index==0,"chest mark contains back geometry");
		advanced_decals_clear();
		collision.point.z=-.07f; collision.plane.n.k=-1.f; collision.plane.d=.07f; direction.k=1.f;
		CHECK(advanced_biped_prepare(&collision,&direction,&hit),"no back hit");
		CHECK(fabsf(hit.point.z+.10f)<.0001f && hit.plane.n.k<-.999f,"back impact selected the chest");
		basis.position=hit.point; basis.up=hit.plane.n; basis.left.j=-1.f;
		CHECK(advanced_biped_store(&style,&basis,&extent,&sprite,.025f),"no back mark");
		mark=advanced_decals_get(advanced_decals_first())->data;
		CHECK(mark->triangle_count==1 && mark->triangles[0].source.part_index==1,"back mark contains chest geometry");
		/* The front is missing: refuse the exit surface, not a decal on it. */
		triangles[0][0]=4; triangles[0][1]=5; triangles[0][2]=6;
		mesh.triangle_count=1;
		collision.point.z=-.03f; collision.plane.n.k=1.f; collision.plane.d=-.03f; direction.k=-1.f;
		CHECK(!advanced_biped_prepare(&collision,&direction,&hit),"missing chest projected onto the exit surface");
	}
	else CASE("lod_backface")
	{
		struct biped_decal const *mark;
		setup_lod(-.015f);
		/* A nearby lower-LOD exit surface is not a matching front surface. */
		lod_triangles[0][1]=1; lod_triangles[0][2]=2;
		CHECK(create_mark(),"lower backface prevented the original mark");
		mark=advanced_decals_get(advanced_decals_first())->data;
		CHECK(mark->triangle_count==2,"lower LOD backface acquired a decal");
		advanced_biped_record_depth(object_index,&parts[2].vertex_buffer,&parts[2].triangle_buffer,pose,2);
		advanced_biped_draw(0,0.f,&camera,capture);
		CHECK(!drawn_count,"lower LOD backface drew a decal");
	}
	else CASE("lod")
	{
		struct biped_decal const *mark;
		unsigned int bytes;
		short high_count,i;
		setup_lod(-.015f);
		CHECK(create_mark(),"could not create LOD mark");
		mark=advanced_decals_get(advanced_decals_first())->data;
		CHECK(mark->triangle_count==3,"LOD variant missing or shared geometry duplicated");
		bytes=advanced_decals_statistics()->bytes;
		CHECK(advanced_decals_statistics()->count==1 && bytes==sizeof(*mark)+2*sizeof(mark->triangles[0]),
			"LOD geometry not counted in the one logical record");
		advanced_biped_record_depth(object_index,&parts[0].vertex_buffer,&parts[0].triangle_buffer,pose,2);
		advanced_biped_draw(0,0.f,&camera,capture);
		CHECK(drawn_count>3,"high LOD disappeared");
		high_count=drawn_count;
		for(i=0;i<drawn_count;i++) CHECK(fabsf(captured[i].position.z)<.0001f,"lower LOD projected while high was visible");
		render.scene_index++; pose[0].position.z=.12f;
		tick+=30; advanced_biped_update();
		advanced_biped_record_depth(object_index,&parts[2].vertex_buffer,&parts[2].triangle_buffer,pose,2);
		advanced_biped_draw(0,0.f,&camera,capture);
		CHECK(drawn_count>0,"mark disappeared at LOD transition");
		for(i=0;i<drawn_count;i++) CHECK(fabsf(captured[i].position.z-.105f)<.0001f,"LOD variant not on posed lower geometry");
		render.scene_index++; pose[0].position.z=0.f;
		advanced_biped_record_depth(object_index,&parts[0].vertex_buffer,&parts[0].triangle_buffer,pose,2);
		advanced_biped_draw(0,0.f,&camera,capture);
		CHECK(drawn_count==high_count && bytes==advanced_decals_statistics()->bytes &&
			advanced_decals_statistics()->created==1,"LOD switch reallocated or lost original mark");
		tick+=120; advanced_biped_update();
		CHECK(!advanced_decals_statistics()->count,"LOD mark did not expire as one record");
	}
	else CASE("lod_miss")
	{
		struct biped_decal const *mark;
		setup_lod(-.25f);
		CHECK(create_mark(),"lower LOD failure rejected the original mark");
		mark=advanced_decals_get(advanced_decals_first())->data;
		CHECK(mark->triangle_count==2,"distant lower surface acquired a decal");
		advanced_biped_record_depth(object_index,&parts[2].vertex_buffer,&parts[2].triangle_buffer,pose,2);
		advanced_biped_draw(0,0.f,&camera,capture);
		CHECK(!drawn_count,"unsupported lower surface drew floating geometry");
	}
	else CASE("lod_capacity")
	{
		real_matrix4x3 basis={1,{1,0,0},{0,1,0},{0,0,1},{.09f,.09f,0}};
		real_rectangle2d extent={-.065f,.065f,-.065f,.065f}, sprite={0,1,0,1};
		short i;
		CHECK(create_mark(),"could not create high-detail mark");
		/* Simulate a full set of earlier, distinct geometries, with space for
		only one more triangle. The next complete patch needs two. */
		for(i=0;i<BIPED_DECAL_MAX_TRIANGLES-1;i++) projected_triangles[i].source.geometry_index=123;
		CHECK(biped_decal_collect(prepared_mesh,posed_vertices,prepared_triangle,&basis,&extent,&sprite,.065f,
			BIPED_DECAL_MAX_TRIANGLES-1)==BIPED_DECAL_CLIP_TOO_COMPLEX,"partial LOD patch accepted over budget");
		CHECK(projected_triangles[BIPED_DECAL_MAX_TRIANGLES-2].source.geometry_index==123,
			"previous geometry overwritten when LOD was over budget");
		CHECK(advanced_decals_statistics()->count==1,"LOD capacity affected existing record");
	}
	else CASE("lod_selection")
	{
		struct model_region region;
		struct model_region_permutation permutation={{0,0,1,NONE,2}};
		byte permutations[MAXIMUM_REGIONS_PER_OBJECT]={0};
		model.geometries.count=3; model.regions.count=1; model.regions.address=&region;
		region.permutations.count=1; region.permutations.address=&permutation;
		CHECK(object_mesh_geometry_index(&model,&permutation,4)==2 &&
			object_mesh_geometry_index(&model,&permutation,3)==1 &&
			object_mesh_geometry_index(&model,&permutation,2)==1 &&
			object_mesh_geometry_index(&model,&permutation,1)==0,"LOD fallback chose wrong geometry");
		CHECK(object_mesh_lod_differs(&model,permutations,3) && !object_mesh_lod_differs(&model,permutations,2) &&
			object_mesh_lod_differs(&model,permutations,1) && !object_mesh_lod_differs(&model,permutations,0),
			"repeated LOD treated as unique or distinct LOD skipped");
	}
	else CASE("object_receivers")
	{
		struct collision_result collision = {_collision_result_object,0,0x12340000,{.09f,.09f,.1f},{{0,0,1},.1f}};
		struct collision_result hit;
		real_vector3d direction={0,0,-1};
		short type;
		for(type=0;type<NUMBER_OF_OBJECT_TYPES;type++)
		{
			boolean eligible=TEST_FLAG(_object_mask_unit | _object_mask_device | _object_mask_scenery,type);
			object.object.type=type;
			CHECK(advanced_biped_collision_receiver(&collision)==eligible,"wrong Advanced object eligibility");
			CHECK(advanced_biped_prepare(&collision,&direction,&hit)==eligible,"wrong Advanced projection eligibility");
			if (eligible)
			{
				CHECK(create_mark(),"eligible object could not create render mark");
				render.scene_index++; drawn_count=0;
				advanced_biped_record_depth(object_index,&parts[0].vertex_buffer,&parts[0].triangle_buffer,pose,2);
				advanced_biped_draw(0,0.f,&camera,capture);
				CHECK(drawn_count>0,"eligible object did not draw a render mark");
				advanced_decals_clear();
			}
		}
		object.object.type=_object_type_scenery;
		object.object.flags=FLAG(_object_no_collisions_bit);
		CHECK(!advanced_biped_collision_receiver(&collision),"no-collision object accepted");
		object.object.flags=FLAG(_object_invisible_bit);
		CHECK(!advanced_biped_collision_receiver(&collision),"invisible object accepted");
		object.object.flags=FLAG(_object_forge_phased_bit);
		CHECK(!advanced_biped_collision_receiver(&collision),"phased object accepted");
		object.object.flags=0;
		advanced_decals_update_mode(_decal_projection_basic,0);
		CHECK(!advanced_biped_collision_receiver(&collision),"Basic uses render geometry");
		advanced_decals_update_mode(_decal_projection_classic,0);
		CHECK(!advanced_biped_collision_receiver(&collision),"Classic uses render geometry");
	}
	else CASE("object_motion")
	{
		short type, i, count;
		real_point3d before[BIPED_DECAL_MAX_DRAW_VERTICES];
		static short const types[]={_object_type_scenery,_object_type_machine,_object_type_control,
			_object_type_light_fixture,_object_type_vehicle};
		for(type=0;type<sizeof(types)/sizeof(types[0]);type++)
		{
			object.object.type=types[type];
			pose[0].position.z=pose[1].position.z=0.f;
			CHECK(create_mark(),"object mark missing");
			render.scene_index++;
			advanced_biped_record_depth(object_index,&parts[0].vertex_buffer,&parts[0].triangle_buffer,pose,2);
			drawn_count=0; advanced_biped_draw(0,0.f,&camera,capture);
			CHECK(drawn_count>0,"object mark not drawn");
			count=drawn_count;
			for(i=0;i<count;i++) before[i]=captured[i].position;
			/* Translation of the whole model, plus a moving child node. */
			pose[0].position.z=1.f; pose[1].position.z=1.2f;
			render.scene_index++;
			advanced_biped_record_depth(object_index,&parts[0].vertex_buffer,&parts[0].triangle_buffer,pose,2);
			drawn_count=0; advanced_biped_draw(0,0.f,&camera,capture);
			CHECK(drawn_count==count,"moved object lost geometry");
			for(i=0;i<count;i++) CHECK(fabsf(captured[i].position.z-(1.f+before[i].x))<.0001f,
				"object decal did not follow its pose");
			/* BSP switch invalidates depth evidence even if the view index
			is unchanged, not the attachment or its lifetime. */
			advanced_biped_invalidate_view();
			advanced_biped_update();
			drawn_count=0; advanced_biped_draw(0,0.f,&camera,capture);
			CHECK(!drawn_count && advanced_decals_statistics()->count==1,"BSP switch erased mark or reused old view");
			advanced_biped_record_depth(object_index,&parts[0].vertex_buffer,&parts[0].triangle_buffer,pose,2);
			advanced_biped_draw(0,0.f,&camera,capture);
			CHECK(drawn_count==count,"object mark did not return in new BSP");
			advanced_decals_clear();
		}
	}
	else CASE("rigid_object")
	{
		real_point3d before[BIPED_DECAL_MAX_DRAW_VERTICES];
		short i, count;
		object.object.type=_object_type_scenery;
		model.nodes.count=mesh.node_count=1;
		object.object.node_matrices.size=sizeof(pose[0]);
		for(i=0;i<mesh.vertex_count;i++)
		{
			mesh_vertices[i].nodes[0]=mesh_vertices[i].nodes[1]=0;
			weights[i]=1.f;
		}
		CHECK(create_mark(),"rigid scenery did not receive mark");
		advanced_biped_record_depth(object_index,&parts[0].vertex_buffer,&parts[0].triangle_buffer,pose,1);
		advanced_biped_draw(0,0.f,&camera,capture);
		CHECK(drawn_count>0,"one-node scenery failed depth gate");
		count=drawn_count;
		for(i=0;i<count;i++) before[i]=captured[i].position;
		pose[0]=(real_matrix4x3){2.f,{0,1,0},{-1,0,0},{0,0,1},{1,2,3}};
		render.scene_index++; drawn_count=0;
		advanced_biped_record_depth(object_index,&parts[0].vertex_buffer,&parts[0].triangle_buffer,pose,1);
		advanced_biped_draw(0,0.f,&camera,capture);
		CHECK(drawn_count==count,"rigid object rotation or scale lost mark");
		for(i=0;i<count;i++) CHECK(fabsf(captured[i].position.x-(1.f-2.f*before[i].y))<.0001f &&
			fabsf(captured[i].position.y-(2.f+2.f*before[i].x))<.0001f &&
			fabsf(captured[i].position.z-3.f)<.0001f,"rigid object decal did not follow rotation and scale");
		object.object.region_permutations[0]=1;
		advanced_biped_update();
		CHECK(!advanced_decals_statistics()->count,"destroyed region kept old mark");
		object.object.region_permutations[0]=0;
		pose[0]=(real_matrix4x3){1.f,{1,0,0},{0,1,0},{0,0,1},{0,0,0}};
		CHECK(create_mark(),"rigid replacement mark missing");
		object_index++;
		advanced_biped_update();
		CHECK(!advanced_decals_statistics()->count,"reused scenery slot kept old mark");
	}
	else CASE("object_effect")
	{
		struct collision_result collision = {_collision_result_object,1,0x12340000,{.09f,.09f,.1f},{{0,0,1},.1f},0};
		real_vector3d inward={0,0,-1};
		long effect=0x56780000;
		object.object.type=_object_type_machine;
		CHECK(advanced_biped_record_impact(effect,&collision),"device impact not retained");
		pose[1].position.z=.3f;
		CHECK(advanced_biped_effect_impact(effect,object_index,1,42,&inward,1.f) &&
			fabsf(forwarded_collision.point.z-.4f)<.0001f,"delayed device impact did not follow its collision node");
		object.object.region_permutations[0]=1;
		CHECK(!advanced_biped_effect_impact(effect,object_index,1,42,&inward,1.f),"stale device impact accepted");
		object.object.region_permutations[0]=0;
		advanced_biped_forget_impact(effect);
		CHECK(!advanced_biped_effect_impact(effect,object_index,1,42,&inward,1.f),"forgotten impact reused");
	}
	else CASE("object_lod_visibility")
	{
		struct biped_decal const *mark;
		object.object.type=_object_type_vehicle;
		setup_lod(-.015f);
		CHECK(create_mark(),"vehicle render mark missing");
		mark=advanced_decals_get(advanced_decals_first())->data;
		CHECK(mark->triangle_count==3,"vehicle LOD representation missing");
		advanced_biped_record_depth(object_index,&parts[2].vertex_buffer,&parts[2].triangle_buffer,pose,2);
		advanced_biped_draw(0,0.f,&camera,capture);
		CHECK(drawn_count>0,"vehicle LOD mark not drawn");
		render.scene_index++; drawn_count=0; unit.unit.active_camouflage=1.f;
		advanced_biped_record_depth(object_index,&parts[2].vertex_buffer,&parts[2].triangle_buffer,pose,2);
		advanced_biped_draw(0,0.f,&camera,capture);
		CHECK(!drawn_count,"camouflaged vehicle revealed by mark");
		unit.unit.active_camouflage=0.f; render.scene_index++;
		advanced_biped_record_depth(object_index,&parts[2].vertex_buffer,&parts[2].triangle_buffer,pose,2);
		advanced_biped_draw(0,0.f,&camera,capture);
		CHECK(drawn_count>0,"vehicle mark failed to reappear");
		advanced_decals_update_mode(_decal_projection_basic,1);
		CHECK(advanced_decals_mode()==_decal_projection_advanced && advanced_decals_statistics()->count==1,
			"open menu cleared the vehicle mark");
		advanced_decals_update_mode(_decal_projection_basic,0);
		CHECK(!advanced_decals_statistics()->count,"mode exit retained Advanced vehicle mark");
		advanced_biped_reset();
	}
	else CASE("large_object_reach")
	{
		struct collision_result collision = {_collision_result_object,0,0x12340000,{.09f,.09f,.8f},{{0,0,1},.8f}};
		struct collision_result hit;
		real_vector3d direction = {0,0,-1};
		object.object.bounding_sphere_radius=3.f;
		CHECK(!advanced_biped_prepare(&collision,&direction,&hit),"biped reach widened");
		object.object.type=_object_type_scenery;
		CHECK(advanced_biped_prepare(&collision,&direction,&hit) && fabsf(hit.point.z)<.0001f,
			"large scenery hull did not reach visible geometry");
		object.object.bounding_sphere_radius=20.f; collision.point.z=2.1f;
		CHECK(!advanced_biped_prepare(&collision,&direction,&hit),"large object search not bounded");
	}
	else CASE("mesh_startup")
	{
		advanced_biped_reset();
		advanced_biped_reset();
		CHECK(!mesh_allocations, "empty cache allocated storage");
	}
	else CASE("mesh_allocation_failure")
	{
		int failure;
		for (failure = 0; failure < 4; failure++)
		{
			mesh_allocation_attempts = 0;
			mesh_fail_at = failure;
			CHECK(!object_mesh_get_strict(object_index, 4, &decal_mesh_kept, decal_mesh_permutations),
				"incomplete strict allocation accepted");
			CHECK(!mesh_allocations && !decal_mesh_kept.vertices && !decal_mesh_kept.triangles &&
				!decal_mesh_kept.sources && !decal_mesh_kept.decal_weights && decal_mesh_kept.key == NONE,
				"failed strict allocation retained storage");
		}
		for (failure = 0; failure < 2; failure++)
		{
			mesh_allocation_attempts = 0;
			mesh_fail_at = failure;
			CHECK(!object_mesh_get(object_index), "incomplete ordinary allocation accepted");
			CHECK(!mesh_allocations && !object_mesh_kept.vertices && !object_mesh_kept.triangles,
				"failed ordinary allocation retained storage");
		}
		mesh_fail_at = -1;
	}
	else CASE("mesh_cache_reset")
	{
		struct model_region region;
		struct model_region_permutation permutation = {{0,0,0,0,1}};
		model.geometries.count = 2;
		model.regions.count = 1;
		model.regions.address = &region;
		region.permutations.count = 1;
		region.permutations.address = &permutation;
		CHECK(object_mesh_get_strict(object_index, 4, &decal_mesh_kept, decal_mesh_permutations),
			"highest mesh not allocated");
		CHECK(object_mesh_get_strict(object_index, 3, &decal_lod_meshes[3], decal_lod_permutations[3]),
			"lower mesh not allocated");
		CHECK(mesh_allocations == 8, "wrong mesh allocation count");
		advanced_biped_reset();
		CHECK(!mesh_allocations && decal_mesh_kept.key == NONE && decal_lod_meshes[3].key == NONE,
			"cache reset retained storage");
		advanced_biped_reset();
		CHECK(object_mesh_get_strict(object_index, 4, &decal_mesh_kept, decal_mesh_permutations),
			"cache could not be reallocated");
		advanced_biped_reset();
		CHECK(!mesh_allocations, "reallocated cache leaked");
	}
	else CASE("visibility")
	{
		CHECK(create_mark(), "could not create mark");
		advanced_biped_draw(0,0.f,&camera,capture); CHECK(!drawn_count,"undrawn body revealed");
		advanced_biped_record_depth(object_index,&parts[1].vertex_buffer,&parts[1].triangle_buffer,pose,2);
		advanced_biped_draw(0,0.f,&camera,capture); CHECK(!drawn_count,"unmatched geometry revealed decal");
		render.scene_index++; unit.unit.active_camouflage=1.f;
		advanced_biped_record_depth(object_index,&parts[0].vertex_buffer,&parts[0].triangle_buffer,pose,2);
		advanced_biped_draw(0,0.f,&camera,capture); CHECK(!drawn_count,"camouflage revealed decal");
		unit.unit.active_camouflage=0.f; render.scene_index++;
		advanced_biped_record_depth(object_index,&parts[0].vertex_buffer,&parts[0].triangle_buffer,pose,2);
		advanced_biped_draw(0,0.f,&camera,capture); CHECK(drawn_count>0,"valid geometry did not restore decal");
		render.scene_index++; drawn_count=0;
		advanced_biped_draw(0,0.f,&camera,capture); CHECK(!drawn_count,"stale view stamp revealed decal");
	}
	else CASE("lifecycle")
	{
		CHECK(create_mark(), "could not create mark");
		tick+=135; advanced_biped_update();
		advanced_biped_record_depth(object_index,&parts[0].vertex_buffer,&parts[0].triangle_buffer,pose,2);
		advanced_biped_draw(0,0.f,&camera,capture); CHECK(drawn_count>0 && drawn_alpha>=126 && drawn_alpha<=129,"decay incorrect");
		tick+=15; advanced_biped_update(); CHECK(!advanced_decals_statistics()->count && advanced_decals_statistics()->expired==1,"expired mark retained");
		tick=10; CHECK(create_mark(),"could not create replacement");
		object.object.region_permutations[0]=1; advanced_biped_update();
		CHECK(!advanced_decals_statistics()->count && advanced_decals_statistics()->invalidated==1,"changed permutation retained mark");
		object.object.region_permutations[0]=0; CHECK(create_mark(),"could not create replacement");
		object_index++; advanced_biped_update(); CHECK(!advanced_decals_statistics()->count,"reused object slot retained mark");
	}
	else CASE("impact")
	{
		struct collision_result collision = {_collision_result_object,0,0x12340000,{.09f,.09f,.1f},{{0,0,1},.1f}};
		real_vector3d inward={0,0,-1}, outward={0,0,1};
		long effect=0x56780000;
		advanced_biped_record_impact(effect,&collision);
		pose[0].position.z=.4f;
		CHECK(!advanced_biped_effect_impact(effect,object_index,0,42,&outward,1.f),"outward part consumed");
		CHECK(advanced_biped_effect_impact(effect,object_index,0,42,&inward,1.f) && forwarded==1,"inward effect not forwarded");
		CHECK(fabsf(forwarded_collision.point.z-.5f)<.0001f,"delayed impact did not follow node");
		advanced_biped_forget_impact(effect);
		CHECK(!advanced_biped_effect_impact(effect,object_index,0,42,&inward,1.f),"stale effect slot retained");
		advanced_decals_update_mode(_decal_projection_basic,0);
		CHECK(!advanced_biped_collision_receiver(&collision),"Basic targeted biped mesh");
	}
	else CASE("metal_debug")
	{
		struct projectile_definition projectile;
		struct projectile_material_response_definition responses[8];
		struct effect_event_definition event;
		struct effect_part_definition parts[4] = {
			{DECAL_GROUP_TAG,{41},.5f,1.5f}, {123,{42},.5f,1.5f},
			{DECAL_GROUP_TAG,{NONE},.5f,1.5f}, {DECAL_GROUP_TAG,{43},1.f,1.f}
		};
		struct collision_result collision = {_collision_result_object,0,0x12340000,{.09f,.09f,.1f},{{0,0,1},.1f}};
		real_vector3d inward={0,0,-1}, outward={0,0,1};
		memset(responses,0,sizeof(responses));
		projectile.projectile.material_responses.count=8;
		projectile.projectile.material_responses.address=responses;
		responses[_material_thick_metal].default_effect.index=70;
		debug_effect.events.count=1; debug_effect.events.address=&event;
		event.parts.count=4; event.parts.address=parts;
		advanced_decal_debug_metal_impact(&projectile,71,&collision,&inward);
		CHECK(!debug_parts,"ordinary mode projected metal decal");
		debug_advanced_decals=_advanced_decal_debug_metal_impacts;
		advanced_decal_debug_metal_impact(&projectile,70,&collision,&inward);
		CHECK(!debug_parts,"ordinary metal impact duplicated");
		advanced_decal_debug_metal_impact(&projectile,71,&collision,&outward);
		CHECK(!debug_parts,"outward impact projected");
		collision.type=_collision_result_media;
		advanced_decal_debug_metal_impact(&projectile,71,&collision,&inward);
		CHECK(!debug_parts,"media received test decal");
		collision.type=_collision_result_object;
		projectile.projectile.material_responses.count=7;
		advanced_decal_debug_metal_impact(&projectile,71,&collision,&inward);
		CHECK(!debug_parts,"absent metal response used");
		projectile.projectile.material_responses.count=8;
		advanced_decal_debug_metal_impact(&projectile,71,&collision,&inward);
		CHECK(debug_parts==2 && debug_receiver==_collision_result_object &&
			debug_references[0]==41 && debug_references[1]==43,"non-decal part projected or a decal missing");
		CHECK(random_seed==123,"debug changed the local random stream");
		collision.type=_collision_result_structure;
		advanced_decal_debug_metal_impact(&projectile,71,&collision,&inward);
		CHECK(debug_parts==4 && debug_receiver==_collision_result_structure,"structure receiver excluded");
		decals_enabled=FALSE;
		advanced_decal_debug_metal_impact(&projectile,71,&collision,&inward);
		CHECK(debug_parts==4,"disabled decals still projected");
		decals_enabled=TRUE;
		advanced_decals_update_mode(_decal_projection_basic,0);
		advanced_decal_debug_metal_impact(&projectile,71,&collision,&inward);
		CHECK(debug_parts==4 && random_seed==123,"Basic mode projected test decal");
	}
	else CASE("ray_clip")
	{
		real_point3d points[3]={{0,0,0},{0,.001f,0},{.001f,0,0}}, origin={.0002f,.0002f,.01f};
		real_vector3d inward={0,0,-1}, outward={0,0,1}, normal;
		real distance;
		CHECK(advanced_decal_ray_triangle(points,&origin,&inward,.02f,&distance,&normal),"small valid triangle rejected");
		CHECK(normal.k > .999f,"clockwise triangle normal points inward");
		CHECK(!advanced_decal_ray_triangle(points,&origin,&outward,.02f,&distance,&normal),"backface accepted");
		CHECK(!advanced_decal_ray_triangle(points,&origin,&inward,.001f,&distance,&normal),"out of reach accepted");
	}
	else return 2;
	advanced_decals_end_map(); advanced_biped_reset(); return 0;
}
