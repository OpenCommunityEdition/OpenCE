#include "harness.h"
#include <stdarg.h>
#include <wchar.h>
/* Headhunter (port/linux/game/headhunter.c): the skulls a death drops, the
host's skulls on the ground, picked up by walking over them and delivered on
a hill, and the chat's lines. */
#define VALID_INDEX(index, count) ((index) >= 0 && (index) < (count))
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define PIN(value, low, high) ((value) < (low) ? (low) : (value) > (high) ? (high) : (value))
#define NUMBEROF(array) ((long)(sizeof(array) / sizeof((array)[0])))
#define csmemset memset
#define HALO_PORT_MAXIMUM_NETWORK_PLAYERS 4
#define TICKS_PER_SECOND 30
#define BALL 77

/* the world: players, units, objects, the game's clock and King's */
struct game_engine { void (*update)(void); void (*player_killed_player)(long, long, long, boolean); };
struct data_iterator { long index; long datum_index; };
enum { _object_dead_bit = 0 };
enum { _object_mask_weapon = 1 };
struct player_datum { long unit_index, dead_unit_index, team_index; boolean quit_out_of_game; wchar_t name[12]; };
struct unit_datum { struct { real_point3d bounding_sphere_center; long damage_flags; } object; };
struct object_datum { long definition_index; struct { real_point3d bounding_sphere_center; short owner_team_index; } object; };
struct object_placement_data { long definition_index; short owner_team_index; real_point3d position; real_vector3d translational_velocity; };
struct universal_variant { long score_to_win; };
struct game_variant { struct universal_variant universal_variant; };

static struct player_datum players[HALO_PORT_MAXIMUM_NETWORK_PLAYERS];
static struct unit_datum units[HALO_PORT_MAXIMUM_NETWORK_PLAYERS];
static struct object_datum objects[128];
static boolean object_live[128];
static long objects_deleted;
static long game_time;
static long ball_definition = BALL;
static boolean on_hill[HALO_PORT_MAXIMUM_NETWORK_PLAYERS];
static long team_score[HALO_PORT_MAXIMUM_NETWORK_PLAYERS];
static boolean teams;
static boolean game_ended;
static struct game_variant variant;
static char said[8][64];
static int said_count;

/* (a player's index is their slot, a unit's 100 past it) */
static struct player_datum *player_get(long index){return &players[index];}
static struct unit_datum *unit_try_and_get(long index)
{return index>=100&&index<100+HALO_PORT_MAXIMUM_NETWORK_PLAYERS?&units[index-100]:NULL;}
static void *object_try_and_get(long index){return VALID_INDEX(index,128)&&object_live[index]?&objects[index]:NULL;}
static void *object_try_and_get_and_verify_type(long index,long mask){(void)mask;return object_try_and_get(index);}
static void object_delete(long index){object_live[index]=FALSE;objects_deleted++;}
static long get_ball_definition_index(void){return ball_definition;}
static void object_placement_data_new(struct object_placement_data *data,long definition_index,long owner)
{(void)owner;memset(data,0,sizeof(*data));data->definition_index=definition_index;data->owner_team_index=NONE;}
static long object_new(struct object_placement_data *data)
{
 for(long index=0;index<128;index++)
  if(!object_live[index])
  {
   object_live[index]=TRUE;objects[index].definition_index=data->definition_index;
   objects[index].object.bounding_sphere_center=data->position;
   objects[index].object.owner_team_index=data->owner_team_index;return index;
  }
 return NONE;
}
static real real_local_random_range(real low,real high){return (low+high)/2;}
static real distance_squared3d(real_point3d const *a,real_point3d const *b)
{real x=a->x-b->x,y=a->y-b->y,z=a->z-b->z;return x*x+y*y+z*z;}
static long game_time_get(void){return game_time;}
static char player_name_character_ascii(wchar_t character){return character<128?(char)character:'?';}
static boolean game_engine_king_player_on_hill(long player_index){return on_hill[player_index];}
static boolean distributed_client;
static boolean hunting=TRUE;
static boolean network_game_distributed_client(void){return distributed_client;}
static boolean headhunter_enabled(void){return hunting;}
/* the players in the game, by slot: their datum indices (NONE: none) */
static long player_ids[HALO_PORT_MAXIMUM_NETWORK_PLAYERS];
static void *player_data=players;
static void data_iterator_new(struct data_iterator *iterator,void *data){(void)data;iterator->index=-1;}
static void *data_iterator_next(struct data_iterator *iterator)
{
 while(++iterator->index<HALO_PORT_MAXIMUM_NETWORK_PLAYERS)
  if(player_ids[iterator->index]!=NONE){iterator->datum_index=player_ids[iterator->index];return &players[iterator->index];}
 return NULL;
}
/* King's own handler: it takes the dead player off the hill */
static int king_kills;
static void king_player_killed_player(long killing,long object,long dead,boolean friendly_fire)
{(void)killing;(void)object;(void)friendly_fire;king_kills++;on_hill[dead]=FALSE;}
static long game_engine_king_add_score(long player_index,long score)
{return team_score[players[player_index].team_index]+=score;}
static struct game_variant *game_engine_get_variant(void){return &variant;}
static boolean game_engine_has_teams(void){return teams;}
static boolean game_engine_can_score(void){return !game_ended;}
static void game_engine_end_game(void){game_ended=TRUE;}
static void platform_log(char const *format,...){(void)format;}
static void network_chat_host_say(char const *text)
{if(said_count<8)snprintf(said[said_count++],sizeof(said[0]),"%s",text);}
/* the lines said to one player alone, and to whom */
static char told[8][64];
static long told_player[8];
static int told_count;
static void network_chat_host_say_to_player(long player_index,char const *text)
{if(told_count<8){told_player[told_count]=player_index;snprintf(told[told_count++],sizeof(told[0]),"%s",text);}}
#include "under_test.inc"

static void world(void)
{
 memset(players,0,sizeof(players));memset(units,0,sizeof(units));
 memset(object_live,0,sizeof(object_live));memset(team_score,0,sizeof(team_score));memset(on_hill,0,sizeof(on_hill));
 for(int index=0;index<HALO_PORT_MAXIMUM_NETWORK_PLAYERS;index++)
 {
  players[index].unit_index=100+index;players[index].dead_unit_index=NONE;players[index].team_index=index;
  swprintf(players[index].name,12,L"Player%d",index);
 }
 wcscpy(players[0].name,L"Guven");
 for(int index=0;index<HEADHUNTER_MAXIMUM_SKULLS;index++) headhunter_forget_skull(&headhunter.skulls[index]);
 memset(headhunter.carrier,0xFF,sizeof(headhunter.carrier));memset(headhunter.carried,0,sizeof(headhunter.carried));
 memset(headhunter.carried_tell_tick,0xFF,sizeof(headhunter.carried_tell_tick));
 for(int index=0;index<HALO_PORT_MAXIMUM_NETWORK_PLAYERS;index++) player_ids[index]=index;
 memset(headhunter.carried_shown,0,sizeof(headhunter.carried_shown));
 headhunter.king.player_killed_player=king_player_killed_player;king_kills=0;distributed_client=FALSE;hunting=TRUE;
 objects_deleted=0;game_time=1000;ball_definition=BALL;teams=FALSE;game_ended=FALSE;said_count=0;told_count=0;
 variant.universal_variant.score_to_win=25;
}

static long skulls_on_the_ground(long *value)
{
 long count=0;
 *value=0;
 for(int index=0;index<HEADHUNTER_MAXIMUM_SKULLS;index++)
  if(headhunter.skulls[index].object_index!=NONE&&object_live[headhunter.skulls[index].object_index])
  {count++;*value+=headhunter.skulls[index].value;}
 return count;
}

/* a skull on the ground at a place, worth so many */
static long skull_at(real x,long value,long expiry)
{
 struct headhunter_skull *skull=headhunter_skull_slot();
 struct object_placement_data placement;
 object_placement_data_new(&placement,BALL,NONE);placement.position.x=x;
 skull->object_index=object_new(&placement);skull->value=value;skull->expiry_tick=expiry;
 return skull->object_index;
}

int main(int argc,char **argv)
{
 const char *case_name=argc>1?argv[1]:"";
 char text[64];
 long value;
 CASE("drop_counts") {
  CHECK(headhunter_skulls_dropped(0,TRUE)==1,"an enemy's kill drops the player's own skull");
  CHECK(headhunter_skulls_dropped(4,TRUE)==5,"and those carried");
  CHECK(headhunter_skulls_dropped(-3,TRUE)==1,"never fewer than one");
  CHECK(headhunter_skulls_dropped(4,FALSE)==4&&headhunter_skulls_dropped(0,FALSE)==0,
   "a death of no enemy's: only those carried");
  CHECK(headhunter_drop_objects(1)==1&&headhunter_drop_objects(25)==HEADHUNTER_MAXIMUM_DROP_OBJECTS&&
   headhunter_drop_objects(0)==0,"an object a skull, up to the most");
  for(long skulls=1;skulls<=40;skulls++)
  {
   short count=headhunter_drop_objects(skulls);
   long sum=0,low=1000,high=0;
   for(short object=0;object<count;object++)
   {
    long each=headhunter_drop_object_value(skulls,count,object);
    sum+=each;low=MIN(low,each);high=MAX(high,each);
   }
   CHECK(sum==skulls&&high-low<=1&&low>=1,"%ld skulls shared among %d objects",skulls,count);
  }
  CHECK(headhunter_drop_object_value(5,0,0)==0&&headhunter_drop_object_value(5,3,3)==0,"none out of range");
 } else CASE("skullamanjaro") {
  CHECK(!headhunter_skullamanjaro(9),"nine is not");
  CHECK(headhunter_skullamanjaro(10)&&headhunter_skullamanjaro(15),"ten or more at once is");
 } else CASE("texts") {
  headhunter_carried_text(1,text,sizeof(text));
  CHECK(!strcmp(text,"You have 1 skull"),"%s",text);
  headhunter_carried_text(3,text,sizeof(text));
  CHECK(!strcmp(text,"You have 3 skulls"),"%s",text);
  headhunter_delivery_text("Guven",4,NONE,12,25,text,sizeof(text));
  CHECK(!strcmp(text,"Guven scored 4 skulls (12/25)"),"%s",text);
  headhunter_delivery_text("Guven",1,1,7,0,text,sizeof(text));
  CHECK(!strcmp(text,"Guven scored 1 skull for Blue (7)"),"%s",text);
  headhunter_delivery_text("Guven",2,0,9,50,text,sizeof(text));
  CHECK(!strcmp(text,"Guven scored 2 skulls for Red (9/50)"),"%s",text);
  headhunter_skullamanjaro_text("Guven",12,text,sizeof(text));
  CHECK(!strcmp(text,"Guven earned a Skullamanjaro! (12 at once)"),"%s",text);
  headhunter_delivery_text("WWWWWWWWWWW",999,1,999,999,text,sizeof(text));
  CHECK(strlen(text)<64,"the longest fits a chat line");
 } else CASE("own_skull") {
  CHECK(headhunter_own_skull(1,2,FALSE),"an enemy's kill");
  CHECK(!headhunter_own_skull(2,2,FALSE),"a suicide");
  CHECK(!headhunter_own_skull(NONE,2,FALSE),"the guardians, a fall, a team change");
  CHECK(!headhunter_own_skull(1,2,TRUE),"a teammate's kill");
 } else CASE("drop") {
  world();
  units[0].object.bounding_sphere_center.x=5;
  *headhunter_carried(0)=3;
  headhunter_drop_skulls(0,TRUE);
  CHECK(skulls_on_the_ground(&value)==4&&value==4,"carried and their own: %ld worth %ld",skulls_on_the_ground(&value),value);
  CHECK(*headhunter_carried(0)==0,"carried no more");
  CHECK(objects[headhunter.skulls[0].object_index].object.bounding_sphere_center.x==5,"where they fell");
  CHECK(headhunter.skulls[0].expiry_tick==game_time+HEADHUNTER_SKULL_TICKS,"for a while");
  /* (a client refuses a ball of no team: an Oddball team's, 0 to 15) */
  for(int index=0;index<4;index++)
   CHECK(VALID_INDEX(objects[headhunter.skulls[index].object_index].object.owner_team_index,16),"of a team: %d",
    objects[headhunter.skulls[index].object_index].object.owner_team_index);
  world();
  *headhunter_carried(1)=24;
  headhunter_drop_skulls(1,TRUE);
  CHECK(skulls_on_the_ground(&value)==HEADHUNTER_MAXIMUM_DROP_OBJECTS&&value==25,"many shared: %ld",value);
  world();
  players[2].dead_unit_index=players[2].unit_index;players[2].unit_index=NONE;
  headhunter_drop_skulls(2,TRUE);
  CHECK(skulls_on_the_ground(&value)==1,"from the dead unit once player_died has it");
  world();
  *headhunter_carried(3)=2;
  headhunter_drop_skulls(3,FALSE);
  CHECK(skulls_on_the_ground(&value)==2&&value==2&&*headhunter_carried(3)==0,"no own skull: those carried, %ld",value);
  world();
  headhunter_drop_skulls(3,FALSE);
  CHECK(skulls_on_the_ground(&value)==0,"none carried and no own skull: none");
  world();
  ball_definition=NONE;*headhunter_carried(0)=6;
  headhunter_drop_skulls(0,TRUE);
  CHECK(skulls_on_the_ground(&value)==0&&*headhunter_carried(0)==0,"a map with no ball drops none, carried gone");
 } else CASE("table_full") {
  world();
  for(int index=0;index<HEADHUNTER_MAXIMUM_SKULLS;index++)
   skull_at(100,1,index==7?500:2000+index);
  CHECK(skulls_on_the_ground(&value)==HEADHUNTER_MAXIMUM_SKULLS,"full");
  headhunter_drop_skulls(0,TRUE);
  /* (the fake world gives the new skull the oldest's object index) */
  CHECK(objects_deleted==1&&headhunter.skulls[7].expiry_tick==game_time+HEADHUNTER_SKULL_TICKS,
   "the oldest goes for a new one");
  CHECK(skulls_on_the_ground(&value)==HEADHUNTER_MAXIMUM_SKULLS,"still full");
 } else CASE("pick_up") {
  world();
  long near=skull_at(0.5f,2,5000);
  long far=skull_at(0.7f,1,5000);
  headhunter_pick_up_skulls(0);
  CHECK(*headhunter_carried(0)==2,"the skull walked over, its worth: %ld",*headhunter_carried(0));
  CHECK(!object_live[near]&&object_live[far],"gone from the ground, the far one not");
  CHECK(headhunter.carried_tell_tick[0]==game_time+HEADHUNTER_CARRIED_TELL_TICKS,"told soon");
  CHECK(headhunter.skulls[0].object_index==NONE,"its slot free");
  world();
  skull_at(0,1,5000);
  units[0].object.damage_flags=FLAG(_object_dead_bit);
  headhunter_pick_up_skulls(0);
  CHECK(*headhunter_carried(0)==0,"the dead pick up none");
  units[0].object.damage_flags=0;players[0].quit_out_of_game=TRUE;
  headhunter_pick_up_skulls(0);
  CHECK(*headhunter_carried(0)==0,"nor one who quit");
 } else CASE("deliver") {
  world();
  *headhunter_carried(0)=10;
  headhunter_deliver_skulls(0);
  CHECK(*headhunter_carried(0)==10&&!said_count&&!team_score[0],"off the hill, none delivered");
  on_hill[0]=TRUE;
  headhunter_deliver_skulls(0);
  CHECK(*headhunter_carried(0)==0&&team_score[0]==10*HEADHUNTER_SKULL_SCORE,"each a second of King's score");
  CHECK(said_count==2&&!strcmp(said[0],"Guven scored 10 skulls (10/25)")&&
   !strcmp(said[1],"Guven earned a Skullamanjaro! (10 at once)"),"%d: %s / %s",said_count,said[0],said[1]);
  CHECK(!game_ended,"short of the score to win");
  said_count=0;*headhunter_carried(0)=9;
  headhunter_deliver_skulls(0);
  CHECK(said_count==1&&!strcmp(said[0],"Guven scored 9 skulls (19/25)"),"no Skullamanjaro for nine: %s",said[0]);
  said_count=0;*headhunter_carried(0)=6;
  headhunter_deliver_skulls(0);
  CHECK(game_ended,"the score to win ends the game");
  world();
  teams=TRUE;players[1].team_index=1;on_hill[1]=TRUE;variant.universal_variant.score_to_win=0;
  *headhunter_carried(1)=1;
  headhunter_deliver_skulls(1);
  CHECK(said_count==1&&!strcmp(said[0],"Player1 scored 1 skull for Blue (1)"),"%s",said[0]);
  *headhunter_carried(1)=999;
  headhunter_deliver_skulls(1);
  CHECK(!game_ended,"no score to win, no end");
 } else CASE("last_delivery") {
  world();
  on_hill[0]=on_hill[1]=TRUE;
  team_score[0]=team_score[1]=24*HEADHUNTER_SKULL_SCORE;
  *headhunter_carried(0)=1;
  *headhunter_carried(1)=3;
  headhunter_update();
  CHECK(game_ended&&team_score[0]==25*HEADHUNTER_SKULL_SCORE,"the first delivery won");
  CHECK(team_score[1]==24*HEADHUNTER_SKULL_SCORE&&said_count==1,"the next player scored after game over");
  headhunter_player_killed_player(0,NONE,1,FALSE);
  CHECK(team_score[1]==24*HEADHUNTER_SKULL_SCORE&&said_count==1,"a death on the hill changed the winner");
 } else CASE("tell") {
  world();
  skull_at(0,3,5000);
  headhunter_pick_up_skulls(0);
  headhunter_tell_carried(0);
  CHECK(!said_count&&!told_count,"not while still picking up");
  game_time+=HEADHUNTER_CARRIED_TELL_TICKS;
  headhunter_tell_carried(0);
  CHECK(told_count==1&&told_player[0]==0&&!strcmp(told[0],"You have 3 skulls"),"%d: %s",told_count,told[0]);
  CHECK(!said_count,"to them alone, not to everyone: %s",said[0]);
  game_time+=HEADHUNTER_CARRIED_TELL_TICKS;
  headhunter_tell_carried(0);
  CHECK(told_count==1,"told once");
 } else CASE("new_player") {
  world();
  *headhunter_carried(0)=5;
  CHECK(*headhunter_carried(0x10000)==0,"another player in the slot carries none of theirs");
  CHECK(*headhunter_carried(0)==0,"nor do they, once it is another's");
  CHECK(headhunter_carried(HALO_PORT_MAXIMUM_NETWORK_PLAYERS)==NULL,"no slot, no skulls");
 } else CASE("killed_on_hill") {
  world();
  *headhunter_carried(0)=3;on_hill[0]=TRUE;
  headhunter_player_killed_player(1,NONE,0,FALSE);
  CHECK(king_kills==1,"King's handler too");
  CHECK(skulls_on_the_ground(&value)==0,"killed on a hill: no skulls dropped, %ld",skulls_on_the_ground(&value));
  CHECK(team_score[0]==3*HEADHUNTER_SKULL_SCORE&&*headhunter_carried(0)==0,"those carried delivered: %ld",team_score[0]);
  world();
  *headhunter_carried(0)=2;
  headhunter_player_killed_player(1,NONE,0,FALSE);
  CHECK(skulls_on_the_ground(&value)==3&&value==3&&!team_score[0],"off the hill: carried and their own, %ld",value);
  world();
  distributed_client=TRUE;on_hill[0]=TRUE;*headhunter_carried(0)=2;
  headhunter_player_killed_player(1,NONE,0,FALSE);
  CHECK(skulls_on_the_ground(&value)==0&&!team_score[0]&&king_kills==1,"a client: King's handler alone");
 } else CASE("carried_shown") {
  byte counts[HALO_PORT_MAXIMUM_NETWORK_PLAYERS];
  world();
  *headhunter_carried(0)=4;*headhunter_carried(2)=300;*headhunter_carried(1)=7;
  player_ids[1]=0x10001;player_ids[3]=NONE;
  memset(counts,0xEE,sizeof(counts));
  headhunter_write_carried(counts,NUMBEROF(counts));
  CHECK(counts[0]==4,"the host sends what each carries: %d",counts[0]);
  CHECK(counts[2]==255,"at most 255: %d",counts[2]);
  CHECK(counts[1]==0,"none of the slot's player before: %d",counts[1]);
  CHECK(counts[3]==0,"none for a slot of no player: %d",counts[3]);
  CHECK(headhunter_player_skulls(2)==300,"the host knows its own: %ld",headhunter_player_skulls(2));
  world();
  distributed_client=TRUE;
  headhunter_read_carried(counts,NUMBEROF(counts));
  CHECK(headhunter_player_skulls(0)==4&&headhunter_player_skulls(2)==255&&headhunter_player_skulls(1)==0,
   "a client the host's: %ld %ld",headhunter_player_skulls(0),headhunter_player_skulls(2));
  CHECK(!headhunter_player_skulls(NONE)&&!headhunter_player_skulls(HALO_PORT_MAXIMUM_NETWORK_PLAYERS),"no player, none");
  headhunter_read_carried(counts,1);
  CHECK(headhunter_player_skulls(0)==4&&!headhunter_player_skulls(2),"a short state: the rest none");
  hunting=FALSE;
  CHECK(!headhunter_player_skulls(0),"none out of Headhunter");
 } else CASE("names") {
  wchar_t name[12+1+8];
  wcscpy(name,L"Guven");headhunter_name_with_skulls(4,name,NUMBEROF(name));
  CHECK(!wcscmp(name,L"Guven (4)"),"%ls",name);
  wcscpy(name,L"Storm");headhunter_name_with_skulls(0,name,NUMBEROF(name));
  CHECK(!wcscmp(name,L"Storm"),"none carried: the name alone, %ls",name);
  wcscpy(name,L"LongestName");headhunter_name_with_skulls(255,name,NUMBEROF(name));
  CHECK(!wcscmp(name,L"LongestName (255)"),"a long name has room: %ls",name);
  wcscpy(name,L"Guven");headhunter_name_with_skulls(12,name,7);
  CHECK(wcslen(name)==6,"cut short, never past the end: %ls",name);
 } else return 2;
 return 0;
}
