/*
HEADHUNTER_NAV_POINTS.C (test)

The three goals here have nav indices 10 to 12. Check which goals the
engine asks the HUD to draw, which may use a crown and which have an
edge arrow. Scripted nav points keep their own settings.
*/

#include "harness.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define NUMBEROF(array) ((long)(sizeof(array) / sizeof((array)[0])))
#define MULTIPLAYER_MAXIMUM_PLAYERS 16

struct player_datum { long unit_index; short team_index; };
struct universal_variant { long goal_radar; };

#include "world.inc"

static int engine_present = 1;
static void *game_engine = &engine_present;
static struct { struct universal_variant universal_variant; } global_variant;
static struct netgame_goal global_goal[MAX(32, MULTIPLAYER_MAXIMUM_PLAYERS)];
static struct player_datum players[4];
/* the nav points drawn: their nav index, and whether only in view */
static short drawn_nav_index[8];
static boolean drawn_in_view_only[8];
static int drawn_count;
static char const *fallback[8];
enum { _game_mode_none, _game_mode_headhunter };
static short mode;
static short game_modes_mode(void) { return mode; }

static long local_player_get_player_index(short local_player_index){return local_player_index;}
static struct player_datum *player_get(long player_index){return &players[player_index];}
static void unit_get_head_position(long unit_index,real_point3d *position)
{(void)unit_index;memset(position,0,sizeof(*position));}
static boolean goal_matches_player(struct player_datum *player,long player_index,long goal_index)
{(void)player;(void)player_index;return global_goal[goal_index].in_use;}
static short hud_get_nav_point_render_type(short local_player_index,real_point3d const *head,
 real_point3d const *position,long reference_object_index)
{(void)local_player_index;(void)head;(void)position;(void)reference_object_index;return _waypoint_on_screen;}
static void hud_render_nav_point(
	short local_player_index,
	real_point3d const *position,
	short nav_index,
	short waypoint_type,
	boolean in_view_only,
	char const *fallback_name)
{
	if (drawn_count < 8)
	{
		drawn_nav_index[drawn_count] = nav_index;
		drawn_in_view_only[drawn_count] = in_view_only;
		fallback[drawn_count] = fallback_name;
	}
	drawn_count++;
}

#include "under_test.inc"

static void world(long goal_radar)
{
 int goal;

 memset(global_goal,0,sizeof(global_goal));
 memset(players,0,sizeof(players));
 players[0].unit_index=100;
 for(goal=0;goal<3;goal++)
 {
  global_goal[goal].in_use=TRUE;
  global_goal[goal].nav_index=(short)(10+goal);
 }
 global_variant.universal_variant.goal_radar=goal_radar;
 drawn_count=0;
 mode=_game_mode_none;
}

int main(int argc,char **argv)
{
 const char *case_name=argc>1?argv[1]:"";
 int index;

 CASE("in_view") {
  world(_radar_nav_point_in_view);
  mode=_game_mode_headhunter;
  game_engine_render_nav_points(0);
  CHECK(drawn_count==3,"every hill's: %d",drawn_count);
  for(index=0;index<3;index++)
   CHECK(drawn_nav_index[index]==10+index&&drawn_in_view_only[index],"hill %d only in view",index);
  CHECK(fallback[0] && !strcmp(fallback[0],"crown_blue"),"missing crown fallback");
  custom_render_nav_point(0,&global_goal[0].position,10,_waypoint_on_screen);
  CHECK(drawn_count==4 && !drawn_in_view_only[3] && !fallback[3],"scripted marker inherited goal settings");
 } else CASE("nav_point") {
  world(_radar_nav_point);
  game_engine_render_nav_points(0);
  CHECK(drawn_count==3,"every goal's: %d",drawn_count);
  CHECK(!fallback[0],"ordinary goals acquired the crown");
  for(index=0;index<3;index++)
   CHECK(drawn_nav_index[index]==10+index&&!drawn_in_view_only[index],"goal %d also off the screen",index);
 } else CASE("no_nav_points") {
  world(_radar_none);
  game_engine_render_nav_points(0);
  CHECK(drawn_count==0,"a gametype of no nav points draws none: %d",drawn_count);
  world(_radar_motion_tracker);
  game_engine_render_nav_points(0);
  CHECK(drawn_count==0,"nor one of the motion tracker: %d",drawn_count);
 } else CASE("drawn") {
  CHECK(nav_point_drawn(_waypoint_on_screen,FALSE) && nav_point_drawn(_waypoint_occluded,FALSE) &&
   nav_point_drawn(_waypoint_off_screen,FALSE),"normal markers include edge arrows");
  CHECK(nav_point_drawn(_waypoint_on_screen,TRUE) && nav_point_drawn(_waypoint_occluded,TRUE),"in view");
  CHECK(!nav_point_drawn(_waypoint_off_screen,TRUE),"unexpected edge arrow");
 } else {
  fprintf(stderr,"unknown case %s\n",case_name);
  return 2;
 }
 return 0;
}
