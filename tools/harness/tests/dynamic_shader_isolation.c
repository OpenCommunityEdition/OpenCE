#include "harness.h"
#include "platform.inc"
typedef unsigned long DWORD;
typedef unsigned int GLuint;
typedef int BOOL;
#define XGPU_VERTEX_ATTRIBUTE_COUNT 16
#define D3DRS_PS_MAX 64
#define GL_VERTEX_SHADER 1
struct nv2a_vertex_lighting;
struct nv2a_pixel_shader_key;
struct plasma_occlusion_uniforms { int enabled; };
struct modern_shadow_uniforms { int light; };
struct program_entry { GLuint program; int plasma_model_slots; struct plasma_occlusion_uniforms plasma_occlusion; struct modern_shadow_uniforms modern_shadow; unsigned int uploaded_plasma_mask; };
static struct { const char *dump_shaders; } debug_settings;
static int requests, pp = 1, fail_compile, fail_link, last_lit, last_optional;
static BOOL surface_bloom_enabled;
static unsigned char surface_bloom_lightmap;
static int mask_ends, mask_kept;
#define xgpu_post_surface_bloom_end(keep) (mask_ends++, mask_kept = (keep))
#define xgpu_gl_state_invalidate() ((void)0)
static int gpu_calls, bound, looked_up;
static int shadow_stage, shadow_mask, fail_shadow, shadow_attempts;
static int prepare_spot_models, spot_active, fail_combined, attempted_shadow;
#ifndef HALO_GLES
static GLuint prepare_array, prepared_vertex, prepared_fragment;
static int queued, prepared_slots;
static void queue_shadow_program(GLuint vertex, GLuint fragment, BOOL slots)
{
 queued++;
 prepared_vertex=vertex;
 prepared_fragment=fragment;
 prepared_slots=slots;
}
#endif
static int modern_shadows_world_stage(void) { return shadow_stage; }
static unsigned modern_shadows_model_mask(void) { return shadow_mask; }
static void modern_shadow_bind(const struct modern_shadow_uniforms *u) { gpu_calls++; }
static void modern_shadows_cancel(void) {}
static float mask0, mask1;
static const struct nv2a_vertex_lighting *translated_lighting;
static char *nv2a_vertex_shader_to_glsl(const DWORD *words, unsigned long count,
 unsigned long packed, const struct nv2a_vertex_lighting *lighting, BOOL plasma)
{
 char *result = malloc(3);
 translated_lighting=lighting;
 result[0] = plasma ? '1' : '0'; result[1] = lighting ? '1' : '0'; result[2] = 0;
 return result;
}
static GLuint shader_deferred(int kind, const char *source, const char *label)
{ requests++; return fail_compile && source[0]=='1' ? 0 : requests; }
static BOOL per_pixel_lighting(void) { return pp; }
static GLuint fragment_shader_get(const struct nv2a_pixel_shader_key *key);
struct shadow_program_pair;
static struct program_entry *program_get(GLuint vs, GLuint fs, BOOL optional, BOOL modern, struct shadow_program_pair *pending)
{
 static struct program_entry entries[64];
 CHECK(!pending, "gameplay draw entered loading");
 last_optional = optional;
 if (modern) { shadow_attempts++; if (fail_shadow || (fail_combined && attempted_shadow==5)) return NULL; }
 if (!vs || !fs || (fail_link && last_lit && optional)) return NULL;
 CHECK(vs < 64, "bounded lazy variants"); entries[vs].program = vs;
 return &entries[vs];
}
static void platform_log(const char *format, ...) {}
static int glGetUniformLocation(GLuint program, const char *name)
{ gpu_calls++; looked_up++; return 42; }
static void plasma_occlusion_model_initialize(GLuint program, struct plasma_occlusion_uniforms *uniforms)
{ gpu_calls++; }
static void plasma_occlusion_bind_model(const struct plasma_occlusion_uniforms *uniforms, unsigned int light_mask)
{ gpu_calls++; bound++; }
static void glUniform2f(int location, float a, float b)
{ gpu_calls++; mask0=a; mask1=b; }
static int environment_active;
static int modern_spot_model_active(void) { return spot_active; }
static int modern_environment_model_active(void) { return environment_active; }
#include "under_test.inc"
static GLuint fragment_shader_get(const struct nv2a_pixel_shader_key *key)
{
 if (key->surface_bloom) return 0;
 attempted_shadow=key->modern_shadow;
 last_lit = key->per_pixel_lighting != 0;
 CHECK(!key->plasma_model || key->per_pixel_lighting==2, "only feature per-pixel sources need a different key");
 return 1 + key->per_pixel_lighting + key->plasma_model*3;
}
int main(int argc, char **argv)
{
 struct vertex_shader_object program = {0};
 struct nv2a_pixel_shader_key key = {0};
 struct program_entry *stock, *enhanced;
 struct program_entry entry = {1, -1, {0}};
 int n, base, immediate, lit, lights;
 program.lighting.lights=2; device.vertex_shader=&program;
#ifndef HALO_GLES
 program.shadow_model=TRUE;
#endif
#ifndef HALO_ANDROID
 program.plasma_model=TRUE;
 program.plasma_lighting.lights=2;
#endif
 if (!strcmp(argv[1], "surface_bloom"))
 {
  for (n=_surface_bloom_occluder; n<=_surface_bloom_sand; n++)
  {
   surface_bloom_enabled=TRUE;
   surface_bloom_lightmap=key.surface_bloom=n;
   shadow_stage=n==_surface_bloom_occluder ? 1 : 0;
   mask_ends=0;
   CHECK(draw_program_get(&program,FALSE,&key,0), "retry the same draw without the mask");
   CHECK(!surface_bloom_enabled && !surface_bloom_lightmap && !key.surface_bloom, "stop writing the mask");
   CHECK(mask_ends==1 && !mask_kept, "discard the incomplete mask");
   CHECK(!program.lighting_failed && key.per_pixel_lighting==2, "preserve lighting");
#ifndef HALO_GLES
   CHECK(!program.modern_shadow_failed && key.modern_shadow==shadow_stage, "preserve shadows");
#endif
  }
  return 0;
 }
 if (!strcmp(argv[1], "unmarked_shadow"))
 {
  program.lighting.lights=0; pp=0;
  stock=draw_program_get(&program,FALSE,&key,0);
  CHECK(stock && !key.modern_shadow && !key.per_pixel_lighting,"unregistered stock program stays per-vertex");
  CHECK(!translated_lighting,"unregistered stock shader receives no lighting translation metadata");
  shadow_mask=1;
  enhanced=draw_program_get(&program,FALSE,&key,1);
#ifndef HALO_GLES
  CHECK(enhanced && key.modern_shadow==3 && key.per_pixel_lighting==2,"verified transparent receiver uses pixel shadows");
  CHECK(translated_lighting==&program.plasma_lighting,"optional shader gets verified normal and position metadata");
  CHECK(!program.lighting.lights,"shadow reception does not register the stock program");
  CHECK(draw_program_get(&program,FALSE,&key,0)==enhanced && key.modern_shadow==3 && key.plasma_model,
        "native and plasma lights use the same prepared receiver");
  shadow_mask=0;
  CHECK(draw_program_get(&program,FALSE,&key,0)==stock && !key.modern_shadow,"clearing receiver shadows restores the exact stock program");
  CHECK(draw_program_get(&program,FALSE,&key,1) && !key.per_pixel_lighting,"lighting alone preserves established vertex behavior");
#else
  CHECK(enhanced==stock && !key.modern_shadow && !key.per_pixel_lighting,"Android keeps unregistered shaders stock");
#endif
  return 0;
 }
 if (!strcmp(argv[1], "environment"))
 {
  pp=0; shadow_mask=0;
  for (lights=1;lights<=2;lights++)
  for (lit=0;lit<2;lit++)
  {
   memset(&program,0,sizeof(program));
#ifndef HALO_ANDROID
   program.plasma_model=(lights==2);
   program.plasma_lighting.lights=lights;
#endif
#ifndef HALO_GLES
   program.shadow_model=TRUE;
#endif
   program.lighting.lights=lit*lights;
   environment_active=0;
   stock=draw_program_get(&program,FALSE,&key,0);
   CHECK(stock && !key.modern_shadow && !key.plasma_model,"inactive environment and empty shadow slots use stock shading");
   environment_active=1;
   enhanced=draw_program_get(&program,FALSE,&key,0);
#ifndef HALO_GLES
   CHECK(enhanced && key.modern_shadow==3 && key.per_pixel_lighting==lights,"environment shading follows the actual distant or point lighting program");
   CHECK(key.plasma_model==(lights==2) && last_optional==(lights==2),"only two-point receivers need slots");
   CHECK(translated_lighting==(lit?&program.lighting:&program.plasma_lighting),"environment uses authoritative verified lighting metadata");
#else
   CHECK(enhanced==stock && !key.modern_shadow,"GLES excludes environment shadows");
#endif
   environment_active=0;
   CHECK(draw_program_get(&program,FALSE,&key,0)==stock,"environment off restores exact cached stock program");
  }
  return 0;
 }
 if (!strcmp(argv[1], "gpu"))
 {
  initialize(&entry, FALSE); bind_model(&entry, 0);
  CHECK(!gpu_calls, "stock path makes no feature GPU calls, including uniform lookups");
  initialize(&entry, TRUE);
#ifndef HALO_ANDROID
  CHECK(looked_up==1 && gpu_calls==2, "enhanced initialization is lazy");
  bind_model(&entry, 2); CHECK(bound==1 && mask0==0 && mask1==1, "selected slots uploaded unchanged");
  base=gpu_calls; bind_model(&entry, 2);
  CHECK(bound==2 && gpu_calls==base+1, "same program keeps slots while rebinding current occlusion");
  bind_model(&entry, 1); CHECK(mask0==1 && mask1==0,"changed slots upload to the program");
  base=gpu_calls; bind_model(&entry, 0);
  CHECK(gpu_calls==base+1 && bound==3 && !mask0 && !mask1,"clearing slots restores native falloff without binding occlusion");
#else
  bind_model(&entry, 2);
  CHECK(!gpu_calls && !looked_up && !bound && !mask0 && !mask1, "Android excludes all optional GPU setup even with a selected mask");
#endif
  base=gpu_calls; bind_model(&entry, 0);
  CHECK(gpu_calls==base, "a second draw with empty slots needs no update");
  return 0;
 }
 if (!strcmp(argv[1], "combined"))
 {
#ifndef HALO_GLES
  prepare_array=prepare_spot_models=1;
  prepare_shadow_models(&program,key);
  CHECK(queued==1 && prepared_slots && attempted_shadow==5,"prepare one receiver for both falloffs");
  CHECK(draw_program_get(&program,FALSE,&key,0) && !key.modern_shadow,"empty slots retain stock lighting");
  shadow_mask=1;
  enhanced=draw_program_get(&program,FALSE,&key,0);
  CHECK(enhanced && key.modern_shadow==5 && key.plasma_model,"inactive slots use the prepared receiver");
  CHECK(enhanced->program==prepared_vertex && fragment_shader_get(&key)==prepared_fragment,
   "the first draw reuses both prepared stages");
  spot_active=1;
  CHECK(draw_program_get(&program,FALSE,&key,1)==enhanced && key.modern_shadow==5 && key.plasma_model,
   "active projectors retain plasma falloff");
  fail_combined=1;
  CHECK(draw_program_get(&program,FALSE,&key,0) && key.modern_shadow==3,
   "a rejected combined receiver keeps ordinary model shadows");
  base=shadow_attempts;
  spot_active=0;
  CHECK(draw_program_get(&program,FALSE,&key,1) && key.modern_shadow==3 && shadow_attempts==base+1,
   "the rejected variant is not tried again");
  program.modern_shadow_failed=program.plasma_shadow_failed=0;
  fail_combined=prepare_spot_models=0;
  CHECK(draw_program_get(&program,FALSE,&key,0) && key.modern_shadow==3,"no projectors prepared");
  spot_active=1;
  CHECK(draw_program_get(&program,FALSE,&key,0) && key.modern_shadow==5,"projectors enabled after load");
  fail_link=1;
  CHECK(draw_program_get(&program,FALSE,&key,0) && key.modern_shadow==5 && !key.plasma_model,
   "rejecting the extra samplers preserves native projector shadows");
  base=shadow_attempts;
  CHECK(draw_program_get(&program,FALSE,&key,0) && shadow_attempts==base+1 && !key.plasma_model,
   "the rejected slot program is not retried on each draw");
  CHECK(draw_program_get(&program,FALSE,&key,1) && !key.modern_shadow && !key.plasma_model,
   "a selected light never silently takes the native shadow program");
#else
  stock=draw_program_get(&program,FALSE,&key,0);
  spot_active=shadow_mask=1;
  enhanced=draw_program_get(&program,FALSE,&key,1);
  CHECK(stock && enhanced==stock && !key.modern_shadow && !key.plasma_model && !shadow_attempts,
   "GLES keeps the stock program when both projectors and model shadows are active");
#endif
  return 0;
 }
 if (!strcmp(argv[1], "shadows"))
 {
  shadow_mask=1; pp=0;
  enhanced=draw_program_get(&program,FALSE,&key,1);
#ifndef HALO_GLES
  CHECK(enhanced && key.modern_shadow==3 && key.per_pixel_lighting==2, "selected model shadows require pixel lighting");
  shadow_mask=0; shadow_stage=2;
  CHECK(draw_program_get(&program,FALSE,&key,1) && key.modern_shadow==2, "world attenuation receives selected shadows");
  shadow_stage=1; fail_shadow=1;
  CHECK(draw_program_get(&program,FALSE,&key,1) && !key.modern_shadow, "failed specular shadow falls back without losing draw");
  CHECK(!program.lighting_failed && !program.plasma_lighting_failed, "shadow failure cannot poison existing lighting");
  base=shadow_attempts;
  CHECK(draw_program_get(&program,FALSE,&key,1) && shadow_attempts==base, "failed shadow variant is not retried each draw");
  shadow_stage=0; pp=1;
  CHECK(draw_program_get(&program,FALSE,&key,1) && key.per_pixel_lighting==2 && key.plasma_model, "ordinary enhanced lighting survives shadow failure");
#else
  CHECK(enhanced && !key.modern_shadow && !shadow_attempts, "GLES excludes shadow variants");
#endif
  return 0;
 }
 if (!strcmp(argv[1], "failure"))
 {
  fail_link=1;
  enhanced=draw_program_get(&program,FALSE,&key,1);
  CHECK(enhanced, "per-vertex fallback remains available");
#ifndef HALO_ANDROID
  CHECK(program.plasma_lighting_failed && !program.lighting_failed && !key.per_pixel_lighting && !key.plasma_model,
   "enhanced link failure is isolated and clears the fragment key");
#endif
  stock=draw_program_get(&program,FALSE,&key,0);
  CHECK(stock && key.per_pixel_lighting==2 && !last_optional, "stock per-pixel path survives an enhanced failure");
  memset(&program,0,sizeof(program)); program.lighting.lights=2;
#ifndef HALO_ANDROID
  program.plasma_model=TRUE;
#endif
  fail_link=0; fail_compile=1;
  draw_program_get(&program,FALSE,&key,1); base=requests;
  draw_program_get(&program,FALSE,&key,1);
  CHECK(requests==base, "failed variants are not recompiled each draw");
  CHECK(draw_program_get(&program,FALSE,&key,0) && key.per_pixel_lighting==2, "enhanced compile failure leaves stock usable");
  return 0;
 }
 if (!strcmp(argv[1], "unmarked"))
 {
  program.lighting.lights=0;
  CHECK(draw_program_get(&program,FALSE,&key,1) && !key.plasma_model && !key.per_pixel_lighting,
   "unmarked shaders retain per-vertex lighting and a stock fragment");
#ifndef HALO_ANDROID
  CHECK(last_optional, "instruction-recognized lighting does not depend on per-pixel registration");
  program.plasma_model=FALSE;
#endif
  draw_program_get(&program,FALSE,&key,1);
  CHECK(!last_optional, "unrelated shaders stay stock even with a selected mask");
  return 0;
 }
 for (lit=0;lit<2;lit++) for (immediate=0;immediate<2;immediate++)
 {
  pp=lit; base=requests;
  stock=draw_program_get(&program,immediate,&key,0);
  CHECK(stock && !last_optional && !key.plasma_model && requests==base+1, "off requests only the stock variant");
  enhanced=draw_program_get(&program,immediate,&key,1);
#ifndef HALO_ANDROID
  CHECK(enhanced && enhanced!=stock && last_optional && requests==base+2, "on creates a distinct lazy variant");
#else
  CHECK(enhanced==stock && !last_optional && requests==base+1, "Android always reuses stock");
#endif
  base=requests;
  for(n=0;n<20;n++)
  {
   CHECK(draw_program_get(&program,immediate,&key,0)==stock && !key.plasma_model, "off restores the exact cached stock program");
   CHECK(draw_program_get(&program,immediate,&key,(n&1)?2:3)==enhanced, "slot changes reuse one enhanced variant");
  }
  CHECK(requests==base, "toggles do not recompile the shader variants");
 }
 return 0;
}
