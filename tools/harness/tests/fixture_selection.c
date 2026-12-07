#include "harness.h"
#include <math.h>
#define MAX(a,b) ((a)>(b)?(a):(b))
typedef struct {real_vector3d n; float d;} real_plane3d;
static struct {struct {real_point3d position;} camera;struct {real_plane3d world_planes[6];} frustum;} render;
static float dot_product3d(const real_vector3d *a,const real_vector3d *b){return a->i*b->i+a->j*b->j+a->k*b->k;}
static void vector_from_points3d(const real_point3d *a,const real_point3d *b,real_vector3d *v){*v=(real_vector3d){b->x-a->x,b->y-a->y,b->z-a->z};}
static real distance_squared3d(const real_point3d *a,const real_point3d *b){real_vector3d v;vector_from_points3d(a,b,&v);return dot_product3d(&v,&v);}
static void point_from_line3d(const real_point3d *p,const real_vector3d *v,real d,real_point3d *out){*out=(real_point3d){p->x+d*v->i,p->y+d*v->j,p->z+d*v->k};}
static real plane3d_distance_to_point(const real_plane3d *p,const real_point3d *v){return p->n.i*v->x+p->n.j*v->y+p->n.k*v->z-p->d;}
static int collect_fixture_families(void){return 3;}
#include "under_test.inc"
int main(void){
 struct spot_source slots[2]={0}, lamp={0};
 long objects[3]={0};
 fixture_families[0]=(struct fixture_family){10,{0,0,3},.2f};
 fixture_families[1]=(struct fixture_family){20,{0,0,4},.5f};
 fixture_families[2]=(struct fixture_family){30,{0,0,-4},.5f};
 fixture_family_count=NONE;expanded_fixtures=1;lamp.angle=.6f;lamp.axis.k=1;lamp.range=6;lamp.origin.z=1;
 admit_fixture(slots,lamp);
 lamp.origin.z=.5f;admit_fixture(slots,lamp);
 lamp.range=.1f;lamp.origin.z=0;admit_fixture(slots,lamp);
 CHECK(slots[0].origin.z==.5f && slots[1].origin.z==1,"empty nearby light leaves both contributing shadows selected");
 CHECK(fixture_casters(&slots[0],objects)==2 && objects[0]==10 && objects[1]==20,"all intersecting families contribute");
 expanded_fixtures=0;admit_fixture(slots,lamp);
 CHECK(slots[0].origin.z==0,"original mode retains proximity selection");
 return 0;
}
