#include "harness.h"
#include <math.h>
#include <float.h>
#define REAL_MAX FLT_MAX
#include <string.h>
#define MAX(a,b) ((a)>(b)?(a):(b))
#define MIN(a,b) ((a)<(b)?(a):(b))
#define NUMBEROF(a) (sizeof(a)/sizeof((a)[0]))
#define PIN(a,b,c) MIN(MAX(a,b),c)
enum { _object_type_biped=0, _object_type_vehicle=1, _object_type_weapon=2, _object_type_scenery=6,
 _object_mask_vehicle=2, _object_mask_equipment=8, _object_mask_biped=1, _object_mask_weapon=4, _object_mask_scenery=64,
 _object_invisible_bit=0, _object_shield_depleted_bit=2,
 MAXIMUM_REGIONS_PER_OBJECT=8, MAXIMUM_WEAPONS_PER_UNIT=4 };
enum { _object_mask_all=0xffff, _model_detail_rules_outside=0, _model_geometry_part_stripped_bit=0 };
typedef union { struct { real red,green,blue; }; real n[3]; } real_rgb_color;
struct shader_radiosity_properties { real power; real_rgb_color color_of_emitted_light; };
typedef struct { real scale; real_vector3d forward,left,up; real_point3d position; } real_matrix4x3;
struct object_marker { real_matrix4x3 matrix; };
struct object_datum { long definition_index; struct {
 long flags,damage_flags,regions_destroyed_flags,parent_object_index;
 short type; struct { int size; } node_matrices;
 real body_vitality,maximum_body_vitality,shield_vitality,recent_shield_damage;
 real outgoing_function_values[4]; unsigned char region_permutations[8]; real_rgb_color outgoing_change_colors[4];
 } object; };
struct unit_datum { struct { long flags; short type; } object; struct { short current_weapon_index; long player_index; } unit; };
struct block { int count; void *address; };
struct model_region { char name[32]; struct block permutations; };
struct model_region_permutation { short geometry_indices[5]; };
struct model_geometry { struct block parts; };
struct model_geometry_part { short shader_index, flags, centroid_primary_node_index; struct block triangle_buffer; real_point3d centroid; };
struct model_node { real_matrix4x3 runtime_default_inverse_matrix; };
struct model_shader_reference { struct { long group_tag,index; } shader; };
struct model { struct block regions, geometries, shaders, nodes; };
struct object_definition { struct { struct { long index; } model; } object; };
static struct object_datum objects[10];
static struct unit_datum parent;
static struct model_region_permutation permutations[3]={{{0}},{{0,0,0,0,1}},{{0}}};
static struct model_region fake_region={"shield",{3,permutations}};
static struct model_geometry_part parts[2]={{.triangle_buffer={1}},{.shader_index=1,.triangle_buffer={1}}};
static struct model_geometry geometries[]={{{1,parts}},{{1,parts+1}}};
static struct model_shader_reference shaders[]={{{'sotr',1}},{{'soso',2}}};
static struct model_node model_node;
static struct model model={{1,&fake_region},{2,geometries},{2,shaders},{1,&model_node}};
static struct object_definition definition;
#define TAG_BLOCK_GET_ELEMENT(b,i,t) ((t *)(b)->address+(i))
#define VALID_INDEX(i,n) ((unsigned)(i)<(unsigned)(n))
static int model_detail_geometry_index(const struct model *m,const struct model_region_permutation *p,int lod,int rule) { return p->geometry_indices[lod]; }
static real_matrix4x3 pose;
static real_matrix4x3 *object_get_node_matrices(long index) { return &pose; }
static void matrix4x3_multiply(const real_matrix4x3 *a,const real_matrix4x3 *b,real_matrix4x3 *m)
{ *m=*a; m->position.x+=b->position.x; }
static void matrix4x3_transform_point(const real_matrix4x3 *m,const real_point3d *a,real_point3d *p)
{ *p=*a; p->x+=m->position.x; }
static int expanded_on, fixture_on, modern_on, host_allows=1;
static int lighting_fixture_shadows_enabled(void) { return fixture_on; }
static int modern_shadows_enabled(void) { return modern_on; }
static int game_engine_allow_dynamic_lighting(void) { return host_allows; }
static unsigned long tag_get_group_tag(long i) { return i==1 ? 'sotr' : 'soso'; }
static const char *names[10];
static real now,marker_x=1,marker_scale=1;
static int marker_rotate;
static struct { short local_player_index; } render;
static int shoulder;
enum { _director_perspective_third_person = 1 };
static int director_get_perspective(short player) { return player==0 && shoulder; }
static int count=1,shield_on=1,fuel_on,stationary_on,allocs,deletes,disconnects,missing,fail,marker_missing;
static long inventory=0;
static int ammo_on,needler_on,first_person,ambient_mode,ambient_count=1,stream_live=1;
static real stream_x=10;
static const char *last_marker;
static void *global_d3d_device;
enum { D3DRS_PSRGBOUTPUTS7=7 };
static int screen_draw_calls;
static unsigned long screen_output;
static void IDirect3DDevice8_SetRenderState(void *device,int state,unsigned long output)
{ CHECK(state==D3DRS_PSRGBOUTPUTS7,"only display RGB output is touched");screen_output=output;screen_draw_calls++; }
#define weapon_datum object_datum
static struct { int active,connected; real radius; real_rgb_color color; real_point3d position; } storage[64];
static real_vector3d forward={1,0,0};
static const real_vector3d *global_forward3d=&forward;
struct observer_result { real_point3d position; };
static struct observer_result camera;
struct object_iterator { long index; };
static void object_iterator_new(struct object_iterator *it,int mask,int flags) { it->index=-1; }
static void *object_iterator_next(struct object_iterator *it) { return ++it->index<count?&objects[it->index]:NULL; }
static struct object_datum *object_try_and_get(long i) { return i>=0&&i<count?&objects[i]:NULL; }
static struct object_datum *weapon_try_and_get(long i) { return object_try_and_get(i); }
static struct unit_datum *unit_try_and_get(long i) { return i==42?&parent:NULL; }
static long unit_inventory_get_weapon(long i,short slot) { return inventory; }
static struct object_definition *object_definition_get(long i) { return &definition; }
static struct model *model_definition_get(long i) { return &model; }
static const char *tag_get_name(long i) { return names[i]; }
static int object_get_marker_by_name(long i,const char *name,struct object_marker *m,int count)
{ last_marker=name;memset(m,0,sizeof(*m));m->matrix.scale=marker_scale;m->matrix.forward.i=1;m->matrix.up.k=!marker_rotate;m->matrix.up.j=marker_rotate;m->matrix.position.x=marker_x;return !marker_missing; }
struct player_datum { short local_player_index; };
static struct player_datum player;
static struct { int visible; } first_weapon;
static struct object_datum *weapon_get(long i) { return &objects[i]; }
static struct unit_datum *unit_get(long i) { CHECK(i==42,"only held weapons query first-person state");return &parent; }
static struct player_datum *player_get(long i) { CHECK(i==0,"valid player identity");return &player; }
#define first_person_weapon_get(i) (first_weapon.visible=first_person, &first_weapon)
static int first_person_weapon_get_marker_by_name(long i,const char *n,struct object_marker *m,int count)
{ memset(m,0,sizeof(*m));m->matrix.position.x=5;m->matrix.forward.j=1;m->matrix.up.k=1;return !marker_missing; }
static short local_player_get_next(short i) { return i==NONE?0:NONE; }
static const struct observer_result *observer_get_camera(short i) { return &camera; }
static real distance3d(const real_point3d *a,const real_point3d *b) { return (real)fabs(a->x-b->x); }
static long game_time_get(void) { return (long)(now*30); }
real render_interpolation_game_time_sec(long ticks) { return now; }
int lighting_config_boolean(const char *name)
{
 if (!strcmp(name,"display.emissive_shader_shadows")) return expanded_on;
 if (!strcmp(name,"display.jackal_shield_lighting")) return shield_on;
 if (!strcmp(name,"display.fuel_rod_lighting")) return fuel_on;
 if (!strcmp(name,"display.covenant_shield_lighting")) return stationary_on;
 if (!strcmp(name,"display.ammo_counter_lighting")) return ammo_on;
 if (!strcmp(name,"display.needler_lighting")) return needler_on;
 if (!strcmp(name,"display.vehicle_lighting")) return ambient_mode==1;
 if (!strcmp(name,"display.plasma_lighting")) return ambient_mode==2;
 return 0;
}
long light_port_glow_definition_get(void) { return missing?NONE:99; }
static long light_new_unattached(long d,long o,short n,const real_point3d *p,const real_vector3d *v,real scale)
{ if(fail)return NONE;storage[allocs].active=storage[allocs].connected=1;return 100+allocs++; }
boolean light_port_glow_set(long l,long o,const real_rgb_color *c,real r)
{ int i=l-100;if(i<0||i>=allocs||!storage[i].active)return FALSE;storage[i].color=*c;storage[i].radius=r;return TRUE; }
boolean light_port_glow_move(long l,const real_point3d *p)
{ storage[l-100].position=*p;storage[l-100].connected=1;return TRUE; }
static void light_delete(long l) { storage[l-100].active=0;deletes++; }
static void light_disconnect_from_map(long l)
{ CHECK(storage[l-100].connected,"double disconnect");storage[l-100].connected=0;disconnects++; }
void plasma_occlusion_submit(long l,long r) {}
struct shader { struct { struct shader_radiosity_properties radiosity; } base; };
struct pixel_shader_definition { unsigned long rgb_outputs[8]; };
static struct shader screen_shader, needle_shader, core_shader, crystal_shader, other_shader;
static int screen_present=1;
static long tag_loaded(long group,const char *name) { if (screen_present && group=='sotr') return 97; if (screen_present && group=='schi') return 96; if (screen_present && group=='soso' && !strcmp(name,"weapons\\needler\\shaders\\needler dull")) return 98; return screen_present&&group=='soso'&&!strcmp(name,"weapons\\assault rifle\\fp\\shaders\\display")?99:NONE; }
static struct shader *shader_definition_get(long i) { return i==97?&core_shader:i==96?&crystal_shader:i==98?&needle_shader:&screen_shader; }
void authored_emitter_lighting_forget(void) {}
struct emitter_sample;
int ambient_emitter_lighting_enabled(void) { return ambient_mode!=0; }
unsigned long ambient_emitter_lighting_begin(void) { return ambient_mode==1?_object_mask_vehicle:ambient_mode==2&&stream_live?_object_mask_biped:0; }
void ambient_emitter_lighting_forget(void) {}
int ambient_emitter_lighting_sample(long i,int c,struct emitter_sample *s);
#include "under_test.inc"
int ambient_emitter_lighting_sample(long i,int c,struct emitter_sample *s)
{
 if(!ambient_mode||i>=ambient_count||(ambient_mode==2&&(!stream_live||c)))return 0;
 s->kind=ambient_mode==1?EMITTER_VEHICLE:EMITTER_FLAME;
 s->owner_unshadowed=ambient_mode==1;
 s->radius=2;s->strength=.8f;s->color.red=1;s->color.green=.4f;s->color.blue=.1f;
 memset(&s->position,0,sizeof(s->position));s->position.x=ambient_mode==1?(real)(1+c*3):stream_x;
 return 1;
}
static void frame(real dt) { now+=dt;object_emitter_lighting_update(); }
int main(int argc,char **argv)
{
 struct plasma_shadow_source shadow;int i,old;real slow,fast;struct emitter_sample sample;
 real_rgb_color screen={.green=.2f,.blue=.35f};
 if(!strcmp(argv[1],"radiosity"))
 {
  struct shader_radiosity_properties *r=&screen_shader.base.radiosity;
  real_rgb_color low,high;
  r->color_of_emitted_light.green=.5f;
  CHECK(!shader_emission(r,&low),"zero power disables a luminous material");
  r->power=NAN;CHECK(!shader_emission(r,&low),"invalid power rejected");
  r->power=10;CHECK(shader_emission(r,&low),"authored material emits");
  r->power=20;CHECK(shader_emission(r,&high)&&high.green==2*low.green,"power scales radiance");
  shield_on=0;fixture_on=modern_on=1;objects[0].object.node_matrices.size=sizeof(pose);
  pose.position.x=3;parts[0].centroid.x=2;
  frame(.1f);frame(.1f);CHECK(!allocs,"original fixture setting adds no model shader lights");
  expanded_on=1;
  frame(.1f);frame(.1f);
  CHECK(allocs==1&&storage[0].position.x==5&&storage[0].color.green>0,"posed emitting part owns a dynamic light");
  CHECK(object_emitter_lighting_shadow_owner(100,&shadow)==NONE&&shadow.exclude_emitter&&shadow.emitter_object==0,"source remains a receiver");
  CHECK(object_emitter_lighting_occlusion_ignore(100)==0,"source cannot occlude its own light");
  objects[0].object.regions_destroyed_flags=1;frame(.1f);CHECK(!storage[0].active,"destroyed region releases the light");
  objects[0].object.regions_destroyed_flags=0;host_allows=0;frame(.1f);frame(.1f);CHECK(allocs==1,"host policy blocks model lights");
  host_allows=1;modern_on=0;frame(.1f);frame(.1f);CHECK(allocs==1,"classic uses stock model lighting");
  modern_on=1;object_emitter_lighting_forget();r->power=0;frame(.1f);frame(.1f);CHECK(allocs==1,"map transition forgets material cache");
  return 0;
 }
 if(!strcmp(argv[1],"camera"))
 {
  real_point3d position;real_vector3d direction;
  objects[0].object.parent_object_index=42;objects[0].object.node_matrices.size=sizeof(real_matrix4x3);
  names[0]="weapons\\assault rifle\\assault rifle";ammo_on=1;first_person=1;shoulder=1;
  CHECK(ammo_counter_lighting_position(0,&position,&direction)==1&&fabs(position.x-.82f)<.00001f,"shoulder AR uses world display and world gain");
  shoulder=0;CHECK(ammo_counter_lighting_position(0,&position,&direction)==2&&position.x==5,"first-person AR keeps viewmodel placement and gain");
  shoulder=1;marker_missing=1;CHECK(!ammo_counter_lighting_position(0,&position,&direction),"missing world display rejected");marker_missing=0;
  names[0]="weapons\\needler\\needler";needler_on=1;
  CHECK(needler_lighting_position(0,&position,&direction)&&position.x==1,"shoulder Needler uses world needles");
  shoulder=0;CHECK(needler_lighting_position(0,&position,&direction)&&position.x==5,"first-person Needler restored");
  parent.unit.player_index=NONE;
  CHECK(needler_lighting_position(0,&position,&direction)&&position.x==1,"NPC never uses local viewmodel despite available pose");
  parent.unit.player_index=0;player.local_player_index=NONE;
  CHECK(needler_lighting_position(0,&position,&direction)&&position.x==1,"remote player never uses local viewmodel");
  player.local_player_index=1;
  CHECK(needler_lighting_position(0,&position,&direction)&&position.x==1,"other local view never borrows current viewmodel");
  player.local_player_index=0;first_person=0;
  CHECK(needler_lighting_position(0,&position,&direction)&&position.x==1,"hidden first-person pose falls back to world");
  objects[0].object.parent_object_index=NONE;CHECK(!needler_lighting_position(0,&position,&direction),"dropped weapon does not retain holder pose");
  return 0;
 }
 ammo_counter_lighting_screen(&screen_shader,&screen);
 CHECK(screen.blue==.35f,"disabled screen untouched");
 ammo_on=1;ammo_counter_lighting_screen(&other_shader,&screen);
 CHECK(screen.blue==.35f,"unrelated shaders untouched");
 ammo_counter_lighting_screen(&screen_shader,&screen);
 CHECK(screen.blue==1&&screen.green==1&&screen.red==.45f,"both models share the stronger masked screen emission");
 ammo_counter_lighting_draw_begin(&other_shader,0xC00);ammo_counter_lighting_draw_end();
 CHECK(screen_draw_calls==0,"unrelated materials never change draw state");
 ammo_counter_lighting_draw_begin(&screen_shader,0xC00);
 CHECK(screen_draw_calls==1&&screen_output==0x10C00,"display RGB doubled before fog");
 ammo_counter_lighting_draw_end();ammo_counter_lighting_draw_end();
 CHECK(screen_draw_calls==2&&screen_output==0xC00,"exact output restored once before next material");
 ammo_counter_lighting_draw_begin(&screen_shader,0x18C00);ammo_counter_lighting_draw_end();
 CHECK(screen_draw_calls==2,"custom biased output is preserved");
 ammo_on=0;ammo_counter_lighting_draw_begin(&screen_shader,0xC00);ammo_counter_lighting_draw_end();
 CHECK(screen_draw_calls==2,"disabled screen does not touch render state");ammo_on=1;
 ammo_counter_lighting_forget();screen_present=0;screen.blue=.35f;
 ammo_counter_lighting_screen(&screen_shader,&screen);
 CHECK(screen.blue==.35f,"missing screen after map switch stays stock");
 ammo_counter_lighting_forget();screen_present=1;ammo_on=0;
 for(i=0;i<10;i++) {
  objects[i].definition_index=i;names[i]="characters\\jackal\\jackal";
  objects[i].object.node_matrices.size=sizeof(real_matrix4x3);
  objects[i].object.parent_object_index=NONE;objects[i].object.maximum_body_vitality=1;
  objects[i].object.body_vitality=objects[i].object.shield_vitality=1;
  objects[i].object.outgoing_change_colors[2].blue=1;
 }
 CHECK(emitter_sample(0,0,&sample)&&sample.kind==0&&sample.owner_unshadowed&&sample.radius==3.6f&&sample.color.green>=.42f,"minor shield profile");
 names[0]="custom\\shield bearer";objects[0].object.region_permutations[0]=2;
 CHECK(emitter_sample(0,0,&sample)&&sample.strength>0,"visible alternate shield permutation on a renamed biped");
 objects[0].object.region_permutations[0]=1;
 CHECK(!emitter_sample(0,0,&sample),"arm and marker without shield material emit no light");
 objects[0].object.region_permutations[0]=0;

 CHECK(fabs(sample.position.z-.06f)<.00001f&&fabs(sample.position.x-marker_x-.08f)<.00001f,"shield source clears the hub while retaining its radius");
 marker_rotate=1;marker_scale=2;
 CHECK(emitter_sample(0,0,&sample)&&fabs(sample.position.y-.12f)<.00001f&&fabs(sample.position.x-marker_x-.16f)<.00001f&&sample.position.z==0,
       "shield source follows the rotated and scaled marker, not world up");

 marker_rotate=0;marker_scale=1;
 names[0]="characters\\jackal\\jackal major";objects[0].object.outgoing_change_colors[2].red=1;
 CHECK(emitter_sample(0,0,&sample)&&sample.color.red==1,"major uses authored colour");
 objects[0].object.outgoing_change_colors[2].blue=.10f;
 objects[0].object.outgoing_change_colors[2].green=.68f;
 CHECK(emitter_sample(0,0,&sample)&&sample.radius==3.6f&&sample.color.green==.78f&&sample.color.blue==.24f,"gold shares broader brighter spill");
 objects[0].object.outgoing_change_colors[2].blue=1;
 objects[0].object.outgoing_change_colors[2].green=0;
 objects[0].object.outgoing_function_values[0]=1;
 CHECK(emitter_sample(0,0,&sample)&&sample.color.red==1&&sample.color.blue==0&&sample.color.green==0,"shield light follows full shader hit flash");
 objects[0].object.outgoing_function_values[0]=.5f;
 CHECK(emitter_sample(0,0,&sample)&&sample.color.blue==.5f,"shield flash blends with the evaluated shader value");
 objects[0].object.outgoing_function_values[0]=0;
 objects[0].object.body_vitality=0;
 CHECK(emitter_sample(0,0,&sample)&&sample.strength==0,"dead Jackal has no shield illumination");
 objects[0].object.body_vitality=1;
 marker_x=24;CHECK(emitter_sample(0,0,&sample)&&sample.strength>0&&sample.strength<0.4f,"distance boundary fades before admission cutoff");
 marker_x=26;CHECK(emitter_sample(0,0,&sample)&&sample.strength==0,"distant emitter stays stock");marker_x=1;
 objects[0].object.type=_object_type_scenery;names[0]="scenery\\c_field_generator\\c_field_generator";
 CHECK(!emitter_sample(0,0,&sample),"stationary setting independent");stationary_on=1;
 objects[0].object.maximum_body_vitality=objects[0].object.body_vitality=0;
 CHECK(emitter_sample(0,0,&sample)&&sample.strength>0&&sample.kind==2,"indestructible shield base eligible");
 objects[0].object.outgoing_function_values[0]=1;
 CHECK(emitter_sample(0,0,&sample)&&sample.color.red==1&&sample.color.blue==0,"stationary flash matches shader too");
 objects[0].object.outgoing_function_values[0]=0;
 objects[0].object.region_permutations[0]=1;
 CHECK(emitter_sample(0,0,&sample)&&sample.strength==0,"shield-off permutation overrides marker");
 objects[0].object.region_permutations[0]=0;
 objects[0].object.type=_object_type_weapon;names[0]="weapons\\fuel rod gun\\fuel rod";
 CHECK(!emitter_sample(0,0,&sample),"fuel setting independent");fuel_on=1;
 CHECK(emitter_sample(0,0,&sample)&&sample.kind==1,"dropped rods remain luminous");

 objects[0].object.parent_object_index=42;inventory=1;
 CHECK(!emitter_sample(0,0,&sample),"holstered weapon rejected");inventory=0;
 CHECK(emitter_sample(0,0,&sample),"held current weapon eligible");
 frame(.1f);frame(.1f);
 CHECK(object_emitter_lighting_shadow_owner(emitters[0].light,&shadow)==42 && shadow.emitter_object==0,"rod light exempts its current holder");
 objects[0].object.parent_object_index=NONE;
 CHECK(object_emitter_lighting_shadow_owner(emitters[0].light,&shadow)==NONE,"dropping the weapon clears the exemption");
 object_emitter_lighting_forget();
 names[0]="weapons\\fuel rod gun\\hunter fuel rod";
 CHECK(!emitter_sample(0,0,&sample),"no phantom rods on model-less Hunter gun");
 names[0]="characters\\hunter\\hunter";objects[0].object.type=_object_type_biped;objects[0].object.parent_object_index=NONE;
 fake_region.name[0]='x';
 CHECK(emitter_sample(0,0,&sample)&&sample.kind==1&&sample.color.green==1,"Hunter rods share fuel-rod setting and profile");
 frame(.1f);frame(.1f);
 CHECK(object_emitter_lighting_shadow_owner(emitters[0].light,&shadow)==0,"forearm light exempts its Hunter");
 object_emitter_lighting_forget();
 CHECK(!strcmp(last_marker,"rodflare")&&sample.position.x==marker_x,"Hunter source follows the forearm rod marker");
 marker_missing=1;CHECK(!emitter_sample(0,0,&sample),"missing Hunter rods do not invent a light");marker_missing=0;
 fuel_on=0;CHECK(!emitter_sample(0,0,&sample),"Hunter glow off with existing fuel-rod switch");fuel_on=1;
 names[0]="characters\\jackal\\jackal";objects[0].object.type=0;objects[0].object.parent_object_index=NONE;
 fake_region.name[0]='s';
 objects[0].object.maximum_body_vitality=objects[0].object.body_vitality=1;
 object_emitter_lighting_update();
 for(i=0;i<6;i++)frame(1.0f/30);
 slow=emitters[0].strength;old=disconnects;object_emitter_lighting_frame_end();
 CHECK(disconnects==old+1&&storage[allocs-1].color.blue==0,"dark and disconnected between simulation ticks");
 object_emitter_lighting_forget();now=0;object_emitter_lighting_update();
 frame(1.0f/120);CHECK(emitters[0].strength>0,"fade advances between simulation ticks");
 for(i=1;i<24;i++)frame(1.0f/120);
 fast=emitters[0].strength;CHECK(fabs(slow-fast)<0.0001,"frame-rate independent easing");
 old=allocs;frame(0);CHECK(allocs==old&&emitters[0].strength==fast,"split views do not advance fade");
 marker_x=2;frame(1.0f/120);CHECK(fabs(storage[allocs-1].position.x-2.08f)<.00001f,"rendered marker follows light");
 CHECK(object_emitter_lighting_shadow_owner(emitters[0].light,&shadow)==0,"live shield light excludes its own Jackal");
 CHECK(object_emitter_lighting_shadow_owner(NONE,&shadow)==NONE,"invalid light cannot name an owner");
 shield_on=0;CHECK(object_emitter_lighting_shadow_owner(emitters[0].light,&shadow)==NONE,"disabled Jackal light loses exception");shield_on=1;
 object_emitter_lighting_frame_end();
 CHECK(object_emitter_lighting_shadow_owner(emitters[0].light,&shadow)==NONE,"frame end disconnects owner exception");frame(0);
 object_emitter_lighting_submitted(emitters[0].light,3);
 CHECK(object_emitter_lighting_selected(3),"submitted emitter selects soft path without projectile setting");

 CHECK(object_emitter_lighting_radius(emitters[0].light,.1f)==3.6f,"bounds cover full light");
 objects[0].object.shield_vitality=0;frame(1.0f/120);
 CHECK(emitters[0].strength>0&&emitters[0].strength<fast,"collapse fades instead of popping");
 for(i=0;i<120;i++)frame(1.0f/120);
 CHECK(!emitters[0].active,"collapsed light released");
 objects[0].object.shield_vitality=1;frame(.01f);frame(.01f);
 CHECK(emitters[0].strength>0&&emitters[0].strength<0.2f,"recovered shield eases back in");
 now=-1;old=deletes;object_emitter_lighting_update();CHECK(deletes==old+1,"clock rollback discards old light");
 objects[0].object.shield_vitality=1;count=10;object_emitter_lighting_update();frame(.1f);
 old=allocs;frame(.1f);CHECK(allocs==old,"stable bounded identities");
 for(i=0,old=0;i<8;i++)old+=emitters[i].active;CHECK(old==8,"eight-light cap");
 shield_on=0;object_emitter_lighting_frame_end();
 for(i=0;i<8;i++)CHECK(!emitters[i].active,"disable releases all owned lights");
 shield_on=1;count=1;marker_missing=1;old=allocs;frame(.1f);CHECK(allocs==old,"missing marker remains stock");
 marker_missing=0;missing=1;frame(.1f);frame(.1f);CHECK(allocs==old,"missing template remains stock");
 missing=0;fail=1;frame(.1f);frame(.1f);CHECK(allocs==old,"allocation failure remains stock");
 fail=0;frame(.1f);frame(.1f);count=0;old=deletes;frame(.1f);CHECK(deletes==old+1,"deletion releases owned light");
 object_emitter_lighting_forget();CHECK(!object_emitter_lighting_selected(3),"map forget clears identities");
 shield_on=fuel_on=stationary_on=0;count=1;old=allocs;frame(.1f);
 CHECK(allocs==old,"all options off allocate nothing");
 stationary_on=1;objects[0].object.type=_object_type_scenery;names[0]="scenery\\c_field_generator\\c_field_generator";
 frame(.01f);frame(.01f);
 CHECK(object_emitter_lighting_shadow_owner(emitters[0].light,&shadow)==NONE,"stationary shield is not exempted from modern shadows");
 CHECK(object_emitter_lighting_occlusion_ignore(emitters[0].light)==0,"stationary shield cannot occlude itself");
 CHECK(object_emitter_lighting_occlusion_ignore(NONE)==NONE,"unowned light has no occlusion exclusion");
 stationary_on=0;CHECK(object_emitter_lighting_occlusion_ignore(emitters[0].light)==NONE,"disabled source has no exclusion");
 objects[0].object.type=_object_type_weapon;names[0]="weapons\\assault rifle\\assault rifle";
 objects[0].object.parent_object_index=42;inventory=0;marker_x=1;
 CHECK(!emitter_sample(0,0,&sample),"ammo setting independent and off");ammo_on=1;
 CHECK(emitter_sample(0,0,&sample)&&sample.kind==3&&sample.radius>.9f&&sample.strength==.65f,"third person counter strength unchanged");
 CHECK(fabs(sample.position.x-.82f)<.0001&&fabs(sample.position.z-.027744f)<.0001,"third person counter offset");
 first_person=1;
 CHECK(emitter_sample(0,0,&sample)&&sample.position.x==5&&fabs(sample.position.y+.18f)<.0001,"first person follows rotated rendered marker");
 CHECK(fabs(sample.position.z-.025f)<.0001,"first person has separate offset");
 CHECK(fabs(sample.strength*sample.view_gain-1.35f)<.0001,"first person counter has brighter spill");
 CHECK(sample.direction.i==0&&fabs(sample.direction.j+.8f)<.0001&&fabs(sample.direction.k-.6f)<.0001,"screen direction rotates with rendered weapon");
 inventory=1;CHECK(!emitter_sample(0,0,&sample),"holstered counter rejected");inventory=0;
 objects[0].object.parent_object_index=NONE;CHECK(!emitter_sample(0,0,&sample),"dropped counter is off");
 objects[0].object.parent_object_index=42;marker_missing=1;CHECK(!emitter_sample(0,0,&sample),"missing counter marker stays stock");marker_missing=0;
 first_person=1;frame(.01f);frame(.1f);
 parent.unit.player_index=NONE;
 CHECK(object_emitter_lighting_shadow_owner(emitters[0].light,&shadow)==NONE && shadow.exclude_emitter &&
       shadow.emitter_object==0 && shadow.excluded_wielder==NONE,"the NPC holding the rifle casts in its display glow");
 parent.unit.player_index=0;
 CHECK(object_emitter_lighting_shadow_owner(emitters[0].light,&shadow)==NONE && shadow.exclude_emitter &&
       shadow.excluded_wielder==42,"only the player holding the rifle is excluded, in any view");
 slow=storage[emitters[0].light-100].color.blue;
 first_person=0;frame(0);
 CHECK(fabs(storage[emitters[0].light-100].color.blue-slow*.65f/1.35f)<.0001,"first person boost does not leak into another view");
 first_person=1;frame(0);
 CHECK(fabs(storage[emitters[0].light-100].color.blue-slow)<.0001,"view order does not change first person brightness");
 first_person=0;ammo_on=0;old=deletes;frame(.01f);
 CHECK(deletes>old,"counter disable releases owned light");
 needler_on=1;names[0]="weapons\\needler\\needler";
 CHECK(emitter_sample(0,0,&sample)&&sample.kind==4,"held Needler admitted independently of AR");
 CHECK(sample.position.x==marker_x&&sample.direction.k==1,"world needle marker and up axis");
 first_person=1;
 CHECK(emitter_sample(0,0,&sample)&&sample.position.x==5&&sample.position.y==0,"first person needle marker follows rendered pose");
 CHECK(sample.direction.k==1,"needle spill follows model up");
 inventory=1;CHECK(!emitter_sample(0,0,&sample),"holstered Needler rejected");inventory=0;
 objects[0].object.parent_object_index=NONE;CHECK(!emitter_sample(0,0,&sample),"dropped Needler rejected");
 objects[0].object.parent_object_index=42;marker_missing=1;CHECK(!emitter_sample(0,0,&sample),"missing needle marker stays stock");marker_missing=0;
 screen.red=screen.green=screen.blue=0;
 needler_lighting_material(&other_shader,&screen);CHECK(screen.red==0,"other materials unchanged");
 needler_lighting_material(&needle_shader,&screen);CHECK(screen.red==1&&screen.blue==.85f,"needle mask emits pink");
 frame(.01f);frame(.1f);object_emitter_lighting_submitted(emitters[0].light,7);
 CHECK(object_emitter_lighting_shadow_owner(emitters[0].light,&shadow)==NONE &&
       shadow.emitter_object==0 && shadow.excluded_wielder==42,"needle glow excludes only its casting pair and keeps receivers");
 CHECK(object_emitter_lighting_shadow_owner(NONE,&shadow)==NONE && shadow.excluded_wielder==NONE,
       "another light does not inherit the needle wielder");
 { float axis[3],origin[3],radius;CHECK(object_emitter_lighting_cone(7,axis,origin,&radius)==2,"Needler uses broad exposed profile"); }
 { struct pixel_shader_definition pixel={{0xC00,0xC00}};
 needler_lighting_transparent(&core_shader,&pixel,1);CHECK(pixel.rgb_outputs[0]==0x10C00,"FP crystal RGB boosted");
 needler_lighting_transparent(&crystal_shader,&pixel,2);CHECK(pixel.rgb_outputs[1]==0x10C00,"world crystal RGB boosted");
 pixel.rgb_outputs[0]=0x18C00;needler_lighting_transparent(&core_shader,&pixel,1);CHECK(pixel.rgb_outputs[0]==0x18C00,"custom biased stage preserved");
 pixel.rgb_outputs[0]=0xC00;needler_lighting_transparent(&core_shader,&pixel,0);needler_lighting_transparent(&core_shader,&pixel,9);CHECK(pixel.rgb_outputs[0]==0xC00,"stage bounds checked");
 pixel.rgb_outputs[0]=0xC00;needler_lighting_transparent(&other_shader,&pixel,1);CHECK(pixel.rgb_outputs[0]==0xC00,"unrelated transparent shader preserved");
 needler_on=0;needler_lighting_transparent(&core_shader,&pixel,1);CHECK(pixel.rgb_outputs[0]==0xC00,"disabled transparent material stock");needler_on=1;
 }
 needler_on=0;old=deletes;frame(.01f);CHECK(deletes>old,"Needler disable releases light");
 screen.red=0;needler_lighting_material(&needle_shader,&screen);CHECK(screen.red==0,"disabled needle material stock");
 needler_on=1;screen_present=0;object_emitter_lighting_forget();
 needler_lighting_material(&needle_shader,&screen);CHECK(screen.red==0,"map change invalidates needle material cache");
 needler_on=0;ambient_mode=1;count=1;objects[0].object.type=_object_type_vehicle;
 objects[0].object.parent_object_index=NONE;names[0]="fixture vehicle";frame(.01f);frame(.1f);
 CHECK(emitters[0].active&&emitters[1].active&&emitters[0].light!=emitters[1].light,"two components retain distinct bounded identities");
 CHECK(object_emitter_lighting_shadow_owner(emitters[0].light,&shadow)==0 && object_emitter_lighting_shadow_owner(emitters[1].light,&shadow)==0,"both Ghost components identify their same owner");
 CHECK(storage[emitters[0].light-100].position.x==1&&storage[emitters[1].light-100].position.x==4,"component positions do not overwrite one another");
 CHECK(object_emitter_lighting_vehicle_occlusion(emitters[0].light)&&object_emitter_lighting_vehicle_occlusion(emitters[1].light),"both components request chassis blocking");
 ambient_mode=0;object_emitter_lighting_frame_end();CHECK(!emitters[0].active&&!emitters[1].active,"vehicle disable releases both components");
 ambient_mode=2;objects[0].object.type=_object_type_biped;frame(.01f);frame(.1f);
 stream_x=20;frame(.05f);slow=emitters[0].position.x;
 CHECK(slow>10&&slow<20,"flame centroid eases between tick positions");
 frame(0);CHECK(emitters[0].position.x==slow,"repeated view does not advance centroid");
 stream_live=0;old=deletes;frame(.01f);CHECK(!emitters[0].active&&deletes>old,"empty owner mask still releases expired stream light");
 ambient_mode=1;ambient_count=count=4;
 for(i=0;i<4;i++) { objects[i].object.type=_object_type_vehicle;names[i]="fixture vehicle"; }
 frame(.01f);frame(.1f);
 for(i=0,old=0;i<8;i++)old+=emitters[i].active;CHECK(old==8,"ambient sources can fill the shared budget");
 count=5;ammo_on=1;inventory=4;objects[4].object.type=_object_type_weapon;
 objects[4].object.parent_object_index=42;names[4]="weapons\\assault rifle\\assault rifle";
 frame(.01f);frame(.1f);
 for(i=0,old=0;i<8;i++)old+=emitters[i].active&&emitters[i].kind==3&&emitters[i].object==4;
 CHECK(old==1,"ambient saturation must not starve an existing held-weapon light");
 old=allocs;frame(.1f);CHECK(allocs==old,"priority admission does not churn stable lights");
 for(i=0,old=0;i<8;i++)old+=emitters[i].active;CHECK(old==8,"priority retains the original allocation budget");
 return 0;
}
