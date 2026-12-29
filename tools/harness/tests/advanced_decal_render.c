/* Test the actual mesh decal draw path, tracking its render state and geometry. */
#include "harness.h"
typedef unsigned long pixel32;
typedef struct { float a,r,g,b; } real_argb_color;
static real_argb_color magenta = {1,1,0,1};
static real_argb_color const *global_real_argb_magenta = &magenta;
#include "advanced_biped_decals.h"
struct decal_vertex { real_point3d position; unsigned long texcoord; };
struct decal_definition { int shader; };
static struct decal_definition definition;
static struct decal_definition const *decal_definition_get(long index) { CHECK(index==42,"wrong definition"); return &definition; }
static struct { short statistics_mode; } rasterizer_debug_options = {2};
static struct { long decal_draw_count, decal_triangle_count, decal_vertex_count; } rasterizer_frame_statistics;
static struct { long scene_index; } render = {1};
enum { PIXEL32_COMPONENT_MASK=255, _rasterizer_statistics_mode_geometry=2, D3DPT_QUADLIST=1,
	D3DRS_ZFUNC=1, D3DRS_CULLMODE=2, D3DCMP_ALWAYS=3, D3DCMP_LESSEQUAL=4, D3DCULL_NONE=5, D3DCULL_CCW=6 };
static short debug_advanced_decals;
static long advanced_debug_scene=NONE;
static short advanced_debug_triangles;
static int depth=D3DCMP_LESSEQUAL, cull=D3DCULL_CCW, during_depth, during_cull, vertices, outlines, shaders;
static real_point3d emitted[4];
static boolean drawing;
static byte rgba[4];
static void rasterizer_decal_set_shader(int const *shader, short bitmap_index)
{ CHECK(shader==&definition.shader && bitmap_index==2,"wrong shader or bitmap"); shaders++; }
static void set_state(int state, int value)
{ CHECK(!drawing,"state changed during immediate draw"); if(state==D3DRS_ZFUNC) depth=value; else if(state==D3DRS_CULLMODE) cull=value; else CHECK(FALSE,"unexpected state"); }
static void begin(int primitive)
{ CHECK(primitive==D3DPT_QUADLIST && !drawing,"wrong primitive"); drawing=TRUE; vertices=0; during_depth=depth; during_cull=cull; }
static void end(void) { CHECK(drawing,"draw not begun"); drawing=FALSE; }
static void rasterizer_decal_set_vertex(struct decal_vertex const *v, byte const *color)
{ CHECK(drawing && vertices<4,"wrong vertex count"); emitted[vertices++]=v->position; memcpy(rgba,color,4); }
static void rasterizer_debug_triangle(real_point3d const *a, real_point3d const *b, real_point3d const *c, real_argb_color const *color)
{ CHECK(a->x==0 && b->x==1 && c->y==1 && color==global_real_argb_magenta,"wrong debug geometry"); outlines++; }
#define IDirect3DDevice8_SetRenderState(device,state,value) set_state(state,value)
#define IDirect3DDevice8_Begin(device,primitive) begin(primitive)
#define IDirect3DDevice8_End(device) end()
#include "under_test.inc"

int main(int argc, char **argv)
{
	int mode=argc>1?atoi(argv[1]):0;
	struct advanced_biped_decal_style style={42,2,0,0,5.f,1.f,0xffffffffUL};
	struct advanced_biped_draw_vertex v[3]={{{0,0,0},0},{{1,0,0},32767},{{0,1,0},32767UL<<16}};
	int i;
	debug_advanced_decals=(short)mode;
	for(i=0;i<100;i++) rasterizer_draw_advanced_biped(&style,255,v,3);
	CHECK(vertices==4 && emitted[0].x==emitted[3].x && emitted[0].y==emitted[3].y,"triangle quad not closed");
	CHECK(depth==D3DCMP_LESSEQUAL && cull==D3DCULL_CCW,"diagnostic leaked state");
	CHECK(during_depth==(mode==2?D3DCMP_ALWAYS:D3DCMP_LESSEQUAL),"wrong depth");
	CHECK(during_cull==(mode==3?D3DCULL_NONE:D3DCULL_CCW),"wrong culling");
	CHECK(outlines==(mode==1?96:0),"wrong debug limit or normal mode emitted debug triangles");
	CHECK(shaders==100 && rasterizer_frame_statistics.decal_draw_count==100,"wrong submission count");
	CHECK(rgba[0]==255 && rgba[1]==255 && rgba[2]==255 && rgba[3]==1,"wrong tint/opacity");
	render.scene_index++;
	rasterizer_draw_advanced_biped(&style,255,v,3);
	CHECK(outlines==(mode==1?97:0),"new view did not reset debug budget");
	return 0;
}
