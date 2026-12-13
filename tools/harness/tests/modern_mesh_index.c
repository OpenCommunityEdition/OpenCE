#include "harness.h"
#include <stdint.h>

enum { SHADOW_PARTS = 2048, MESH_BUCKETS = 2 * SHADOW_PARTS };
struct vertex_buffer { int id; };
static struct { struct vertex_buffer *vertices; void *triangles; } parts[SHADOW_PARTS];
static unsigned short mesh_index[MESH_BUCKETS];
typedef unsigned short word;
#include "under_test.inc"

int main(void)
{
    static struct vertex_buffer vertices[64];
    static int triangles[32];
    unsigned i;
    word strip[] = {0,1,2,2,3,3,4,5,6};
    word triangles_list[] = {0,1,2, 1,1,2, 3,4,5, 0,1,0, 4,5,6, 3,4,4};
    word expected[] = {0,1,2, 3,4,5, 4,5,6};
    word invalid[] = {0,1,2, 7,7,1};
    word output[21];
    CHECK(shadow_model_indices(output, strip, 7, 1, 7) == 9 &&
          !memcmp(output, expected, sizeof(expected)), "strip connectors leave the adjacent triangles in order");
    CHECK(shadow_model_indices(output, triangles_list, 6, 0, 7) == 9 &&
          !memcmp(output, expected, sizeof(expected)), "drop only repeated indices from triangle lists");
    CHECK(shadow_model_indices(output, invalid, 2, 0, 7) == 0, "validate even repeated indices");
    CHECK(shadow_model_indices(output, strip + 1, 4, 1, 7) == 3 &&
          !memcmp(output, strip + 1, 3 * sizeof(word)), "keep an empty strip drawable without adding coverage");
    for (i = 0; i < SHADOW_PARTS; ++i)
    {
        struct vertex_buffer *v = vertices + i % 64;
        int *t = triangles + i / 64;
        unsigned b = mesh_bucket(v, t);
        CHECK(!mesh_index[b], "new pair must get a free bucket");
        parts[i].vertices = v; parts[i].triangles = t;
        mesh_index[b] = (unsigned short)(i + 1);
    }
    for (i = 0; i < SHADOW_PARTS; ++i)
        CHECK(mesh_index[mesh_bucket(parts[i].vertices, parts[i].triangles)] == i+1, "cache returns original mesh");
    memset(mesh_index,0,sizeof(mesh_index));
    CHECK(!mesh_index[mesh_bucket(vertices,triangles)], "reset releases previous map ownership");
    return 0;
}
