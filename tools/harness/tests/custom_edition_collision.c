#include "harness.h"
#include <limits.h>
#include <float.h>
#include <math.h>

typedef struct { real_vector3d n; real d; } real_plane3d;
struct tag_block { long count; void *address; };
struct bsp2d { struct tag_block nodes; };
struct bsp3d { struct tag_block nodes, planes; };
struct tag_validation { int corrections, refused, pass; byte *structure; char const *field_name; };
static struct { boolean custom_edition; } tag_validate_globals;
#define REAL_MAX FLT_MAX
#define MAXIMUM_EDGES_PER_COLLISION_SURFACE 8
#define VALID_INDEX(i, n) ((i) >= 0 && (i) < (n))
#define tag_validate_correct(v, ...) ((v)->corrections++)
#define tag_validate_refuse(v, ...) ((v)->refused++)
#define validate_data_extent(...) abort()
#define validate_block_extent(...) abort()
#define validate_element(...) abort()
#define validate_value(...) abort()
#define COLLISION_BSP_FIELDS(schema, check) TAG_SCHEMA_END
#include "under_test.inc"

/* Two adjacent faces of a tetrahedron share an edge. Changing its two
   owners in separate passes would lose one of them. */
static struct collision_edge const original[] = {
    {{0,2}, {1,4}, {0,2}}, {{2,1}, {2,5}, {0,3}}, {{1,0}, {0,3}, {0,1}},
    {{1,3}, {4,1}, {1,3}}, {{3,0}, {2,5}, {1,2}}, {{3,2}, {0,3}, {2,3}}
};

int main(int argc, char **argv)
{
    char const *case_name = argv[1];
    struct tag_validation validation = {0};
    struct tag_schema_definition const model = TAG_SCHEMA_DEFINITION(bsp, struct collision_bsp, collision_model_bsp_fields);
    struct collision_bsp bsp = {0};
    struct collision_edge edges[7], before[7];
    struct collision_surface surfaces[] = {{0,0}, {1,3}, {2,4}, {3,1}};
    struct collision_vertex vertices[] = {{{0,0,0},0}, {{1,0,0},1}, {{0,1,0},1}, {{0,0,1},3}};
    struct bsp2d_reference references[] = {{1,LONG_MIN+1}, {0,LONG_MIN}, {2,LONG_MIN+2}, {3,LONG_MIN+3}};
    real_plane3d planes[] = {{{0,0,-1},0}, {{0,-1,0},0}, {{-1,0,0},0}, {{.57735f,.57735f,.57735f},.57735f}};
    int i, j, corrected = !strcmp(case_name,"swapped-starts") || !strcmp(case_name,"swapped-owners");
    int accepted = corrected || !strcmp(case_name,"unchanged");

    bsp.bsp3d.planes = (struct tag_block){4,planes};
    bsp.bsp2d_references = (struct tag_block){4,references};
    bsp.surfaces = (struct tag_block){4,surfaces};
    bsp.edges = (struct tag_block){6,edges};
    bsp.vertices = (struct tag_block){4,vertices};
    memcpy(edges,original,sizeof(original));
    edges[6] = edges[0];
    CASE("swapped-starts") { surfaces[0].first_edge_index = 3; surfaces[1].first_edge_index = 0; }
    else if (strcmp(case_name,"unchanged"))
        for (i=0; i<6; ++i)
            for (j=0; j<2; ++j)
                if (edges[i].surface_indices[j] < 2) edges[i].surface_indices[j] ^= 1;
    CASE("wrong-plane") planes[1] = planes[0];
    CASE("wrong-reference") references[0].plane_designator = 2;
    CASE("missing-reference") bsp.bsp2d_references.count = 1;
    CASE("broken-link") edges[2].edge_indices[0] = 7;
    CASE("stray-edge") { edges[6] = edges[0]; bsp.edges.count = 7; }
    CASE("bad-vertex") edges[0].vertex_indices[0] = -1;
    CASE("disconnected") edges[0].vertex_indices[1] = 3;
    CASE("flat") vertices[3].point = vertices[1].point;
    CASE("reversed") planes[1].n.j = 1;
    CASE("bad-plane") surfaces[0].plane_designator = 4;
    CASE("bad-start") surfaces[0].first_edge_index = -1;
    CASE("conflicting-reference") references[2].root_index = LONG_MIN;
    CASE("conflicting-plane") references[2].plane_designator = 0;
    CASE("indirect") bsp.bsp2d.nodes.count = 1;
    CASE("one-way") surfaces[1].first_edge_index = 0;
    CASE("ambiguous") { planes[1] = planes[0]; vertices[3].point = (real_point3d){0,-1,0}; }
    CASE("nan") vertices[3].point.y = NAN;
    memcpy(before, edges, sizeof(edges));
    tag_validate_globals.custom_edition = strcmp(case_name,"xbox") != 0;
    validation.pass = _pass_extents;
    validate_fields(&validation,(byte *)&bsp,&model);
    CHECK(!validation.corrections, "changed before extents passed");
    validation.pass = _pass_values;
    validate_fields(&validation,(byte *)&bsp,&model);
    CHECK(validation.corrections == corrected, "unexpected reconstruction");
    validation.pass = _pass_checks;
    validate_fields(&validation,(byte *)&bsp,&model);
    CHECK(validation.corrections == corrected, "changed during checks");
    CHECK(collision_surfaces_check(&validation,&bsp) == accepted, "unexpected validation result");
    CHECK(validation.refused == !accepted, "unexpected diagnostic");
    CHECK(!memcmp(edges,accepted ? original : before,sizeof(original)), "wrong owners or links");
    CHECK(!accepted || (surfaces[0].first_edge_index == 0 && surfaces[1].first_edge_index == 3), "wrong starts");
    return 0;
}
