#include <math.h>
#include "harness.h"
#define SHADOW_DRAWS 256
#define SUN_DRAWS (2 * SHADOW_DRAWS)
#define GL_FALSE 0
typedef unsigned GLuint;
typedef int GLint;
typedef unsigned GLenum;
enum { GL_TEXTURE9, GL_TEXTURE_2D, GL_DEPTH_COMPONENT32F, GL_DEPTH_COMPONENT,
 GL_FLOAT, GL_TEXTURE_MIN_FILTER, GL_TEXTURE_MAG_FILTER, GL_NEAREST,
 GL_TEXTURE_WRAP_S, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE, GL_FRAMEBUFFER,
 GL_COLOR_ATTACHMENT0, GL_DEPTH_ATTACHMENT, GL_NONE, GL_FRAMEBUFFER_COMPLETE, GL_NO_ERROR,
 GL_UPPER_LEFT, GL_ZERO_TO_ONE, GL_TEXTURE8, GL_R32F, GL_RED, GL_MAX_TEXTURE_SIZE, GL_MAX_VIEWPORT_DIMS };
static int sun_detail_caster, sun_detail_in_batch;
static int drawing, environment_drawing, draw_count, failed, ready=1, scale=8;
static int deletion_calls, error_queries, next_error = GL_NO_ERROR;
static int allocations, deletions, checks, attachments, depth_calls, handoffs, fail_fbo, fail_draw;
static unsigned program=1, next_id=10;
static int fail_at_check;
static int max_dimension=32768, atlas_width, atlas_height;
static void glGetIntegerv(GLenum token, GLint *value) {
    value[0]=max_dimension;
    if(token==GL_MAX_VIEWPORT_DIMS)value[1]=max_dimension;
}
#define platform_log(...) ((void)0)
static GLuint targets[2], last_target;
static int target_changes;
static int xgpu_gl_ready(void) { return ready; }
static float halo_shadow_resolution_scale(void) { return (float)scale; }
static void xgpu_gl_end_external_pass(void) { handoffs++; }
static void glDeleteTextures(int n, const GLuint *v) { deletion_calls++;while(n--) if(v[n]) deletions++; }
static void glDeleteFramebuffers(int n, const GLuint *v) { deletion_calls++;while(n--) if(v[n]) deletions++; }
static void glDeleteProgram(GLuint p) {}
static void glGenTextures(int n, GLuint *v) { while(n--) {v[n]=next_id++;allocations++;} }
static void glGenFramebuffers(int n, GLuint *v) { while(n--) {v[n]=next_id++;allocations++;} }
static int spot_binds, flash_slot, flash_mask, projector_mask, xgpu_reversed_depth;
static GLuint spot_texture;
static int modern_spot_flash_slot(int slot) { return slot==flash_slot; }
static void glUniform1i(int location,int value) { if(location==12) flash_mask=value; if(location==13) projector_mask=value; }
static void glUniform4fv(int location,int n,const float *v) {}
static void glUniformMatrix4fv(int location,int n,int transpose,const float *v) {}
static int submissions;
static GLuint sun_texture, submitted_sun;
static void glFlush(void) { submissions++; submitted_sun=sun_texture; }
static void glBindTextures(int unit,int n,const GLuint *tex) {
 if(unit==15 && n==1) sun_texture=*tex;
 if(unit==13) { spot_binds++;spot_texture=*tex; }
}
static void glBindSampler(int unit,GLuint sampler) {}
static void glActiveTexture(GLenum t) {}
static void glBindTexture(GLenum t,GLuint v) {}
static void glTexImage2D(GLenum t,int l,int f,int w,int h,int b,GLenum e,GLenum s,const void *p) {
    atlas_width=w; atlas_height=h;
    if(w>max_dimension || h>max_dimension) next_error=GL_NO_ERROR+1;
}
static void glTexParameteri(GLenum t,GLenum p,int v) {}
static void glBindFramebuffer(GLenum t,GLuint v) {}
static void glFramebufferTexture2D(GLenum t,GLenum a,GLenum d,GLuint v,int l) { attachments++; }
static void glDrawBuffers(int n,const GLenum *p) {}
static void glReadBuffer(GLenum b) {}
static int glCheckFramebufferStatus(GLenum t) { checks++;return fail_fbo || checks==fail_at_check ? -1:GL_FRAMEBUFFER_COMPLETE; }
static int glGetError(void) { int error=next_error; next_error=GL_NO_ERROR; error_queries++; return error; }
static void glClipControl(GLenum a,GLenum b) {}
static int environment_resources(void);
static int environment_draw_depth(GLuint target) {
 if(last_target!=target) target_changes++;
 last_target=targets[depth_calls++%2]=target;
 return !fail_draw;
}
#define SHADOW_NODES 64
static unsigned long xgpu_texture_lookup_serial(void) { return 5; }
static struct { unsigned alpha; float camouflage; int mesh,nodes,sun_detail; unsigned long opacity_serial;
    float matrices[SHADOW_NODES*16]; } draws[SUN_DRAWS];
static void order_sun_casters(int *order,int count,const float *frame) {
 CHECK(count>1 && count<=draw_count,"order only the posed solid prefix");
}
#include "under_test.inc"
static int environment_resources(void) { environment.caster=1;environment.size=128*scale;return 1; }
int main(int argc,char **argv)
{
 float frames[32]={0};int allocated,checked;
 draw_count=1;draws[0].nodes=1;draws[0].sun_detail=sun_detail_in_batch=1;
 CHECK(!sun_unchanged_object_tiles(),"first pose initializes every map");
 sun.valid_pose_tiles=POSED_ALL;
 CHECK(sun_unchanged_object_tiles()==POSED_ALL,"same projection and opaque pose retains depth");
 draws[0].camouflage=.5f;
 CHECK(!(sun_unchanged_object_tiles() & POSED_WIDE) && !(sun_unchanged_object_tiles() & POSED_WIDE),
       "a stationary fading caster without an alpha texture must redraw");
 draws[0].camouflage=0;
 CHECK(!(sun_unchanged_object_tiles() & POSED_WIDE),"solid caster replaces masked depth");
 draws[0].matrices[12]=1;
 CHECK(sun_unchanged_object_tiles()==(POSED_CLOSE|POSED_CONTACT),"moving caster invalidates every occupied tile");
 sun.close_frame[12]=1;
 CHECK(!(sun_unchanged_object_tiles() & POSED_CLOSE),"changed projection invalidates its own tile");
 draws[0].alpha=12;
 CHECK(!(sun_unchanged_object_tiles() & POSED_WIDE) && !(sun_unchanged_object_tiles() & POSED_WIDE),
       "animated cutouts always redraw");
 draw_count=sun_detail_in_batch=0;
 CHECK(!sun_unchanged_object_tiles(),"the final detail caster leaves its old atlas region clear");
 draws[0].alpha=0;
 modern_environment_dispose();modern_environment_dispose();
 CHECK(!deletion_calls && !handoffs,"unused feature cleanup never calls the driver");
 ready=0;CHECK(!modern_environment_model_begin(frames,2,0) && !allocations,"unready GPU stays idle");ready=1;
 CHECK(modern_environment_model_begin(frames,2,1),"allocate pair");
 CHECK(allocations==4 && checks==2 && attachments==2,"validate each fixed framebuffer once");
 draw_count=1;modern_environment_model_end(1,3);
 CHECK(environment_model.enabled==3 && depth_calls==2 && targets[0]!=targets[1],"independent distant depth maps");
 allocated=allocations;checked=checks;
 modern_environment_model_clear();CHECK(!modern_environment_model_active() && modern_environment_model_reuse(),"consecutive family retains maps");
 CHECK(modern_environment_model_begin(frames,2,0),"reuse storage");draw_count=1;modern_environment_model_end(1,1);
 CHECK(allocations==allocated && checks==checked && attachments==2,"steady state does not reattach or revalidate storage");
 modern_environment_window();CHECK(!modern_environment_model_reuse(),"new window invalidates previous pose");
 CHECK(modern_environment_model_begin(frames,2,0),"draw failure fixture");draw_count=1;fail_draw=1;modern_environment_model_end(1,3);
 CHECK(!modern_environment_model_active() && !drawing && handoffs,"failed depth cannot leak stale visibility");fail_draw=0;
 scale=16;fail_fbo=1;CHECK(!modern_environment_model_begin(frames,2,0),"failed resized allocation falls back");
 allocated=allocations;CHECK(!modern_environment_model_begin(frames,2,0) && allocations==allocated,"allocation failure is latched");
 fail_fbo=0;scale=8;CHECK(modern_environment_model_begin(frames,2,0),"new resolution can recover");draw_count=1;modern_environment_model_end(1,3);
 modern_environment_dispose();CHECK(!environment_model.depth[0] && !environment_model.framebuffer[1] && !modern_environment_model_active(),"dispose clears maps and receiver state");
 CHECK(deletions>=8,"old and final depth/framebuffer resources released");
 float tint[3]={.5f,.4f,.3f}, no_tint[3]={0};
 sun.projecting=sun.writing=drawing=environment_drawing=1;
 draw_count=SHADOW_DRAWS;environment.depth_fbo=43;sun.object_fbo=44;sun.object_depth=45;
 environment.sample_count=2;
 CHECK(sun_draw_batch() && sun.partial && !draw_count && targets[(depth_calls-1)%2]==43,"full BSP batch flushed into static depth");
 draw_count=2;
 CHECK(modern_environment_sun_static(1) && !sun.partial && !sun.writing,"last BSP batch keeps depth; object map starts clear");
 draw_count=0;
 next_error=GL_NO_ERROR+1;
 CHECK(!modern_environment_sun_finish(1,tint,0.f) && !sun.object_checked,"first draw failure leaves the target retryable");
 CHECK(!submissions,"rejected sun depth is not submitted");
 sun.projecting=drawing=environment_drawing=1;
 CHECK(modern_environment_sun_finish(1,tint,0.f) && targets[(depth_calls-1)%2]==44 && !drawing,"empty object map still publishes static-only sunlight");
 CHECK(submissions==1 && submitted_sun && submitted_sun==sun.object_depth,"submit the ready sun map before scene draws");
 int queries=error_queries, before=depth_calls;
 sun.projecting=drawing=environment_drawing=1;
 CHECK(modern_environment_sun_finish(1,no_tint,.4f) && error_queries==queries,"validated posed target draws without a driver round trip");
 CHECK(submissions==2,"submit once for the next ready view");
 environment.sample_count=1;
 sun.projecting=drawing=environment_drawing=1;
 CHECK(modern_environment_sun_finish(1,no_tint,.4f) && submissions==2,"single-sample depth needs no early submission");
 environment.sample_count=4;
 CHECK(depth_calls==before,"consecutive empty views reuse the cleared object atlas");
 CHECK(sun.untinted_strength==.4f && !memcmp(sun.tint,no_tint,sizeof(no_tint)),"untinted view publishes shadow strength and zero added light");
 sun_detail_caster=1;
 sun.projecting=drawing=environment_drawing=sun_detail_in_batch=1;sun.atlas_tiles=2;
 draw_count=1;before=depth_calls;sun_texture=submitted_sun=0;
 CHECK(modern_environment_sun_finish(1,tint,0.f) && depth_calls==before+2 && sun.detail_drawn && !sun.drawing_detail,"overlapping families draw into both sun tiles");
 CHECK(submissions==3 && submitted_sun==sun.object_depth,"submit both tiles together after binding the posed map");
 CHECK(sun.untinted_strength==0.f && !memcmp(sun.tint,tint,sizeof(tint)),"tinted view replaces neutral strength and publishes its sky colour");
 CHECK(!sun_detail_caster,"finishing sunlight clears detail eligibility");
 sun.projecting=drawing=environment_drawing=1;sun_detail_in_batch=3;sun.atlas_tiles=3;sun.close_radius=.5f;
 environment.opaque_caster=2;
 draw_count=2;before=depth_calls;
 draws[0].opacity_serial=0;draws[1].opacity_serial=5;
 CHECK(modern_environment_sun_finish(1,tint,0.f) && depth_calls==before+3 && sun.detail_drawn==3 && !sun.drawing_detail,"close player and radial tiles share the posed batch");
 CHECK(sun.opaque_count==1 && environment.order[0]==1 && environment.order[1]==0,"posed sun tiles share the ordered batch");
 draw_count=3;draws[2].opacity_serial=4;
 CHECK(environment_order_casters()==1 && environment.order[0]==1 && environment.order[1]==0 && environment.order[2]==2,
    "self and spot depth keep cutouts and stale opacity on the material shader");
 sun.writing=SUN_TILE_FAR;
 CHECK(!environment_order_casters(),"signed BSP depth keeps the original draw order");
 sun.writing=0;environment.opaque_caster=0;
 CHECK(!environment_order_casters(),"all materials use the regular shader when the solid program is unavailable");
 environment.opaque_caster=2;draws[2].opacity_serial=0;
 sun.projecting=drawing=environment_drawing=sun.far_available=1;
 sun.far_fbo=45;sun.valid|=SUN_TILE_FAR;sun.contact[2]=1.f;sun_detail_in_batch=11;
 before=depth_calls;target_changes=0;last_target=0;
 CHECK(modern_environment_sun_finish(1,tint,0.f) && depth_calls==before+5 && target_changes==2 &&
    targets[before%2]==45 && targets[(before+1)%2]==45,"clear and draw each posed atlas before switching to the other");
 sun.far_available=0;sun.valid&=~SUN_TILE_FAR;sun.contact[2]=0.f;
 draws[1].opacity_serial=0;
 sun.projecting=drawing=environment_drawing=1;
 before=depth_calls;
 CHECK(modern_environment_sun_finish(1,tint,0.f) && depth_calls==before+1,"the last caster leaving clears its old depth");
 sun.projecting=drawing=environment_drawing=1;
 draw_count=SHADOW_DRAWS;
 CHECK(sun_draw_batch() && !draw_count && sun.partial,"flush a full posed batch");
 CHECK(modern_environment_sun_finish(1,tint,0.f),"publish the flush with an empty tail");
 sun.projecting=drawing=environment_drawing=1;
 before=depth_calls;
 CHECK(modern_environment_sun_finish(1,tint,0.f) && depth_calls==before+1,"a flushed caster still needs clearing next view");
 CHECK(environment_resize_texture(&sun.object_depth,&sun.object_fbo,512,512,0),"replace the empty atlas");
 sun.projecting=drawing=environment_drawing=1;
 before=depth_calls;
 CHECK(modern_environment_sun_finish(1,tint,0.f) && depth_calls==before+1,"new depth storage must be cleared before sampling");
 modern_environment_sun_model(1);CHECK(modern_environment_model_active(),"prepared sun reaches models independently");
 modern_environment_window();modern_environment_sun_model(1);
 CHECK(!modern_environment_model_active(),"next view cannot sample stale sun");
 spots.rendering=drawing=environment_drawing=1;spots.layer=4;spots.fbo=19;
 draw_count=256;checked=depth_calls;
 CHECK(flush_spot_batch() && !draw_count && spots.spot_partial && depth_calls==checked+1,
       "full flashlight batch is written before collecting further casters");
 draw_count=1;
 CHECK(modern_spot_end(1) && depth_calls==checked+2 && !spots.spot_partial && !spots.rendering,
       "final flashlight batch shares the layer and the next frame starts clean");
 spots.rendering=drawing=environment_drawing=1;spots.layer=2;draw_count=256;
 CHECK(flush_spot_batch() && spots.spot_partial,"crowded static BSP continues in the same fixture layer");
 CHECK(modern_spot_end(1) && !(spots.valid_static & 1),"a partial static batch cannot certify the entire layer as opaque");
 {
    struct modern_shadow_uniforms u={0};
    u.spot_flash_slots=12;
    u.spot_mask=13;
    modern_environment_window();
    spots.mask=4;
    spots.depth=17;
    spot_bind(&u);
    CHECK(spot_binds==1 && spot_texture==17 && flash_mask==1,"bind the window's projector texture");
    flash_slot=1;
    spot_bind(&u);
    CHECK(spot_binds==1 && flash_mask==2,"changing the flashlight slot does not rebind the texture");
    modern_environment_window();
    spots.mask=5;
    spots.depth=18;
    spot_bind(&u);
    CHECK(spot_binds==2 && spot_texture==18 && projector_mask==5,"a new window can replace the projector array");
    modern_environment_window();
    flash_slot=-1;
    spot_bind(&u);
    CHECK(!projector_mask && !flash_mask && spot_binds==2,"empty views clear both masks without rebinding the array");
    spots.depth=0;
 }
 /* Both tiles use the same fixed sky and depth extent. Move their two
    origins independently, then invalidate a cutout in just the far tile. */
 {
  float near_frame[16]={1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
  float far_origin[3]={0},region[16]={0},close[4]={0},detail_radius;
  sun.detail_scale=1;sun.size=128*scale;sun.static_depth=46;sun.object_depth=47;
  int both=SUN_TILE_NEAR|SUN_TILE_FAR;
  sun.valid=0; sun.far_available=1; sun.far_fbo=45;
  for(int phase=0;phase<7;phase++){
   int previous_submissions=submissions;
   int reusable=phase==4 ? SUN_TILE_NEAR : both;
   int want[]={3,SUN_TILES_CACHED,1,2,2,3,3};
   if(phase==2) near_frame[12]+=1.5f;
   if(phase==3) far_origin[1]+=4.5f;
   int dirty=modern_environment_sun_begin(near_frame,far_origin,12,region,close,&detail_radius,far_origin,close,close,reusable,phase>=5,0);
   CHECK(detail_radius==4,"default object detail radius");
   CHECK(dirty==want[phase],"cache key, retry or per-tile dependency incorrect");
   if(dirty!=SUN_TILES_CACHED){
    before=depth_calls;fail_draw=phase==5;
    CHECK(modern_environment_sun_static(1)==!fail_draw,"failed draw cannot publish a static tile");
    if(!fail_draw){
     CHECK(depth_calls-before==((dirty&SUN_TILE_NEAR)!=0)+((dirty&SUN_TILE_FAR)!=0),"clean tile redrawn");
     CHECK(targets[(depth_calls-1)%2]==((dirty&SUN_TILE_FAR)?45u:43u),"wrong static framebuffer");
    }
    fail_draw=0;
   }
   before=depth_calls;sun_texture=submitted_sun=0;
   CHECK(modern_environment_sun_finish(phase!=5,tint,0.f)==(phase!=5),"incomplete sunlight sampled");
   CHECK(submissions==previous_submissions+(phase!=5) && submitted_sun==(phase!=5 ? sun.object_depth : 0),
    "only a complete sun pass submits its bound maps");
   if(dirty!=SUN_TILES_CACHED && phase!=5)
    CHECK(depth_calls==before+2,"rewriting BSP depth invalidates the clear state of the posed maps");
  }
 }
 modern_environment_dispose();
 for (int stage=1;stage<=3;stage++)
 {
    environment.depth_fbo=1;sun.size=1024;sun.valid=SUN_TILE_NEAR;
    fail_at_check=stage<=2 ? checks+stage : 0;
    int old_allocations=allocations,old_deletions=deletions;
    CHECK(modern_environment_sun_outer_radius(12)==12,"near-only by default");
    sun_prepare_far();
    CHECK(modern_environment_sun_outer_radius(12)==(stage==3?36:12),"incomplete outer pair falls back to near");
    CHECK(sun.valid==SUN_TILE_NEAR && environment.depth_fbo==1,"far preparation preserves near cache");
    sun_release_far();
    CHECK(!sun.far_fbo && !sun.far_objects && !sun.far_bsp && !sun.far_available,"no far resources survive cleanup");
    CHECK(allocations-old_allocations==deletions-old_deletions,"release partial and complete allocations exactly once");
 }
 for(int limit=1;limit<=6;limit++){
    const int fallback_scale[]={1,1,2,2,3,4};
    modern_environment_dispose();
    scale=32;environment.size=4096;
    max_dimension=limit*4096;
    CHECK(sun_depth_resources(4) && sun.atlas_tiles==(limit<3?limit:3),"prepare supported default atlas");
    allocated=allocations;
    sun_prepare_detail_range(4);
    sun_prepare_detail_range(7);
    sun_prepare_detail_range(18);
    sun_prepare_detail_range(24);
    CHECK(allocations==allocated,"four units and invalid ranges allocate nothing extra");
    GLuint original=sun.object_depth;
    if(limit>=4) fail_at_check=checks+1;
    sun_prepare_detail_range(20);
    CHECK(sun.detail_scale==fallback_scale[limit-1],"size and allocation failure fall back to a supported range");
    if(limit<3) CHECK(sun.object_depth==original,"original texture survives fallback");
    else CHECK(atlas_width==(sun.detail_scale+1)*4096 && atlas_height==sun.detail_scale*4096,"fallback keeps texel density");
    if(limit>=4){
        sun_prepare_detail_range(20);
        CHECK(sun.detail_scale==limit-1 && atlas_width==limit*4096 && atlas_height==(limit-1)*4096,
              "use the widest detail tile that fits at full density");
    }
    {
        float frame[16]={1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
        float origin[3]={0},region[16]={0},close[4]={0,0,1,1},radius;
        int resident=sun.detail_scale;
        float near_radius;
        for(int selected=4;selected<=20;selected+=4){
            sun.requested_detail_range=selected;
            near_radius=modern_environment_sun_detail_radius();
            CHECK(near_radius==selected,"caster and receiver share the selected radius at every tier");
            float bounds[16]={0};
            bounds[14]=.85f*selected;
            CHECK(modern_environment_sun_interior(bounds,.01f),"full sun replaces the stock shadow");
            bounds[12]=.6f*selected;
            CHECK(!modern_environment_sun_interior(bounds,.01f),"stock shadow returns in the radial transition");
        }
        near_radius+=4.f;
        CHECK(modern_environment_sun_outer_radius(near_radius)==near_radius,"near fade works by itself");
        sun.far_available=1;
        CHECK(modern_environment_sun_outer_radius(near_radius)==36,"extension preserves distant coverage");
        sun.far_available=0;
        if(sun.atlas_tiles>1){
            GLuint wide=sun.static_depth, posed=sun.object_depth;
            fail_at_check=checks+1;
            sun_prepare_static_detail();
            CHECK(!sun.static_detail && sun.static_depth==wide && sun.object_depth==posed,
                  "unavailable BSP detail preserves both usable shadow maps");
        }
        sun_prepare_static_detail();
        CHECK(sun.static_detail==(sun.atlas_tiles>1),"signed BSP detail shares the available posed tile");
        int near_tiles=SUN_TILE_NEAR|(sun.static_detail?SUN_TILE_DETAIL:0);
        CHECK(modern_environment_sun_begin(frame,origin,near_radius,region,close,&radius,origin,close,close,0,0,1)==near_tiles,
              "detail range also works with distant sunlight disabled");
        CHECK(radius==20 && sun.eye[3]==1.f/(radius*radius),"caster and receiver use the selected range even on a smaller texture");
        CHECK(sun.region[14]==resident && sun.detail_radius==modern_sun_detail_extent(radius) && sun.close_radius==1,
              "radial projection covers the selected radius independently of the player tile");
        CHECK(sun.detail[3]==1.f/(resident==1?sun.atlas_tiles:resident+1),"receiver addresses the resident atlas");
        CHECK(modern_environment_sun_static(1) && modern_environment_sun_finish(1,tint,0.f),"publish both static and posed details");
        CHECK(!!(sun.valid_pose_tiles & POSED_WIDE)==!sun.static_detail,
            "only a joint detail projection can replace wide posed depth");
        if(sun.static_detail){
            float step=sun.detail_radius/128.f;
            sun.eye[0]=step; sun.eye[1]=-step;
            CHECK(sun_detail_covers_near(),"half a grid step still fits the entire near fade");
            sun.eye[1]=-2*step;
            CHECK(!sun_detail_covers_near(),"crossing the detail rim on one axis needs wide depth");
            CHECK(!(sun_unchanged_object_tiles() & POSED_WIDE),"a wider view cannot reuse missing depth");
            sun.eye[1]=0;
            sun.frame[0]=1.02f;
            CHECK(!sun_detail_covers_near(),"account for the actual light axis length");
            sun.frame[0]=1;
            sun.eye[0]=0;
            sun.projecting=drawing=environment_drawing=1;
            draw_count=SUN_DRAWS;
            CHECK(modern_environment_sun_finish(1,tint,0.f) && !sun.valid_pose_tiles,
                  "a large posed batch does not overrun or publish the smaller retained list");
            sun.projecting=drawing=environment_drawing=1;
            draw_count=SUN_DRAWS;
            CHECK(sun_draw_batch() && sun.detail_covers_near,"first full batch sees the fine projection");
            draw_count=1;
            CHECK(modern_environment_sun_finish(1,tint,0.f) && !sun.detail_covers_near && !sun.valid_pose_tiles,
                "the tail of a split batch cannot publish reusable or missing depth");
        }
        close[0]=.125f;
        CHECK(modern_environment_sun_begin(frame,origin,near_radius,region,close,&radius,origin,close,close,near_tiles,0,1)==
            (sun.static_detail?SUN_TILE_DETAIL:SUN_TILES_CACHED),"moving the fine projection preserves the wide cache");
        if(sun.static_detail){
            CHECK(modern_environment_sun_static(1) && modern_environment_sun_finish(1,tint,0.f),"cache the moved fine tile");
            CHECK(modern_environment_sun_begin(frame,origin,near_radius,region,close,&radius,origin,close,close,SUN_TILE_NEAR,0,1)==SUN_TILE_DETAIL,
                  "animated cutout invalidates fine BSP depth with both projections stationary");
        }
        modern_environment_sun_finish(0,tint,0.f);
    }
 }
 /* The intermediate tile is useful on its own and beside a distant map.
    Turning the camera never changes its projection's texel density. */
 max_dimension=16384;sun.size=2048;sun.atlas_tiles=3;sun.detail_scale=5;
 for(int distant=0;distant<=1;distant++){
    float inner=.69f, extent;
    int previous_allocations=allocations;
    sun.far_available=distant;
    sun_prepare_contact(1);
    CHECK(!sun.contact_side && !modern_environment_sun_contact_extent(inner,20) &&
          allocations==previous_allocations,"Cheaper skips intermediate depth allocation and projection");
    sun_prepare_contact(0);
    CHECK(sun.contact_side==6144 && atlas_height==6144+2048*distant,"expanded depth has room for both projections");
    extent=modern_environment_sun_contact_extent(inner,20);
    CHECK(extent>5 && extent<6,"fine-to-radial handoff extends across several world units");
    CHECK(inner/sun.size<extent/sun.contact_side && extent/sun.contact_side<modern_sun_detail_extent(20)/(5*sun.size),
          "contact texel pitch lies between the inner and radial projections");
    CHECK(modern_environment_sun_contact_extent(inner,4)<=4,"contact does not extend the selected range");
 }
 {
    unsigned saved=sun.far_objects;
    fail_fbo=1;sun.contact_side=0;sun_prepare_contact(0);fail_fbo=0;
    CHECK(!sun.contact_side && sun.far_objects==saved,"failed contact allocation keeps distant sunlight");
    sun.projecting=drawing=environment_drawing=1;sun.partial=sun.writing=0;
    sun.far_available=0;sun.contact[2]=1;sun_detail_in_batch=8;draw_count=1;
    before=depth_calls;
    CHECK(sun_draw_batch() && depth_calls==before+2 && (sun.detail_drawn&8) &&
          targets[(depth_calls-1)%2]==sun.far_fbo,"a near-only view renders casters overlapping only the outer contact map");
 }
 modern_environment_dispose();
 CHECK(!sun.detail_scale && !sun.object_depth,"map unload releases extended coverage");
 return 0;
}
