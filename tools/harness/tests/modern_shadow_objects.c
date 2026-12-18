#include "harness.h"
#define MAX(a,b) ((a) > (b) ? (a) : (b))
#define _object_invisible_bit 0
#define _object_mask_all 255
#define _object_mask_vehicle 2
#define _object_mask_unit FLAG(_object_type_biped)
#define _object_transparency_self_occludes_bit 1
enum { _object_type_biped, _object_type_weapon, MAXIMUM_WEAPONS_PER_UNIT=4 };
#define MAXIMUM_OBJECTS_PER_MAP 8
#define NUMBER_OF_OUTGOING_OBJECT_FUNCTIONS 4
#define MODERN_SHADOW_WORLD 1
#define MODERN_SHADOW_BOTH 3
typedef struct {float v[12];} real_matrix4x3;
struct object_datum {
 int definition_index;
 struct {unsigned flags;float bounding_sphere_radius;real_point3d bounding_sphere_center;
  struct {unsigned long size;} node_matrices;unsigned char region_permutations[2];
  int forced_shader_permutation_index,parent_object_index,type;} object;
} objects[8];
struct object_iterator {int index;};
struct object_definition {struct {unsigned flags;struct {int index;} model;} object;} definitions[8];
struct model {struct {int count;} nodes;} models[8];
static real_matrix4x3 poses[8];
static float fade[8];
static int submitted[8],views_used[8];
static int vehicle[8],biped[8];
static struct unit_datum {struct {int type;} object; struct {int parent_seat_index,current_weapon_index; float active_camouflage;} unit;} units[8];
#define unit_get(index) (&units[index])
static long inventory[8][MAXIMUM_WEAPONS_PER_UNIT];
static long unit_inventory_get_weapon(long owner,short slot) {return inventory[owner][slot];}
static struct object_datum *object_try_and_get(long i) {return i>=0 && i<8 ? &objects[i] : NULL;}
static struct unit_datum *unit_try_and_get(long i) {return i>=0 && i<8 && biped[i] ? &units[i] : NULL;}
static void *object_try_and_get_and_verify_type(long i,int mask) {
 CHECK(mask==_object_mask_vehicle,"only vehicle owners extend the exception");
 return object_try_and_get(i) && vehicle[i] ? &objects[i] : NULL;
}
static void object_iterator_new(struct object_iterator *i,int mask,int flags) {
 CHECK(mask==_object_mask_all,"all object classes participate");i->index=-1;
}
static struct object_datum *object_iterator_next(struct object_iterator *i) {
 return ++i->index<8 ? &objects[i->index] : NULL;
}
static float distance_squared3d(real_point3d const *a,real_point3d const *b) {
 float d=a->x-b->x;return d*d;
}
static struct object_definition *object_definition_get(int i) {return &definitions[i];}
static struct model *model_definition_get(int i) {return &models[i];}
static real_matrix4x3 *object_get_node_matrices(int i) {return &poses[i];}
static void object_function_values_for_render(int i,float *values) {values[0]=(float)i;}
static int clipping_spot;
static int model_caster(const struct model *m,real_matrix4x3 *pose,unsigned char *regions,int permutation,float *values,int views, long flashlight_object, unsigned long team_flags,float camouflage) {
 int i=(int)(m-models);
 CHECK(pose==&poses[i] && regions==objects[i].object.region_permutations && values[0]==i,
       "each object uses its own current pose, regions and render functions");
 CHECK(flashlight_object==(clipping_spot ? i : NONE),"only the beam follows the visible object detail");
 fade[i]=camouflage;submitted[i]++;views_used[i]=views;return 1;
}
static int spot_sphere_visible(real_point3d const *center,float radius) {
 return center->x+radius>=0;
}
static void object_get_render_bounding_sphere(long i,real_point3d *center,float *radius) {
 *center=objects[i].object.bounding_sphere_center; *radius=objects[i].object.bounding_sphere_radius;
}
static void render_interpolation_object_point(long i,real_point3d *center) {(void)i;(void)center;}
#define model_flag_team_flags(definition,object) 0
#include "under_test.inc"
int main(int argc,char **argv) {
 real_point3d origin={0,0,0};long owners[2]={0,1};int i;
 for(i=0;i<8;i++) {
  objects[i].definition_index=i;definitions[i].object.model.index=i;
  objects[i].object.node_matrices.size=sizeof(real_matrix4x3);models[i].nodes.count=1;
  objects[i].object.parent_object_index=NONE;
 }
 objects[1].object.type=objects[3].object.type=_object_type_weapon;
 objects[1].object.parent_object_index=0; /* Player's held weapon. */
 objects[3].object.parent_object_index=2; /* NPC's held weapon. */
 objects[5].object.flags=FLAG(_object_invisible_bit);
 definitions[6].object.model.index=NONE;
 objects[7].object.bounding_sphere_center.x=10;
 CHECK(object_casters(&origin,2,owners,NONE,NONE,NONE),"player, NPC and dropped models collected");
 CHECK(submitted[0] && submitted[1] && views_used[0]==1 && views_used[1]==1,
       "local body and any held weapon cast into world while excluded from first-person map");
 CHECK(submitted[2] && submitted[3] && submitted[4] && views_used[2]==3 && views_used[3]==3 && views_used[4]==3,
       "NPC, its held weapon and a dropped weapon cast into both receiver maps");
 CHECK(!submitted[5] && !submitted[6] && !submitted[7],"hidden, non-model and distant objects do not cast");
 for(i=0;i<=2;i+=2) {
  int other=i==0 ? 2 : 0;
  memset(submitted,0,sizeof(submitted));
  CHECK(object_casters(&origin,2,owners,NONE,i,i+1),"equipped glow collects other casters");
  CHECK(!submitted[i] && !submitted[i+1] && submitted[other] && submitted[other+1] && submitted[4],
        "only the emitting gun and its current wielder are omitted");
 }
 memset(submitted,0,sizeof(submitted));
 CHECK(object_casters(&origin,2,owners,NONE,NONE,3) && submitted[0] && submitted[1] && submitted[2] && !submitted[3] && submitted[4],
       "NPC rifle counter keeps its holder, nearby player, player's weapon and dropped weapon casting");
 owners[0]=owners[1]=NONE;memset(submitted,0,sizeof(submitted));
 CHECK(object_casters(&origin,2,owners,NONE,NONE,NONE) && views_used[0]==3 && views_used[1]==3,
       "third-person and remote player weapons retain full coverage");
 memset(submitted,0,sizeof(submitted));
 CHECK(object_casters(&origin,2,owners,2,NONE,NONE),"owner-specific map collects remaining casters");
 CHECK(!submitted[2] && submitted[3] && submitted[0] && submitted[1] && submitted[4],"ordinary owner exemption");
 biped[2]=1;objects[3].object.type=objects[4].object.type=_object_type_weapon;
 memset(submitted,0,sizeof(submitted));
 inventory[2][0]=3;
 clipping_spot=1;
 CHECK(flashlight_object_casters(&origin,2,2) && !submitted[2] && submitted[0] && !submitted[3] && submitted[1] && submitted[4],
       "beam omits its wearer and equipped gun, retaining another biped, its gun and a dropped object");
 memset(submitted,0,sizeof(submitted));
 CHECK(flashlight_object_casters(&origin,2,3) && !submitted[2] && !submitted[3] && submitted[0] && submitted[4],
       "a weapon-mounted beam resolves its current wearer");
 memset(submitted,0,sizeof(submitted));
 CHECK(flashlight_object_casters(&origin,2,4) && submitted[0] && submitted[2] && submitted[4],
       "an unheld light does not exempt a previous wearer or dropped weapon");
 clipping_spot=0;
 inventory[2][0]=3;inventory[2][1]=4;objects[4].object.parent_object_index=2;
 memset(submitted,0,sizeof(submitted));
 CHECK(object_casters(&origin,2,owners,2,NONE,NONE) && !submitted[2] && !submitted[3] && submitted[1] && submitted[4],
       "shield exempts its bearer and equipped gun, retaining another biped's gun and a holstered gun");
 CHECK(unshadowed_object(2,3) && !unshadowed_object(NONE,3),"only its own shield exempts the weapon receiver");
 units[2].unit.current_weapon_index=1;
 CHECK(!unshadowed_object(2,3) && unshadowed_object(2,4),"exemption follows a weapon switch");
 objects[4].object.parent_object_index=NONE;
 CHECK(!unshadowed_object(2,4),"a dropped weapon casts even before the inventory slot clears");
 memset(submitted,0,sizeof(submitted));
 CHECK(flashlight_object_casters(&origin,2,2) && submitted[3] && submitted[4],"beam retains a dropped gun with a stale inventory slot");
 units[2].unit.current_weapon_index=NONE;
 CHECK(!unshadowed_object(2,3),"unarmed Jackal does not exempt stored weapons");
 biped[2]=0;
 memset(submitted,0,sizeof(submitted));
 CHECK(object_casters(&origin,2,owners,0x10002,NONE,NONE) && submitted[2],"recycled datum cannot exclude a new owner");
 memset(submitted,0,sizeof(submitted));
 CHECK(object_casters(&origin,2,owners,NONE,NONE,NONE) && submitted[2],"external light still receives owner geometry");
 memset(submitted,0,sizeof(submitted));
 CHECK(object_casters(&origin,2,owners,NONE,2,NONE) && !submitted[2] && submitted[0] && submitted[3],
       "turret map omits only its collision chassis, retaining other objects");
 memset(submitted,0,sizeof(submitted));
 CHECK(object_casters(&origin,2,owners,NONE,NONE,NONE) && submitted[2],"external light restores rendered chassis");
 vehicle[2]=1;biped[0]=1;units[0].unit.parent_seat_index=0;
 objects[0].object.parent_object_index=2;
 memset(submitted,0,sizeof(submitted));
 CHECK(object_casters(&origin,2,owners,NONE,1,0) && !submitted[0] && !submitted[1] &&
       submitted[2] && submitted[3] && submitted[4],
       "a rider's plasma light keeps the vehicle and nearby objects casting");
 memset(submitted,0,sizeof(submitted));
 CHECK(object_casters(&origin,2,owners,NONE,3,4) && submitted[0] && submitted[1] && submitted[2],
       "another shooter's plasma light keeps the rider, their weapon and chassis casting");
 memset(submitted,0,sizeof(submitted));
 CHECK(object_casters(&origin,2,owners,NONE,2,3) && !submitted[2] && !submitted[3] && submitted[0] && submitted[1] && submitted[4],
       "a grenade attached to the vehicle keeps its rider, held weapon and nearby object casting");
 memset(submitted,0,sizeof(submitted));
 CHECK(object_casters(&origin,2,owners,2,NONE,NONE),"occupied vehicle collection completes");
 CHECK(!submitted[0] && !submitted[1] && !submitted[2] && submitted[3] && submitted[4],
       "own engine light exempts seated rider and held gear but not arbitrary attachments or nearby items");
 CHECK(unshadowed_object(2,0) && unshadowed_object(2,1),"same exception is available to body and gear receivers");
 CHECK(!unshadowed_object(NONE,0) && !unshadowed_object(0x10002,1),"external and recycled light owners retain rider shadows");
 units[0].unit.active_camouflage=.5f;
 CHECK(object_casters(&origin,2,owners,NONE,NONE,NONE) && fade[0]==.5f && fade[1]==.5f && !fade[2],
       "partial camouflage reaches the rider and weapon only");
 units[0].unit.active_camouflage=1;
 memset(submitted,0,sizeof(submitted));
 CHECK(object_casters(&origin,2,owners,NONE,NONE,NONE) && !submitted[0] && !submitted[1] &&
       submitted[2] && submitted[3] && submitted[4],"camouflaged rider and weapon leave the vehicle and nearby objects casting");
 definitions[1].object.flags=FLAG(_object_transparency_self_occludes_bit);
 CHECK(object_casters(&origin,2,owners,NONE,NONE,NONE) && submitted[1],"self-occluding modifier replaces inherited camouflage");
 definitions[1].object.flags=0;submitted[1]=0;
 objects[1].object.parent_object_index=NONE;
 CHECK(object_casters(&origin,2,owners,NONE,NONE,NONE) && submitted[1],"dropped weapon casts immediately");
 objects[1].object.parent_object_index=0;
 units[0].unit.active_camouflage=0;
 vehicle[2]=0;
 CHECK(!unshadowed_object(2,0) && !unshadowed_object(2,1),"non-vehicle exceptions stay exact-owner only");
 vehicle[2]=1;units[0].unit.parent_seat_index=NONE;
 CHECK(!unshadowed_object(2,1),"unseated child is not a passenger");
 units[0].unit.parent_seat_index=0;objects[0].object.parent_object_index=NONE;
 CHECK(!unshadowed_object(2,0) && !unshadowed_object(2,1),"dismount immediately restores rider and gear shadows");
 objects[0].object.parent_object_index=1;
 CHECK(!unshadowed_object(2,0),"malformed parent cycle terminates without excluding an unrelated object");
 objects[0].object.parent_object_index=NONE;
 objects[3].object.node_matrices.size=0;
 CHECK(!object_casters(&origin,2,owners,NONE,NONE,NONE),"invalid held pose falls back rather than generating malformed silhouettes");
 return 0;
}
