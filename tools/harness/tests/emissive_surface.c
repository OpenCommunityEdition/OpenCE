#include "harness.h"
#include <float.h>
#include <math.h>
#include <stdint.h>
#define MIN(a,b) ((a)<(b)?(a):(b))
#define MAX(a,b) ((a)>(b)?(a):(b))
#define PIN(v,a,b) MAX(a,MIN(b,v))
#define REAL_MAX FLT_MAX
typedef unsigned char BYTE;
typedef struct { float n[3]; } xyz;
#define real_point3d xyz
#define real_vector3d xyz
typedef union { struct { float red,green,blue; }; float n[3]; } real_rgb_color;
struct shader_radiosity_properties { float power; real_rgb_color color_of_emitted_light; };
static struct { struct { struct shader_radiosity_properties radiosity; } base; } shader;
#define shader_definition_get(i) (&shader)
struct structure_material {
    struct { int index; } shader;
    int first_surface_index, surface_count;
    struct { int count,type; BYTE *hardware_format; } vertices;
};
struct structure_surface { unsigned short vertex_indices[3]; };
static struct { struct { int count; struct structure_surface *address; } surfaces; } bsp, *cached_bsp=&bsp;
static struct spot_source *patches;
static int patch_count,patch_capacity,locks;
static const xyz zero;
static const xyz *global_zero_vector3d=&zero;
enum { _rasterizer_vertex_type_environment_compressed, _rasterizer_vertex_type_environment_uncompressed, D3DLOCK_READONLY };
static int rasterizer_geometry_get_vertex_size(int type) { return 24; }
#define IDirect3DVertexBuffer8_Lock(v,o,size,out,flags) (*(out)=(v), locks++)
#define IDirect3DVertexBuffer8_Unlock(v) (locks--)
static xyz uncompress_int32_to_real_vector3d(unsigned long v) { return zero; }
static float dot_product3d(const xyz *a,const xyz *b) { return a->n[0]*b->n[0]+a->n[1]*b->n[1]+a->n[2]*b->n[2]; }
static void vector_from_points3d(const xyz *a,const xyz *b,xyz *v) { for(int i=0;i<3;i++) v->n[i]=b->n[i]-a->n[i]; }
static float distance_squared3d(const xyz *a,const xyz *b) { xyz d;vector_from_points3d(a,b,&d);return dot_product3d(&d,&d); }
static void scale_vector3d(const xyz *a,float s,xyz *b) { for(int i=0;i<3;i++) b->n[i]=a->n[i]*s; }
static float magnitude3d(const xyz *v) { return sqrtf(dot_product3d(v,v)); }
static float normalize3d(xyz *n) { float size=sqrtf(dot_product3d(n,n));if(size>0) scale_vector3d(n,1.f/size,n);return size; }
static void add_vectors3d(const xyz *a,const xyz *b,xyz *v) { for(int i=0;i<3;i++) v->n[i]=a->n[i]+b->n[i]; }
static void cross_product3d(const xyz *a,const xyz *b,xyz *v) {
    for(int i=0;i<3;i++) v->n[i]=a->n[(i+1)%3]*b->n[(i+2)%3]-a->n[(i+2)%3]*b->n[(i+1)%3];
}
static void point_from_line3d(const xyz *p,const xyz *v,float t,xyz *out) {
    for(int i=0;i<3;i++) out->n[i]=p->n[i]+v->n[i]*t;
}
#include "under_test.inc"
int main(void)
{
    enum { count=300 };
    struct { xyz point, normal; } vertices[3*count]={0};
    struct structure_surface faces[count];
    struct structure_material m={{1},0,count,{3*count,_rasterizer_vertex_type_environment_uncompressed,(BYTE *)vertices}};
    bsp.surfaces.count=count;
    bsp.surfaces.address=faces;
    for(int i=0;i<count;i++) for(int j=0;j<3;j++) {
        int v=3*i+j;
        faces[i].vertex_indices[j]=v;
        vertices[v].point.n[0]=2.f*i+(j==1);
        vertices[v].point.n[1]=(j==2);
        vertices[v].normal.n[2]=1.f;
    }
    shader.base.radiosity.color_of_emitted_light.green=.5f;
    material_patches(&m);
    CHECK(!patch_count && !locks,"zero-power material emits nothing");
    shader.base.radiosity.power=8.f;
    legacy_material_patches(&m);
    CHECK(!patch_count && !locks,"original fixture path skips large materials");
    m.surface_count=1;legacy_material_patches(&m);
    CHECK(patch_count==1 && !patches[0].emitting_area && patches[0].range==2.f &&
        fabsf(patches[0].color[1]-.2f)<.0001f,"original flat projector keeps its colour and reach");
    for(int i=0;i<300;i++) legacy_material_patches(&m);
    CHECK(patch_count==256 && !locks,"original BSP projector limit");
    patch_count=0;m.surface_count=count;
    material_patches(&m);
    CHECK(patch_count==count && !locks,"every island of a large BSP material is eligible");
    CHECK(patches[299].emitting_area==.5f && patches[299].range==2.f,"triangle area determines reach");
    CHECK(fabsf(patches[0].color[1]-1.6f)<.0001f && patches[0].color[0]==0,"authored power scales emitted RGB");
    patch_count=0;m.surface_count=2;
    faces[1].vertex_indices[0]=0;faces[1].vertex_indices[1]=1;
    vertices[5].point=(xyz){{0,0,1}};
    material_patches(&m);
    CHECK(patch_count==2,"a crease emits from both planes");
    patch_count=0;legacy_material_patches(&m);
    CHECK(!patch_count,"original path rejects a connected crease");
    patch_count=0;m.first_surface_index=count-1;material_patches(&m);
    CHECK(!patch_count && !locks,"out-of-bounds material rejected before locking");
    patch_count=0;m.first_surface_index=0;m.surface_count=1;
    vertices[1].point.n[0]=24.f;
    material_patches(&m);
    {
        float area=0.f, near=24.f, far=0.f;
        for(int i=0;i<patch_count;i++) {
            area+=patches[i].emitting_area;
            near=MIN(near,patches[i].origin.n[0]);far=MAX(far,patches[i].origin.n[0]);
        }
        CHECK(near<3.f && far>18.f && fabsf(area-12.f)<.001f,"long strips retain emitting area and sources along their length");
    }
    free(patches);
    return 0;
}
