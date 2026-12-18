#include "harness.h"
#include <math.h>
static struct { int model,soft,valid_pose_tiles,projecting,writing; unsigned static_depth,object_depth; float tint[3],frame[16],radius,detail[4],region[8],eye[4],close[4],contact[4]; } sun;
static int sun_detail_caster, sun_detail_in_batch;
static int flush_spot_batch(void) {return 0;}
static int sun_draw_batch(void);
static unsigned long long spot_window;
struct modern_shadow_uniforms;
static void spot_bind(const struct modern_shadow_uniforms *u) { (void)u; }
static void modern_environment_dispose(void) {}
#include <stddef.h>
typedef unsigned int GLuint;
typedef unsigned int GLenum;
typedef int GLint;
enum { GL_TEXTURE0,GL_TEXTURE_2D,GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,
 GL_TEXTURE_CUBE_MAP_POSITIVE_X,GL_FRAMEBUFFER_COMPLETE,GL_NO_ERROR,
 GL_LOWER_LEFT,GL_NEGATIVE_ONE_TO_ONE,GL_DEPTH_TEST,GL_GREATER,GL_TRUE,
 GL_FALSE,GL_SCISSOR_TEST,GL_STENCIL_TEST,GL_BLEND,GL_CULL_FACE,
 GL_POLYGON_OFFSET_FILL,GL_FRONT_AND_BACK,GL_FILL,GL_DEPTH_BUFFER_BIT,
 GL_ARRAY_BUFFER,GL_ELEMENT_ARRAY_BUFFER,GL_FLOAT,GL_TRIANGLES,
 GL_UNSIGNED_SHORT,GL_UPPER_LEFT,GL_ZERO_TO_ONE,GL_TEXTURE_CUBE_MAP,
 GL_ANY_SAMPLES_PASSED,GL_QUERY_RESULT_AVAILABLE,GL_QUERY_RESULT };
enum { D3DFMT_A8R8G8B8=6 };
struct xgpu_texture_description { int base_opaque, direct, format; };
static struct { unsigned depth[2]; int enabled; float frames[32], radius; int soft; } environment_model;
static int fbo,allocated,handoffs,receiver,texture,element,draw_counts[16][4],fail_fbo,deleted_textures,delete_calls;
static unsigned int bound[2];
static int copy_count, copied_faces, submitted[4];
static struct { GLuint source, destination; int x, y, width, height; } copied[6];
static int map_slots[2]={0,1};
static long resolution_scale=8;
long halo_shadow_resolution_scale(void) { return resolution_scale; }
static int viewport_size;
static void glViewport(int x,int y,int width,int height) {
 CHECK(width==height && width==128*resolution_scale,"viewport follows selected shadow resolution");viewport_size=width;
}
static void glClipControl(int origin,int depth) {
 CHECK(depth==GL_ZERO_TO_ONE,"reversed float depth retains precision through zero-to-one clipping");
}
#define glDepthRange(...) ((void)0)
static void glClearDepth(double depth) { CHECK(depth==0,"empty reversed depth is zero"); }
static void glEnable(int cap) { CHECK(cap!=GL_POLYGON_OFFSET_FILL,"never bias caster depth"); }
static void glDepthFunc(int comparison) { CHECK(comparison==GL_GREATER,"nearest reversed depth wins"); }
static int depth_mask, querying, probes, ready, visible, reads, queries, deleted_queries, query_error, alpha_test;
static void glDepthMask(int mask) { depth_mask=mask; }
static void glCreateQueries(GLenum type,int n,GLuint *id) {
 CHECK(n==1 && type==GL_ANY_SAMPLES_PASSED,"allocate one visibility query for this face");
 *id=++queries;
}
static int glIsQuery(GLuint id) { return id && id<=queries; }
static void glDeleteQueries(int n,GLuint *id) {
 CHECK(n==1 && glIsQuery(*id) && !querying,"release owned face query outside the pass");
 deleted_queries++;
}
static void glBeginQuery(GLenum target,GLuint id) {
 CHECK(!querying && glIsQuery(id) && target==GL_ANY_SAMPLES_PASSED,"begin a single visibility test");
 querying=1;
}
static void glEndQuery(GLenum target) {
 CHECK(querying && target==GL_ANY_SAMPLES_PASSED,"end matching visibility test");
 querying=0;
}
static void glGetQueryObjectuiv(GLuint id,GLenum name,GLuint *value) {
 CHECK(!querying && glIsQuery(id),"poll an issued query");
 if(name==GL_QUERY_RESULT_AVAILABLE) *value=ready;
 else {
  CHECK(name==GL_QUERY_RESULT && ready,"never read an unavailable result");
  *value=visible;
  reads++;
 }
}
#define glColorMask(...) ((void)0)
static int offset_disabled;
static void glDisable(int cap) { if (cap==GL_POLYGON_OFFSET_FILL) offset_disabled++; }
#define glPolygonMode(...) ((void)0)
static GLuint active_program;
static int opaque_draws;
#define glUseProgram(value) (active_program=(value))
#define glBindVertexArray(array) (element=(int)(array))
#define glActiveTexture(...) ((void)0)
#define glBindSampler(...) ((void)0)
static int face_clears, attached_face, cleared[16], casters[16][6];
static int tested_faces;
static void glDrawArrays(GLenum mode,int first,int count) {
 CHECK(querying && mode==GL_TRIANGLES && !first && count==3 && active_program==77 &&
       depth_mask==GL_FALSE,"probe every pixel without writing depth");
 tested_faces|=1<<attached_face;
}
static void glClear(int bits) { face_clears++; casters[texture-91][attached_face]=0; cleared[texture-91] |= 1 << attached_face; }
#define glUniform1i(...) ((void)0)
#define glEnableVertexAttribArray(...) ((void)0)
#define glVertexAttribPointer(...) ((void)0)
#define glUniformMatrix4fv(...) ((void)0)
#define glBindTexture(...) ((void)0)
static int slot_writes;
static void glUniform2f(int location,float value,float camouflage) {
 if(location==41) alpha_test=value;
 else if(location==42) slot_writes++;
}
#define glUniform1f(...) ((void)0)
#define glDeleteBuffers(...) ((void)0)
#define glDeleteFramebuffers(...) ((void)0)
#define glDeleteProgram(...) ((void)0)
#define glDeleteVertexArrays(...) ((void)0)
#define glDeleteSamplers(...) ((void)0)
static void glDeleteTextures(int n,const GLuint *textures) {
 delete_calls++;
 CHECK(n==1 || n==2,"release failed cube or owned pair");deleted_textures+=!!textures[0]+(n==2 && !!textures[1]);
}
static void glBindFramebuffer(int target,int value) { fbo=value; }
static void create_depth_cube(GLuint *value) {allocated++;*value=90+allocated; }
static void glFramebufferTexture2D(int t,int a,int face,int value,int l) {
 CHECK(fbo==9,"depth attachment uses owned framebuffer, including lazy allocation");texture=value; attached_face=face-GL_TEXTURE_CUBE_MAP_POSITIVE_X;
}
static int glCheckFramebufferStatus(int t) { return fail_fbo ? -1 : GL_FRAMEBUFFER_COMPLETE; }
static int glGetError(void) { return query_error ? -1 : GL_NO_ERROR; }
static void glUniform4fv(int location,int count,const float *v) {
 if(count==2) CHECK(v[3]==0.25f && v[7]==0.5f,"animated UV translation survives the depth submission");
}
static void glBindBuffer(int target,int buffer) { if(target==GL_ELEMENT_ARRAY_BUFFER) element=buffer; }
static void glDrawElements(int mode,int count,int type,void *p) {
 if(querying) {
  CHECK(!alpha_test && depth_mask==GL_FALSE && active_program!=77,"test the whole cutout without writing depth");
  probes++;
  return;
 }
 CHECK(depth_mask==GL_TRUE,"restore depth writes for normal casters");
 if(active_program==77)opaque_draws++;
 CHECK(texture>=91 && texture<=106,"known world/view depth target");casters[texture-91][attached_face] |= 1 << (element-10);draw_counts[texture-91][element-10]++;submitted[element-10]++;
}
static void glCopyImageSubData(GLuint source,GLenum source_target,int sl,int sx,int sy,int sz,
 GLuint destination,GLenum target,int dl,int dx,int dy,int dz,int w,int h,int depth) {
 int size=128*resolution_scale;
 CHECK(source_target==GL_TEXTURE_CUBE_MAP && target==GL_TEXTURE_CUBE_MAP && depth>=1 && sz>=0 && sz+depth<=6 && dz==sz &&
       !sl && !dl && sx==dx && sy==dy,"copy matching depth texels on corresponding cube faces");
 CHECK(source>=91 && source<=106 && destination>=91 && destination<=106,"copy between allocated cubes");
 CHECK(sx>=0 && sy>=0 && w>0 && h>0 && sx+w<=size && sy+h<=size,"copy within selected shadow resolution");
 for (int face=sz;face<sz+depth;face++) {
  copied[face].source=source; copied[face].destination=destination;
  copied[face].x=sx; copied[face].y=sy;
  copied[face].width=w; copied[face].height=h;
  casters[destination-91][face]=casters[source-91][face];
 }
 copied_faces |= ((1U << depth)-1) << sz;
 memcpy(draw_counts[destination-91],draw_counts[source-91],sizeof(draw_counts[0]));copy_count++;
}
static void xgpu_gl_end_external_pass(void) { handoffs++; }
static unsigned long lookup_serial=7;
static unsigned long xgpu_texture_lookup_serial(void) { return lookup_serial; }
static GLuint xgpu_texture_get(const void *p,void *u,GLenum *target,struct xgpu_texture_description *d) {
 int kind=*(const int *)p;
 *target=GL_TEXTURE_2D;
 d->base_opaque=kind==1;
 d->direct=kind==2;
 d->format=kind==3?0:D3DFMT_A8R8G8B8;
 return 5;
}
static GLuint xgpu_mcc_shadow_mask(const void *p,GLuint original) { return 6; }
static void glBindTextures(int unit,int n,const GLuint *p) { bound[unit==10]=*p; }
static int modern_shadows_map(int slot) { return map_slots[slot]; }
static int xgpu_gl_ready(void) { return 1; }
static int create_resources(void) { return 1; }
static int modern_shadows_view_receiver(void) { return receiver; }
static float modern_shadows_world_extent(void) { return 1; }
static void platform_log(const char *format,...) {}
int modern_shadow_end(int view_receiver);
static struct { float frame[16]; } environment;
static struct { int spot_partial; } spots;
#include "under_test.inc"

static int sun_batches;
static int sun_draw_batch(void) {
 sun_batches++;
 draw_count=0;
 return 1;
}

static void check_sun_queue(void) {
 float pose[16]={0},uv[8]={0};
 pose[0]=pose[5]=pose[10]=pose[15]=1;
 drawing=environment_drawing=sun.projecting=1;
 mesh_count=1;
 for(int writing=0;writing<=1;writing++) {
  int limit=writing?SHADOW_DRAWS:SUN_DRAWS;
  sun.writing=writing;
  draw_count=sun_batches=0;
  for(int i=0;i<limit;i++) {
   pose[12]=(float)i;
   CHECK(modern_shadow_draw(1,pose,1,NULL,uv,MODERN_SHADOW_BOTH,0.f),"queue the entire sun batch");
  }
  CHECK(!sun_batches && draw_count==limit && draws[limit-1].matrices[12]==limit-1,
        "the posed queue can fill both halves while the static queue stays within its metadata");
  CHECK(modern_shadow_draw(1,pose,1,NULL,uv,MODERN_SHADOW_BOTH,0.f) && sun_batches==1 && draw_count==1,
        "flush exactly once before adding the first caster of the next batch");
 }
 draw_count=drawing=environment_drawing=sun.projecting=sun.writing=0;
}

static int copied_texel(int face,int x,int y) {
 return (copied_faces&(1<<face)) && x>=copied[face].x && x<copied[face].x+copied[face].width &&
        y>=copied[face].y && y<copied[face].y+copied[face].height;
}

static int copied_whole_cube(void) {
 int last=128*resolution_scale-1;
 for(int face=0;face<6;face++)
  if(!copied_texel(face,0,0) || !copied_texel(face,last,last)) return 0;
 return 1;
}

static void pose_caster(int mesh,const float position[3],int views,int cutout) {
 float pose[32]={0},uv[8]={1,0,0,.25f,0,1,0,.5f};
 int nodes=views==MODERN_SHADOW_VIEW?2:1, mask=0;
 pose[0]=pose[5]=pose[10]=pose[15]=1;
 memcpy(pose+16,pose,16*sizeof(float));
 memcpy(pose+16*(nodes-1)+12,position,3*sizeof(float));
 CHECK(modern_shadow_draw(mesh,pose,nodes,cutout?&mask:NULL,uv,views,0.f),"queue posed caster");
}

/* Both receivers see the same static background. The hidden body overlaps
   all six faces, so no world-only pose cache can keep the view cube clean. */
static void view_frame(int slot,const float *hands,const float *part,int cutout,int selected) {
 float origin[3]={0};
 int hand_faces;
 modern_shadow_clear_draws();
 copied_faces=copy_count=0;
 CHECK(modern_shadow_begin(slot,origin,5,0),"begin view frame");
 pose_caster(1,origin,MODERN_SHADOW_BOTH,0);
 pose_caster(2,origin,MODERN_SHADOW_WORLD,0);
 if(part) pose_caster(3,part,MODERN_SHADOW_BOTH,cutout);
 pose_caster(4,hands,MODERN_SHADOW_VIEW,0);
 hand_faces=draws[draw_count-1].faces;
 CHECK(modern_shadow_end(selected),"complete view frame");
 if(selected) {
  for(int face=0;face<6;face++) {
   int world=casters[map->depth_cube[0]-91][face], view=casters[map->depth_cube[1]-91][face];
   if(copied_faces&(1<<face))
    CHECK(copied[face].source==map->depth_cube[0] && copied[face].destination==map->depth_cube[1],
          "restore depth from the selected light's own world cube");
   CHECK((world&3)==3 && (view&3)==1,"body stays in the world and background remains in both cubes");
   CHECK(!(world&8) && !!(view&8)==!!(hand_faces&(1<<face)),"only current hands enter the view cube");
  }
 }
}

static void check_view_depth_updates(void) {
 /* Each centre projects to (1536,768) on its own 2048 face. The last
    position straddles +X and +Z, touching opposite edges of those images. */
 static const float p[][3]={{2,.5f,-1},{-2,.5f,1},{1,2,-.5f},{1,-2,.5f},{1,.5f,2},{-1,.5f,-2},{2,0,2}};
 struct modern_shadow_vertex box[2]={0};
 float light[3]={.01f,0,0},origin[3]={0},moved[3]={-2,-.5f,-1};
 resolution_scale=16; allocated=0; framebuffer=9; opaque_program=77; mesh_count=4;
 for(int i=0;i<mesh_count;i++) {
  for(int j=0;j<2;j++) {
   box[j].weight=1;
   box[j].nodes[0]=i==3;
   for(int axis=0;axis<3;axis++) box[j].position[axis]=j?.03125f:-.03125f;
  }
  mesh_bounds(&meshes[i],box,2);
  meshes[i].array=meshes[i].indices=10+i; meshes[i].count=3; meshes[i].model=1;
 }
 {
  int before=submitted[0];
  view_frame(0,p[0],NULL,0,1);
  CHECK(!copy_count && submitted[0]-before==12,"rebuild six light faces in both cubes");
 }
 meshes[0].count=60000;
 view_frame(1,p[5],NULL,0,1);
 CHECK(copied_whole_cube() && copy_count==1,"copy dense faces in one contiguous run");
 meshes[0].count=3;
 view_frame(2,p[0],p[5],1,1);
 CHECK(copied_faces==(1<<5) && copy_count==1,"only the cutout face needs the original depth copy");
 modern_shadow_clear_draws();
 copied_faces=copy_count=0;
 CHECK(modern_shadow_begin(3,origin,5,0),"begin crowded view");
 pose_caster(1,origin,MODERN_SHADOW_BOTH,0);
 for(int i=0;i<32;i++) pose_caster(3,p[1],MODERN_SHADOW_BOTH,0);
 pose_caster(4,p[0],MODERN_SHADOW_VIEW,0);
 CHECK(modern_shadow_end(1) && copied_faces==(1<<1),"copy just the face with too many submissions");
 view_frame(0,p[3],NULL,0,0);
 CHECK(!copy_count,"a skipped receiver never updates its view cube");
 for(int face=0;face<6;face++) {
  view_frame(0,p[face+1],NULL,0,1);
  CHECK(copied_faces==(1<<face) && copied[face].width<128 && copied[face].height<128,
        "only the former hand footprint needs restoring on face %d",face);
  CHECK(copied_texel(face,1513,787) && copied_texel(face,1559,748),
        "restore the projected corners of the former second-bone pose on face %d",face);
 }
 view_frame(0,p[0],p[1],0,1);
 CHECK(copied_texel(0,0,1024) && copied_texel(4,2047,1024),"restore both sides of the cube seam");
 view_frame(0,p[0],moved,0,1);
 CHECK(copied_texel(1,1536,768) && copied_texel(1,512,1280),"same-face motion changes both ends of the path");
 view_frame(0,p[0],p[2],0,1);
 CHECK(copied_texel(1,512,1280) && copied_texel(2,1536,768),"moving a shared caster erases old and adds new depth");
 view_frame(0,p[0],NULL,0,1);
 CHECK(copied_texel(2,1536,768),"restore background when a shared caster leaves");
 view_frame(0,p[0],p[5],1,1);
 CHECK(copied_texel(5,1536,768),"a new cutout contributes on its first frame");
 view_frame(0,p[0],p[5],1,1);
 CHECK(copied_texel(5,1536,768),"an unchanged pose cannot prove a cutout is unchanged");
 meshes[3].bounded=0;
 view_frame(0,p[0],NULL,0,1);
 CHECK(copied_texel(5,1536,768),"restore previous cutout depth when the part disappears");
 meshes[3].bounded=1;
 int before=submitted[0];
 view_frame(0,p[0],NULL,0,1);
 CHECK(!copy_count && submitted[0]-before==12,"rebuild the complete view after an unknown former pose");
 dispose_shadow_meshes(); mesh_count=4;
 before=submitted[0];
 view_frame(0,p[0],NULL,0,1);
 CHECK(!copy_count && submitted[0]-before==12,"rebuild the complete view when a new BSP reuses mesh handles");
 resolution_scale=8;
 view_frame(0,p[0],NULL,0,1);
 CHECK(copied_whole_cube(),"a resized view starts with complete shared depth");
 for(int radius=5;radius<=6;radius++) {
  copied_faces=0;
  CHECK(modern_shadow_begin(0,light,radius,0),"move or resize the light");
  pose_caster(1,origin,MODERN_SHADOW_BOTH,0);
  pose_caster(4,p[0],MODERN_SHADOW_VIEW,0);
  CHECK(modern_shadow_end(1) && copied_whole_cube(),"reproject unchanged poses when the light or radius changes");
 }
 modern_shadow_dispose();
}

/* A rigid box surrounds the light. The second caster moves between
   frames so that the ordinary per-face test alone must redraw it. */
static int enclosure_frame(float radius,float offset,float distance,int views,int mask) {
 float origin[3]={0},nearby[3]={offset,0,0},farther[3]={distance,0,0};
 int before=submitted[1];
 CHECK(modern_shadow_begin(0,origin,radius,0),"begin enclosed light");
 pose_caster(1,nearby,MODERN_SHADOW_BOTH,0);
 pose_caster(2,farther,views,mask);
 CHECK(modern_shadow_end(1) && map->valid && depth_mask==GL_TRUE,"publish the complete cube and restore depth writes");
 return submitted[1]-before;
}

static void check_light_enclosure(void) {
 struct modern_shadow_vertex box[2]={0};
 int before=reads;
 release_maps();
 framebuffer=9;opaque_program=77;mesh_count=2;allocated=0;
 for(int i=0;i<2;i++) {
  box[i].weight=1;
  for(int axis=0;axis<3;axis++) box[i].position[axis]=i?.03125f:-.03125f;
 }
 for(int i=0;i<2;i++) {
  mesh_bounds(&meshes[i],box,2);
  meshes[i].array=meshes[i].indices=10+i;meshes[i].count=3;meshes[i].model=1;
 }
 ready=visible=0;
 CHECK(enclosure_frame(5,0,2,MODERN_SHADOW_BOTH,0) && !tested_faces,"first frame draws without testing");
 CHECK(enclosure_frame(5,0,3,MODERN_SHADOW_BOTH,0) && tested_faces==63,"one query covers every direction");
 CHECK(enclosure_frame(5,0,2,MODERN_SHADOW_BOTH,0) && reads==before,"do not wait for an outstanding result");
 ready=1;
 CHECK(!enclosure_frame(5,0,3,MODERN_SHADOW_BOTH,0) && reads==before+1 && !map->tracked_faces,"a sealed cube occludes a moving solid");
 CHECK(!enclosure_frame(5,0,2,MODERN_SHADOW_BOTH,1) && reads==before+1,"a far cutout cannot change the sealed depth");
 CHECK(enclosure_frame(5,0,.51f,MODERN_SHADOW_BOTH,1),"use the caster bounds when it crosses the guard distance");
 CHECK(enclosure_frame(5,0,2,MODERN_SHADOW_BOTH,0),"an intervening near cutout invalidates reuse");
 tested_faces=0;
 CHECK(enclosure_frame(5,0,3,MODERN_SHADOW_BOTH,0) && tested_faces==63,"retest after the cutout leaves");
 CHECK(enclosure_frame(5,.01f,2,MODERN_SHADOW_BOTH,0) && reads==before+1,"a changed near pose discards a pending result");
 CHECK(enclosure_frame(5,.01f,3,MODERN_SHADOW_BOTH,0),"establish the new pose");
 visible=1;
 CHECK(enclosure_frame(5,.01f,2,MODERN_SHADOW_BOTH,0),"one uncovered pixel prevents reuse");
 tested_faces=visible=0;
 CHECK(enclosure_frame(5,.01f,3,MODERN_SHADOW_BOTH,0) && !tested_faces,"do not repeatedly test an open cube");
 CHECK(enclosure_frame(6,.01f,2,MODERN_SHADOW_BOTH,0),"the light projection owns the result");
 query_error=1;
 CHECK(enclosure_frame(6,.01f,3,MODERN_SHADOW_BOTH,0) && tested_faces==63,"a failed test keeps the current draws");
 query_error=0;
 CHECK(enclosure_frame(6,.01f,2,MODERN_SHADOW_BOTH,0),"a failed test cannot suppress a later draw");
 for(int i=0;i<2;i++) {
  CHECK(enclosure_frame(5,0,2,MODERN_SHADOW_BOTH,0) && enclosure_frame(5,0,3,MODERN_SHADOW_BOTH,0),"test a stable shared cube");
  CHECK(!enclosure_frame(5,0,2,MODERN_SHADOW_BOTH,0),"reuse the shared cube");
  CHECK(enclosure_frame(5,0,3,i+1,0),"private geometry bypasses reuse");
  CHECK(!map->enclosure.count,"private depth must not survive as a shared proof");
 }
 meshes[1].bounded=0;
 CHECK(enclosure_frame(5,0,2,MODERN_SHADOW_BOTH,0) && !map->enclosure.count,"unknown bounds disable the test");
 meshes[1].bounded=1;
 CHECK(enclosure_frame(5,0,3,MODERN_SHADOW_BOTH,0) && enclosure_frame(5,0,2,MODERN_SHADOW_BOTH,0),"repeat the test before a BSP change");
 dispose_shadow_meshes();mesh_count=2;
 CHECK(enclosure_frame(5,0,3,MODERN_SHADOW_BOTH,0),"new BSP invalidates the proof even if mesh indices match");
 modern_shadow_dispose();
 CHECK(deleted_queries==queries,"release the whole-cube query with the light");
}


/* Submit one mixed face. A third draw can make the depth private to either receiver. */
static int mixed_face(float x,float radius,float pose,float scale,int full,int private_view) {
 float light[3]={x,0,0},uv[8]={scale,0,0,.25f,0,1,0,.5f},bones[16]={0};
 int before=opaque_draws;
 bones[0]=bones[5]=bones[10]=bones[15]=1;
 bones[12]=pose;
 CHECK(modern_shadow_begin(0,light,radius,0),"begin mixed face");
 modern_shadow_draw(1,bones,1,&full,uv,MODERN_SHADOW_BOTH,0.f);
 modern_shadow_draw(1,bones,1,NULL,uv,MODERN_SHADOW_BOTH,0.f);
 if(private_view) modern_shadow_draw(1,bones,1,NULL,uv,private_view,0.f);
 for(int i=0;i<draw_count;i++) draws[i].faces=1;
 CHECK(modern_shadow_end(1),"end mixed face");
 return opaque_draws-before;
}

static void check_cutout_visibility(void) {
 int i;
 alpha_uniform=41;
 CHECK(mixed_face(0,4,0,1,0,0)==1 && !probes,"moving cutouts draw without a probe");
 CHECK(mixed_face(0,4,0,2,0,0)==1 && probes==1 && alpha_test,"test on the first repeat and restore alpha");
 CHECK(mixed_face(0,4,0,3,0,0)==1 && !reads && probes==1,"pending tests draw normally without waiting");
 ready=1;
 CHECK(!mixed_face(0,4,0,4,0,0) && reads==1,"fully hidden cutout can animate its UVs");
 CHECK(!mixed_face(0,4,0,5,0,0) && reads==1,"keep the proof without polling again");
 CHECK(mixed_face(0,4,1,1,0,0)==1,"bone movement invalidates hidden geometry");
 mixed_face(0,4,1,1,0,0);
 CHECK(mixed_face(1,4,1,1,0,0)==1 && reads==1,"moving the light discards a pending result");
 mixed_face(1,4,1,1,0,0);
 visible=1;
 CHECK(mixed_face(1,4,1,1,0,0)==1 && reads==2,"one passing sample keeps the cutout");
 CHECK(mixed_face(1,4,1,2,0,0)==1 && probes==3,"visible cutouts redraw without new probes");
 visible=0;
 for(i=0;i<2;i++) mixed_face(1,5,1,1,0,0);
 CHECK(!mixed_face(1,5,1,1,0,0) && probes==4,"new projection gets its own result");
 CHECK(mixed_face(1,5,1,1,1,0)==2,"an opacity change invalidates the proof");
 CHECK(mixed_face(1,5,1,1,0,0)==1,"a former solid may require alpha again");
 query_error=1;
 mixed_face(1,5,1,1,0,0);
 query_error=0;
 CHECK(mixed_face(1,5,1,1,0,0)==1 && reads==3,"a failed test cannot suppress a caster");
 for(i=0;i<2;i++) {
  CHECK(mixed_face(1,5,1,1,0,MODERN_SHADOW_WORLD)==2,"retain the private body");
  CHECK(mixed_face(1,5,1,1,0,MODERN_SHADOW_VIEW)==2,"retain the private view");
 }
 CHECK(probes==5 && queries==1,"no private-face tests or per-frame allocations");
 mixed_face(1,5,1,1,0,0);
 mixed_face(1,5,1,1,0,0);
 resolution_scale=16;
 CHECK(mixed_face(1,5,1,1,0,0)==1 && deleted_queries==1,"resize releases a pending result");
 mixed_face(1,5,1,1,0,0);
 CHECK(queries==2 && reads==3,"no result survives a new depth cube");
}

static void check_fixture_fit(void) {
 float crop[4]={0,0,1,1}, wide[16]={0};
 wide[0]=wide[5]=wide[11]=1.f; /* X/Z, Y/Z */
 for(int i=0;i<2;i++) {
  meshes[i].bounded=1;meshes[i].nodes[0]=1;
  for(int axis=0;axis<3;axis++){meshes[i].minimum[axis]=-.1f;meshes[i].maximum[axis]=.1f;}
  draws[i].mesh=i;draws[i].nodes=1;
  draws[i].matrices[0]=draws[i].matrices[5]=draws[i].matrices[10]=draws[i].matrices[15]=1.f;
 }
 draws[0].matrices[12]=.8f;draws[0].matrices[14]=3.f;
 draws[1].matrices[14]=-2.f; /* A door behind the panel cannot consume map detail. */
 draw_count=2;memcpy(environment.frame,wide,sizeof(wide));
 modern_spot_fit_objects(crop);
 CHECK(crop[2]==8 && crop[3]==8,"nearby animated geometry gets more fixture texels");
 for(int corner=0;corner<8;corner++){
  float x=.8f+(corner&1?.1f:-.1f), y=corner&2?.1f:-.1f, z=3.f+(corner&4?.1f:-.1f);
  float u=(x/z*.5f+.5f)*crop[2]-crop[0],v=(y/z*.5f+.5f)*crop[3]-crop[1];
  float drawn_u=.5f+.5f*(environment.frame[0]*x+environment.frame[8]*z)/z;
  float drawn_v=.5f+.5f*(environment.frame[5]*y+environment.frame[9]*z)/z;
  CHECK(u>0 && u<1 && v>0 && v<1 && fabsf(u-drawn_u)<.0001f && fabsf(v-drawn_v)<.0001f,
    "every posed corner is inside the tile at the receiver sampling coordinate");
 }
 crop[0]=crop[1]=0;crop[2]=crop[3]=1;
 memcpy(environment.frame,wide,sizeof(wide));draws[1].matrices[14]=0;
 modern_spot_fit_objects(crop);
 CHECK(!memcmp(environment.frame,wide,sizeof(wide)) && crop[2]==1 && crop[3]==1,"a caster crossing the light plane keeps complete coverage");
 draws[1].matrices[14]=-2.f;spots.spot_partial=1;modern_spot_fit_objects(crop);
 CHECK(!memcmp(environment.frame,wide,sizeof(wide)),"a previously flushed batch retains its projection");
 spots.spot_partial=0;draw_count=0;memset(draws,0,2*sizeof(draws[0]));memset(meshes,0,2*sizeof(meshes[0]));
}

/* Sample the skinned triangle surface, not just its vertices: a large
   triangle can cross a face or the light radius with every vertex outside. */
static void check_surface_bounds(void) {
 struct modern_shadow_vertex v[3]={0};
 struct shadow_mesh mesh={0};
 float bones[32],light[4]={0,0,0,8},p[3][3];
 unsigned int random=173;
 int trial,i,j,k,a,b,faces,face,culled=0,samples=0;
 for(trial=0;trial<400;trial++) {
  for(i=0;i<32;i++) {
   random=random*1664525U+1013904223U;
   bones[i]=(float)((int)((random>>16)%2001)-1000)/200.f;
  }
  for(i=0;i<2;i++) {
   bones[i*16+3]=bones[i*16+7]=bones[i*16+11]=0;bones[i*16+15]=1;
  }
  for(i=0;i<3;i++) {
   v[i].nodes[0]=0;v[i].nodes[1]=1;v[i].weight=(float)i/2;
   for(j=0;j<3;j++) {
    random=random*1664525U+1013904223U;
    v[i].position[j]=(float)((int)((random>>16)%2001)-1000)/(trial%3==0?100.f:trial%3==1?1000.f:10000.f);
   }
   for(j=0;j<3;j++) {
    float endpoints[2];
    for(k=0;k<2;k++) endpoints[k]=bones[k*16+12+j]+bones[k*16+j]*v[i].position[0]+
        bones[k*16+4+j]*v[i].position[1]+bones[k*16+8+j]*v[i].position[2];
    p[i][j]=endpoints[0]*v[i].weight+endpoints[1]*(1-v[i].weight);
   }
  }
  mesh_bounds(&mesh,v,3);faces=mesh_faces(&mesh,bones,2,light,&(float){0},&(int){0});
  culled+=faces!=63;
  for(a=0;a<=20;a++) for(b=0;b<=20-a;b++) {
   float q[3],distance=0;
   for(j=0;j<3;j++) { q[j]=(p[0][j]*a+p[1][j]*b+p[2][j]*(20-a-b))/20;distance+=q[j]*q[j]; }
   if(distance>light[3]*light[3]) continue;
   for(face=0;face<6;face++) {
    float depth=(face&1)?-q[face/2]:q[face/2];
    if(depth<.00001f) continue;
    for(j=0;j<3;j++) if(j!=face/2 && (q[j]>depth || -q[j]>depth)) break;
    if(j==3) { samples++;CHECK(faces&(1<<face),"every visible skinned surface sample retains its cube face"); }
   }
  }
 }
 CHECK(culled>50 && samples>1000,"surface sampling exercises rejected faces and visible geometry");
}
int main(int argc,char **argv) {
 check_fixture_fit();
 float matrix[16]={0},uv[8]={1,0,0,.25f,0,1,0,.5f},origin[3]={0};int i;
 struct modern_shadow_uniforms uniforms={0};uniforms.slots=42;
 check_surface_bounds();
 modern_shadow_dispose();modern_shadow_dispose();
 CHECK(!delete_calls && !handoffs,"unused shadow feature never calls the driver during cleanup");
 framebuffer=9;mesh_count=3;
 for(i=0;i<3;i++) { meshes[i].array=meshes[i].indices=10+i;meshes[i].count=3; }
 CHECK(!modern_shadow_begin(-1,origin,2,0) && !modern_shadow_begin(MODERN_SHADOW_LIGHTS,origin,2,0),"invalid slot never allocates");
 CHECK(modern_shadow_begin(0,origin,2,0),"first light begins");
 CHECK(!modern_shadow_begin(1,origin,2,0),"cannot overwrite an unfinished submission");
 sun_detail_caster=1;
 CHECK(modern_shadow_draw(1,matrix,1,NULL,uv,MODERN_SHADOW_BOTH,0.f),"shared caster");
 CHECK(sun_detail_in_batch==1,"batch retains the detail flag of a submitted caster");
 sun_detail_caster=0;
 CHECK(modern_shadow_draw(2,matrix,1,NULL,uv,MODERN_SHADOW_WORLD,0.f),"world body/weapon");
 CHECK(modern_shadow_draw(3,matrix,1,NULL,uv,MODERN_SHADOW_VIEW,0.f),"viewmodel arms/weapon");
 CHECK(modern_shadow_end(1),"complete depth maps");
 CHECK(offset_disabled>0,"Hard disables slope bias at 1024");
 CHECK(allocated==2 && handoffs==1 && !drawing,"lazy view allocation and balanced renderer handoff");
 CHECK(copy_count==1 && copied_whole_cube() && submitted[0]==6 && submitted[1]==6 && submitted[2]==6,"shared casters render once without mixing private geometry");
 CHECK(draw_counts[0][0]==6 && draw_counts[0][1]==6 && !draw_counts[0][2],"world retains full body, excludes viewmodel");
 CHECK(draw_counts[1][0]==6 && !draw_counts[1][1] && draw_counts[1][2]==6,"view sees environment and own pose without hidden body");
 modern_shadow_bind(&uniforms);CHECK(bound[0]==91 && !bound[1],"only valid map binds");
 CHECK(slot_writes==1,"first receiver gets slot values");
 modern_shadow_bind(&uniforms);CHECK(slot_writes==1,"identical receiver retains slot uniforms");
 { struct modern_shadow_uniforms other={0}; other.slots=42;modern_shadow_bind(&other);
   CHECK(slot_writes==2,"a second program receives its own slot values"); }
 offset_disabled=0;
 CHECK(modern_shadow_begin(1,origin,2,1),"second independent light");
 modern_shadow_draw(1,matrix,1,NULL,uv,MODERN_SHADOW_BOTH,0.f);
 modern_shadow_draw(3,matrix,1,NULL,uv,MODERN_SHADOW_VIEW,0.f);
 CHECK(modern_shadow_end(1) && maps[0].valid && maps[1].valid,"second pass retains first light");
 CHECK(offset_disabled>0,"Soft disables slope bias at 1024");
 modern_shadow_bind(&uniforms);CHECK(bound[0]==91 && bound[1]==93,"two world receiver maps");
 receiver=1;modern_shadow_bind(&uniforms);CHECK(bound[0]==92 && bound[1]==94,"two first-person receiver maps");
 map_slots[0]=1;map_slots[1]=0;modern_shadow_bind(&uniforms);
 CHECK(bound[0]==94 && bound[1]==92,"model slot order independent of depth-map ownership");
 modern_shadow_clear_draws();CHECK(!maps[0].valid && !maps[1].valid,"window invalidates both transient bindings");
 modern_shadow_begin(1,origin,2,0);
 modern_shadow_draw(1,matrix,1,NULL,uv,MODERN_SHADOW_BOTH,0.f);modern_shadow_end(1);
 CHECK(!maps[1].view_map && allocated==4,"hidden viewmodel adds no second pass");
 modern_shadow_bind(&uniforms);CHECK(bound[0]==93,"no stale view map after visibility change");
 modern_shadow_clear_draws();modern_shadow_begin(0,origin,2,0);
 /* Exercise allocation failure with the previous owned name released. */
 maps[0].depth_cube[1]=0;allocated=1;fail_fbo=1;
 modern_shadow_draw(3,matrix,1,NULL,uv,MODERN_SHADOW_VIEW,0.f);
 CHECK(!modern_shadow_end(1) && resource_failed && !drawing && handoffs==4,"failed map falls back and restores renderer");
 CHECK(deleted_textures==4 && !maps[0].valid && !maps[1].valid,"allocation failure immediately releases the complete map set");
 modern_shadow_dispose();
 CHECK(deleted_textures==4 && !maps[0].depth_cube[0] && !maps[1].depth_cube[1] && !resource_failed,"disable/map reset releases all maps and retries resources");
 i=delete_calls;modern_shadow_dispose();
 CHECK(delete_calls==i,"repeated cleanup does not submit empty texture deletions");
 allocated=deleted_textures=0;fail_fbo=0;framebuffer=9;mesh_count=1;meshes[0].indices=10;meshes[0].count=3;
 for(i=0;i<MODERN_SHADOW_LIGHTS;i++) {
  CHECK(modern_shadow_begin(i,origin,2,0),"each budget slot allocates independently");
  modern_shadow_draw(1,matrix,1,NULL,uv,MODERN_SHADOW_BOTH,0.f);
  modern_shadow_draw(1,matrix,1,NULL,uv,MODERN_SHADOW_VIEW,0.f);
  CHECK(modern_shadow_end(1),"world and first-person maps complete for every slot");
  CHECK(allocated==2*(i+1),"unused slots are not preallocated");
 }
 map_slots[0]=MODERN_SHADOW_LIGHTS-1;map_slots[1]=MODERN_SHADOW_LIGHTS-2;
 receiver=1;modern_shadow_bind(&uniforms);
 CHECK(bound[0]==90+2*MODERN_SHADOW_LIGHTS && bound[1]==88+2*MODERN_SHADOW_LIGHTS,"final slots bind their own view maps");
 modern_shadow_clear_draws();
 for(i=0;i<MODERN_SHADOW_LIGHTS;i++) CHECK(!maps[i].valid,"all slots invalidated at window boundary");
 /* A live size change releases all cubes, retaining immutable mesh handles.
    Re-selecting the same size must not churn resources. */
 resolution_scale=16;allocated=0;
 offset_disabled=0;
 CHECK(modern_shadow_begin(0,origin,2,0),"2048 begins without a feature reset");
 CHECK(deleted_textures==2*MODERN_SHADOW_LIGHTS && allocated==1,"resize frees every old cube before lazy allocation");
 CHECK(mesh_count==1 && meshes[0].indices==10,"resize preserves converted geometry");
 modern_shadow_draw(1,matrix,1,NULL,uv,MODERN_SHADOW_BOTH,0.f);modern_shadow_end(1);
 CHECK(viewport_size==2048 && offset_disabled>0,"2048 retains its original depth rasterization");
 i=delete_calls;
 modern_shadow_begin(0,origin,2,0);modern_shadow_end(1);
 CHECK(delete_calls==i && allocated==1,"same resolution reuses resources");
 resolution_scale=4;allocated=0;resource_failed=1;
 CHECK(modern_shadow_begin(0,origin,2,0) && !resource_failed,"resolution change retries failed resources");
 modern_shadow_draw(1,matrix,1,NULL,uv,MODERN_SHADOW_BOTH,0.f);modern_shadow_end(1);
 CHECK(viewport_size==512,"512 raster dimensions");
 resolution_scale=1;allocated=0;
 CHECK(modern_shadow_begin(0,origin,2,0),"return to stock resolution");
 modern_shadow_draw(1,matrix,1,NULL,uv,MODERN_SHADOW_BOTH,0.f);modern_shadow_end(1);
 CHECK(viewport_size==128,"128 raster dimensions");
 modern_shadow_dispose();CHECK(deleted_textures==2*MODERN_SHADOW_LIGHTS+3,"all old and replacement cubes released");
 {
  struct modern_shadow_vertex vertices[3]={0};
  float bones[32]={0},light[4]={0,0,0,20};
  int face;
  bones[0]=bones[5]=bones[10]=bones[15]=1;
  memcpy(bones+16,bones,64);
  vertices[0].position[0]=vertices[0].position[1]=vertices[0].position[2]=-.1f;
  vertices[1].position[0]=vertices[1].position[1]=vertices[1].position[2]=.1f;
  vertices[0].weight=vertices[1].weight=1;
  mesh_bounds(&meshes[0],vertices,2);
  CHECK(mesh_faces(&meshes[0],bones,1,light,&(float){0},&(int){0})==63,"a box around the light retains every face");
  {
   int order[3]={0,1,2};
   float frame[16]={0},depth;
   frame[10]=-1;
   for(i=0;i<3;i++) {
    draws[i].mesh=0;draws[i].nodes=1;
    memcpy(draws[i].matrices,bones,16*sizeof(float));
    draws[i].matrices[14]=i?10:5;
   }
   mesh_faces(&meshes[0],draws[1].matrices,1,light,&depth,&(int){0});
   CHECK(depth>=10,"point order uses the furthest extent of the posed box");
   order_sun_casters(order,3,frame);
   CHECK(order[0]==1 && order[1]==2 && order[2]==0,"sun sorts along its axis and preserves ties");
  }
  {
   struct shadow_mesh close;
   vertices[0].position[0]=vertices[1].position[0]=.0024f;
   vertices[0].position[1]=vertices[0].position[2]=-.0005f;
   vertices[1].position[1]=vertices[1].position[2]=.0005f;
   mesh_bounds(&close,vertices,2);
   CHECK(mesh_faces(&close,bones,1,light,&(float){0},&(int){0})==1,"a close caster survives the near-plane face bound");
   for(face=0;face<3;face++) {
    vertices[0].position[face]=-.1f;vertices[1].position[face]=.1f;
   }
  }
  for(face=0;face<6;face++) {
   bones[12]=bones[13]=bones[14]=0;bones[12+face/2]=(face&1)?-10:10;
   CHECK(mesh_faces(&meshes[0],bones,1,light,&(float){0},&(int){0})==(1<<face),"isolated box selects the correct cube face");
  }
  bones[12]=bones[14]=10;bones[13]=0;
  CHECK(mesh_faces(&meshes[0],bones,1,light,&(float){0},&(int){0})==17,"seam-crossing geometry retains both faces");
  light[3]=2;
  CHECK(!mesh_faces(&meshes[0],bones,1,light,&(float){0},&(int){0}),"distant geometry cannot occlude a receiver inside the light");
  vertices[0].nodes[1]=vertices[1].nodes[1]=1;
  vertices[0].weight=vertices[1].weight=.5f;
  mesh_bounds(&meshes[0],vertices,2);
  bones[12]=10;bones[14]=0;bones[28]=-10;
  CHECK(mesh_faces(&meshes[0],bones,2,light,&(float){0},&(int){0})==63,"blended vertices between separated bones remain conservative");
  CHECK(mesh_faces(&meshes[0],bones,1,light,&(float){0},&(int){0})==63,"unknown pose retains the original submission");
  vertices[0].weight=2;mesh_bounds(&meshes[0],vertices,2);
  CHECK(mesh_faces(&meshes[0],bones,2,light,&(float){0},&(int){0})==63,"unsupported weights disable rejection");
  vertices[0].weight=vertices[1].weight=1;mesh_bounds(&meshes[0],vertices,2);
  framebuffer=9;mesh_count=1;meshes[0].indices=10;meshes[0].count=3;
  allocated=0;resolution_scale=8;
  CHECK(modern_shadow_begin(0,origin,2,0),"far viewmodel test begins");
  CHECK(modern_shadow_draw(1,bones,2,NULL,uv,MODERN_SHADOW_VIEW,0.f) && !draw_count,
        "a distant viewmodel does not queue a draw or require a second cube");
  CHECK(modern_shadow_end(1) && !maps[0].view_map && allocated==1,"far light keeps only its world cube");
  bones[12]=.5f;
  copied_faces=0;
  modern_shadow_begin(0,origin,2,0);
  modern_shadow_draw(1,bones,2,NULL,uv,MODERN_SHADOW_BOTH,0.f);
  modern_shadow_draw(1,bones,2,NULL,uv,MODERN_SHADOW_VIEW,0.f);
  CHECK(modern_shadow_end(0) && !copied_faces && allocated==1 && !maps[0].view_map,
        "an unselected view light never allocates or copies a second cube");
  copied_faces=0; memset(cleared,0,sizeof(cleared));
  CHECK(modern_shadow_begin(0,origin,2,0),"near light begins");
  CHECK(modern_shadow_draw(1,bones,2,NULL,uv,MODERN_SHADOW_VIEW,0.f),"near viewmodel remains a caster");
  CHECK(modern_shadow_end(1) && maps[0].view_map && allocated==2,"near light retains the independent first-person cube");
  CHECK(!copied_faces && cleared[maps[0].depth_cube[1]-91]==63, "new private cube starts empty on every face");
  {
   unsigned int previous_dirty = 63 & ~maps[0].view_clear_faces;
   CHECK(previous_dirty && previous_dirty != 63, "near caster covers a subset of faces");
   memset(cleared,0,sizeof(cleared));
   modern_shadow_begin(0,origin,2,0);
   modern_shadow_draw(1,bones,2,NULL,uv,MODERN_SHADOW_VIEW,0.f);
   modern_shadow_end(1);
   CHECK(!copied_faces && cleared[maps[0].depth_cube[1]-91]==previous_dirty,
         "view cube clears every previous private caster without copying known empty faces");
  }
  for (i=1;i<3;i++) { meshes[i].array=meshes[i].indices=10+i;meshes[i].count=3; }
  for (int turn=0;turn<4;turn++) {
   unsigned common=turn==0?17:turn<3?34:0, world=12, view=33;
   unsigned held=maps[0].view_clear_faces;
   int needed=turn!=1;
   mesh_count=3; copied_faces=copy_count=0;
   modern_shadow_begin(0,origin,2,0);
   if(common) { modern_shadow_draw(1,bones,2,NULL,uv,MODERN_SHADOW_BOTH,0.f); draws[draw_count-1].faces=common; }
   modern_shadow_draw(2,bones,2,NULL,uv,MODERN_SHADOW_WORLD,0.f); draws[draw_count-1].faces=world;
   modern_shadow_draw(3,bones,2,NULL,uv,MODERN_SHADOW_VIEW,0.f); draws[draw_count-1].faces=view;
   CHECK(modern_shadow_end(needed),"render separated face groups");
   CHECK(maps[0].view_map==needed,"view map follows this frame's receiver");
   if (!needed) CHECK(maps[0].view_clear_faces==held,"skip retains stale faces for later clearing");
   CHECK(copied_faces==(needed?common:0) && copy_count==(needed && common?2:0),"copy just the disjoint common faces");
   for (int face=0;face<6;face++) {
    int shared=(common>>face)&1;
    CHECK(casters[maps[0].depth_cube[0]-91][face]==(shared|(((world>>face)&1)<<1)),"exact world face contents");
    if (needed) CHECK(casters[maps[0].depth_cube[1]-91][face]==(shared|(((view>>face)&1)<<2)),"exact private face contents");
   }
  }
  modern_shadow_begin(0,origin,4,0); modern_shadow_end(1);
  CHECK(maps[0].clear_faces==63,"an empty world cube clears previous private casters");
  face_clears=0;
  modern_shadow_begin(0,origin,4,0); modern_shadow_end(1);
  CHECK(!face_clears,"previously empty depth faces need no attachment clear");
  {
   int full=1, cutout=0;
   opaque_program=77;
   meshes[0].model=1;meshes[0].bounded=0;meshes[0].array=10;
   modern_shadow_begin(0,origin,4,0);
   modern_shadow_draw(1,bones,2,&full,uv,MODERN_SHADOW_WORLD,0.f);
   lookup_serial++;
   modern_shadow_draw(1,bones,2,&cutout,uv,MODERN_SHADOW_WORLD,0.f);
   modern_shadow_end(1);
   CHECK(!opaque_draws,"a reupload before rendering invalidates an earlier opaque draw");
   modern_shadow_begin(0,origin,4,0);
   modern_shadow_draw(1,bones,2,&full,uv,MODERN_SHADOW_WORLD,0.f);
   modern_shadow_draw(1,bones,2,&cutout,uv,MODERN_SHADOW_WORLD,0.f);
   modern_shadow_end(1);
   CHECK(opaque_draws==6,"only the opaque model uses depth-only on all six faces");
   meshes[0].model=0;
   modern_shadow_begin(0,origin,4,0);
   modern_shadow_draw(1,bones,2,&full,uv,MODERN_SHADOW_WORLD,0.f);
   modern_shadow_end(1);
   CHECK(opaque_draws==6,"textured world geometry keeps its material shader");
   modern_shadow_begin(0,origin,4,0);
   modern_shadow_draw(1,bones,2,NULL,uv,MODERN_SHADOW_WORLD,0.f);
   modern_shadow_draw(1,bones,2,&cutout,uv,MODERN_SHADOW_WORLD,0.f);
   modern_shadow_end(1);
   CHECK(opaque_draws==12,"only untextured world geometry uses the opaque depth program");
   meshes[0].model=1;
   {
    int direct=2, other=3;
    modern_shadow_begin(0,origin,4,0);
    modern_shadow_draw(1,bones,2,&direct,uv,MODERN_SHADOW_WORLD,0.f);
    modern_shadow_draw(1,bones,2,&other,uv,MODERN_SHADOW_WORLD,0.f);
    CHECK(draws[0].alpha==5 && draws[1].alpha==5,"native and unsupported cutouts skip the MCC mask lookup");
    modern_shadow_draw(1,bones,2,NULL,uv,MODERN_SHADOW_WORLD,0.f);
    CHECK(!draws[2].alpha && draws[2].opacity_serial==lookup_serial,"a model without an alpha test uses depth-only");
    modern_shadow_draw(1,bones,2,NULL,uv,MODERN_SHADOW_WORLD,.5f);
    CHECK(!draws[3].opacity_serial && draws[3].camouflage==.5f,"partial camouflage bypasses opaque depth");
    modern_shadow_clear_draws();
    modern_shadow_end(1);
   }
   {
    int order[4];
    struct shadow_face_draws face;
    modern_shadow_begin(0,origin,4,0);
    modern_shadow_draw(1,bones,2,&cutout,uv,MODERN_SHADOW_WORLD,0.f);
    modern_shadow_draw(1,bones,2,&full,uv,MODERN_SHADOW_BOTH,0.f);
    modern_shadow_draw(1,bones,2,&cutout,uv,MODERN_SHADOW_VIEW,0.f);
    modern_shadow_draw(1,bones,2,&full,uv,MODERN_SHADOW_VIEW,0.f);
    CHECK(shadow_draw_order(order,lookup_serial)==2 && order[0]==1 && order[1]==3 &&
          order[2]==0 && order[3]==2,"solid first, stable within both groups");
    CHECK(draws[0].alpha==6 && draws[1].alpha==5 && draws[2].views==MODERN_SHADOW_VIEW,
          "only cutouts use a mask, and the original pose and view order survives");
    CHECK(!shadow_draw_order(order,0) && order[0]==0 && order[3]==3,"ordinary draw order without depth program");
    CHECK(!shadow_draw_order(order,lookup_serial+1) && order[1]==1,"discard stale classifications");
    for (i=0;i<4;i++) draws[i].faces=3;
    shadow_face_order(&face,1,MODERN_SHADOW_VIEW,1,lookup_serial);
    CHECK(face.count[0]==1 && face.count[1]==1 &&
          face.index[0][0]==2 && face.index[1][0]==3,"private groups contain only their own draws");
    shadow_face_order(&face,1,MODERN_SHADOW_VIEW,0,lookup_serial);
    CHECK(face.count[0]==1 && face.count[1]==2 && face.index[0][0]==2 &&
          face.index[1][0]==1 && face.index[1][1]==3,"rebuilt view includes shared depth but never the body");
    shadow_face_order(&face,1,MODERN_SHADOW_BOTH,1,lookup_serial);
    CHECK(!face.count[0] && face.count[1]==1 &&
          face.index[1][0]==1,"shared pass omits both private views");
    draws[2].views=draws[3].views=MODERN_SHADOW_WORLD;
    draws[2].faces=1;
    shadow_face_order(&face,1,MODERN_SHADOW_WORLD,0,lookup_serial);
    CHECK(face.count[0]==2 && face.count[1]==2 &&
          face.index[0][0]==0 && face.index[0][1]==2 && face.index[1][0]==1 && face.index[1][1]==3,
          "interleaved draws become two stable runs with solids first");
    shadow_face_order(&face,2,MODERN_SHADOW_WORLD,0,lookup_serial);
    CHECK(face.count[0]==1 && face.count[1]==2,
          "another face filters out the absent cutout");
    shadow_face_order(&face,1,MODERN_SHADOW_WORLD,0,0);
    CHECK(!face.count[1] && face.count[0]==4 &&
          face.index[0][2]==2,"no depth-only shader retains the queue");
    shadow_face_order(&face,1,MODERN_SHADOW_WORLD,0,lookup_serial+1);
    CHECK(!face.count[1],"stale classification never skips alpha");
    draws[1].sort_depth=3;draws[3].sort_depth=1;
    shadow_face_order(&face,1,MODERN_SHADOW_WORLD,0,lookup_serial);
    CHECK(face.index[1][0]==3 && face.index[1][1]==1 && face.index[0][0]==0 && face.index[0][1]==2,
          "sort just the solids on the face without moving the original queue");
    modern_shadow_clear_draws();
    modern_shadow_end(1);
   }
   for (i=0;i<2;i++) {
    modern_shadow_clear_draws();
    modern_shadow_begin(0,origin,4,0);
    modern_shadow_draw(1,bones,2,&full,uv,MODERN_SHADOW_BOTH,0.f);
    face_clears=0;
    modern_shadow_end(1);
   }
   CHECK(opaque_draws==18 && !face_clears,"an unchanged opaque face retains its depth");
   bones[16+12]+=1;
   modern_shadow_begin(0,origin,4,0);
   modern_shadow_draw(1,bones,2,&full,uv,MODERN_SHADOW_BOTH,0.f);
   modern_shadow_end(1);
   CHECK(opaque_draws==24,"changing a bone redraws every affected face");
   modern_shadow_begin(0,origin,5,0);
   modern_shadow_draw(1,bones,2,&full,uv,MODERN_SHADOW_BOTH,0.f);
   modern_shadow_end(1);
   CHECK(opaque_draws==30,"a new light radius changes the projection");
   modern_shadow_begin(0,origin,5,0);
   modern_shadow_draw(1,bones,2,&full,uv,MODERN_SHADOW_BOTH,0.f);
   modern_shadow_draw(1,bones,2,&cutout,uv,MODERN_SHADOW_BOTH,0.f);
   draws[1].faces=1;
   modern_shadow_end(1);
   CHECK(opaque_draws==31,"a cutout prevents reuse on its face only");
   modern_shadow_begin(0,origin,5,0);
   modern_shadow_draw(1,bones,2,&full,uv,MODERN_SHADOW_BOTH,0.f);
   modern_shadow_draw(1,bones,2,&full,uv,MODERN_SHADOW_WORLD,0.f);
   draws[1].faces=2;
   modern_shadow_draw(1,bones,2,&cutout,uv,MODERN_SHADOW_VIEW,0.f);
   draws[2].faces=4;
   copied_faces=0;
   modern_shadow_end(1);
   CHECK(opaque_draws==34 && copied_faces==63,"redraw removed cutouts and private bodies before sharing clean faces");
   modern_shadow_begin(0,origin,5,0);
   modern_shadow_draw(1,bones,2,&full,uv,MODERN_SHADOW_BOTH,0.f);
   modern_shadow_end(1);
   CHECK(opaque_draws==35,"removing a private body invalidates its face");
   origin[1]+=1;
   modern_shadow_begin(0,origin,5,0);
   modern_shadow_draw(1,bones,2,&full,uv,MODERN_SHADOW_BOTH,0.f);
   modern_shadow_end(1);
   CHECK(opaque_draws==41,"a moving light redraws the same meshes");
   dispose_shadow_meshes();
   mesh_count=1;
   modern_shadow_begin(0,origin,5,0);
   modern_shadow_draw(1,bones,2,&full,uv,MODERN_SHADOW_BOTH,0.f);
   modern_shadow_end(1);
   CHECK(opaque_draws==47,"the next BSP can reuse mesh numbers but never their depth");
   for (i=0;i<2;i++) {
    modern_shadow_begin(0,origin,5,0);
    for (int j=0;j<=SHADOW_FACE_NODES/2;j++) {
     modern_shadow_draw(1,bones,2,&full,uv,MODERN_SHADOW_BOTH,0.f);
     draws[j].faces=1;
    }
    modern_shadow_end(1);
   }
   CHECK(opaque_draws==47+2*(SHADOW_FACE_NODES/2+1),"an oversized pose list always redraws");
  }
  check_cutout_visibility();
  modern_shadow_dispose();
  CHECK(deleted_queries==queries,"dispose releases the last pending query");
 }
 check_view_depth_updates();
 check_light_enclosure();
 check_sun_queue();
 return 0;
}
