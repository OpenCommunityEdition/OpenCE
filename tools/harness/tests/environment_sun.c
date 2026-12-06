#include "harness.h"
#include <string.h>
#include <math.h>
#define REAL_MAX 3.4e38f
#define MAX(a,b) ((a)>(b)?(a):(b))
#define MIN(a,b) ((a)<(b)?(a):(b))
#define VALID_INDEX(i,n) ((i)>=0 && (i)<(n))
typedef struct { real_vector3d n; float d; } real_plane3d;
struct block { int count; void *address; };
struct structure_leaf { int cluster_index, first_surface_reference_index, surface_reference_count; };
struct structure_cluster { short sky_index; };
static struct { struct block leaves, surfaces, surface_references, clusters; } bsp, *cached_bsp=&bsp;
#define TAG_BLOCK_GET_ELEMENT(b,i,t) (((t *)(b)->address)+(i))
static struct {
    struct { real_plane3d world_planes[6]; } frustum;
    struct { real_point3d position; real_vector3d forward; } camera;
    short local_player_index;
} render;
static short player_control_get_unit_index(short player) { return 7; }
static int object_try_and_get(long unit) { return unit == 7; }
static void object_get_bounding_sphere(long unit,real_point3d *center,float *extent)
{ *center=(real_point3d){1,2,3}; *extent=.6f; }
static void render_interpolation_object_point(long unit,real_point3d *center) { center->x+=.25f; }
static unsigned char *sun_surface_sky;
static struct { float minimum[3], maximum[3]; } parts[1];
static real dot_product3d(const real_vector3d *a,const real_vector3d *b)
{ return a->i*b->i+a->j*b->j+a->k*b->k; }
static real plane3d_distance_to_point(const real_plane3d *p,const real_point3d *v)
{ return p->n.i*v->x+p->n.j*v->y+p->n.k*v->z-p->d; }
#include "under_test.inc"
int main(void)
{
    real_point3d center={3,0,0};
    real_vector3d toward={1,0,0};
    long refs[][2]={{0,0},{1,0},{1,0},{2,0}};
    struct structure_leaf leaves[]={{0,0,2},{1,2,2}};
    struct structure_cluster skies[]={{0},{-1}};
    for (int range=4;range<=20;range+=4) {
        float extent=modern_sun_detail_extent((float)range);
        for (int scale=1;scale<=range/4;scale++) {
            float texel=2.f*extent/(1024*scale);
            float shift=(sun_snap_detail(3.77f,extent)-sun_snap_detail(-1.02f,extent))/texel;
            CHECK(fabsf(shift-roundf(shift))<.001f,"panning shifts cutout shadows by whole texels");
        }
    }
    {
        float frame[16]={1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
        float far_origin[3]={0},offset[2]={18,0};
        struct sun_bsp_clip clip={frame,far_origin,36,SUN_TILE_NEAR|SUN_TILE_FAR|SUN_TILE_DETAIL,offset,4};
        parts[0].minimum[0]=parts[0].maximum[0]=20;
        CHECK(sun_mesh_tiles(0,&clip,12)==(SUN_TILE_DETAIL|SUN_TILE_FAR),"BSP can cast into scoped detail outside the near map");
        parts[0].minimum[0]=parts[0].maximum[0]=3;
        CHECK(sun_mesh_tiles(0,&clip,12)==(SUN_TILE_NEAR|SUN_TILE_FAR),"four-unit detail excludes a distant BSP mesh");
        clip.detail_radius=20;
        CHECK(sun_mesh_tiles(0,&clip,12)==clip.tiles,"extending detail admits the same geometry");
    }
    {
        real_point3d focus;
        render.camera.position=(real_point3d){1.25f,2,3.5f};
        for (int i=0;i<=4;i++) {
            render.camera.forward=(real_vector3d){0,1,-1.f+i*.5f};
            CHECK(fabsf(sun_player_detail(&focus)-.69f)<1.e-5f &&
                focus.x==1.25f && focus.y==2.f && focus.z==3.f,
                "turning in place preserves player texel density and the interpolated tile centre");
        }
        render.camera.position.x+=5;
        CHECK(fabsf(sun_player_detail(&focus)-.69f)<1.e-5f,"third-person camera distance preserves texel density");
    }
    render.frustum.world_planes[0]=(real_plane3d){{1,0,0},1};
    render.frustum.world_planes[1]=(real_plane3d){{-1,0,0},1};
    render.frustum.world_planes[2]=(real_plane3d){{0,1,0},1};
    CHECK(sun_reaches_view(&center,.25f,&toward),"off-camera caster reaches visible ground");
    toward.i=-1;
    CHECK(!sun_reaches_view(&center,.25f,&toward),"caster projects farther outside");
    center.x=0;center.y=1.2f;
    CHECK(sun_reaches_view(&center,.25f,&toward),"sphere straddling the edge survives");
    center.y=1.3f;
    CHECK(!sun_reaches_view(&center,.25f,&toward),"parallel ray misses the view");
    /* A turn puts a caster behind the near plane. Its long shadow can
       still cross the visible ground in front of the camera. */
    memset(&render.frustum,0,sizeof(render.frustum));
    render.frustum.world_planes[0]=(real_plane3d){{-1,0,0},-.05f};
    center=(real_point3d){-5,0,0};toward=(real_vector3d){-1,0,0};
    CHECK(sun_reaches_view(&center,.1f,&toward),"long shadow from behind the camera");
    toward.i=1;
    CHECK(!sun_reaches_view(&center,.1f,&toward),"wholly rearward shadow");
    center=(real_point3d){1,1,0};toward=(real_vector3d){0,0,1};
    render.frustum.world_planes[1]=(real_plane3d){{-.5f,.8660254f,0},0};
    CHECK(!sun_reaches_view(&center,.1f,&toward),"outside a narrow FOV");
    render.frustum.world_planes[1]=(real_plane3d){{-.8660254f,.5f,0},0};
    CHECK(sun_reaches_view(&center,.1f,&toward),"inside a wide FOV");
    bsp.surfaces.count=4;
    bsp.surface_references=(struct block){4,refs};
    bsp.leaves=(struct block){2,leaves};
    bsp.clusters=(struct block){2,skies};
    CHECK(sun_classify_surfaces(),"BSP ownership available");
    CHECK(sun_surface_sky[0]==0 && sun_surface_sky[1]==255 &&
        sun_surface_sky[2]==255 && sun_surface_sky[3]==254,
        "only a positively identified single-sky triangle may receive sunlight");
    free(sun_surface_sky);
    return 0;
}
