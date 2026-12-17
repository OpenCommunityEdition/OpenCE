/*
HEADHUNTER_HILL_MARKERS.C (test)

The real headhunter_hill_nav_point (port/linux/game/headhunter.c) with
hud_nav_point_index and find_nav_point (source/interface/hud_nav_points.c):
Headhunter's hills are marked with the oddball's skull (ball_blue) where the
map's HUD has it, and with King of the Hill's crown (crown_blue) otherwise,
and in King of the Hill; the search for the skull says no error when it is
not there, and find_nav_point still does for a name that is missing.
test_headhunter_hill_markers.py takes the code (under_test.inc).
*/

#include "harness.h"

#include <stdio.h>
#include <string.h>

#ifndef _WIN32
#include <strings.h>
#define _stricmp strcasecmp
#endif

enum { _game_mode_none, _game_mode_headhunter };

struct tag_block { long count; void *address; };
struct hud_waypoint_arrow { char name[32]; };
struct hud_globals_definition { struct { struct tag_block arrows; } waypoint; };

#define TAG_BLOCK_GET_ELEMENT(block, index, type) (&((type *)(block)->address)[index])

static struct hud_waypoint_arrow arrows[4];
static struct hud_globals_definition globals;
static struct hud_globals_definition *hud_globals;
static int mode;
static int errors;

static int game_modes_mode(void){return mode;}
static void error(int level, char const *text){(void)level;(void)text;errors++;}

#include "under_test.inc"

/* a HUD of the arrows named (NULL for no HUD globals), a mode */
static void world(char const *const *names, int count, int game_mode)
{
 memset(arrows,0,sizeof(arrows));
 for(int index=0;index<count;index++)
  snprintf(arrows[index].name,sizeof(arrows[index].name),"%s",names[index]);
 globals.waypoint.arrows.count=count;
 globals.waypoint.arrows.address=arrows;
 hud_globals=names?&globals:NULL;
 mode=game_mode;
 errors=0;
}

int main(int argc,char **argv)
{
 const char *case_name=argc>1?argv[1]:"";
 static char const *const stock[]={ "crown_blue", "flag_blue", "ball_blue", "target_blue" };
 static char const *const no_ball[]={ "crown_blue", "flag_blue", "target_blue" };
 CASE("skull") {
  world(stock,4,_game_mode_headhunter);
  CHECK(!strcmp(headhunter_hill_nav_point(),"ball_blue"),"Headhunter's hills: %s",headhunter_hill_nav_point());
  CHECK(errors==0,"errors %d",errors);
 }
 CASE("king") {
  world(stock,4,_game_mode_none);
  CHECK(!strcmp(headhunter_hill_nav_point(),"crown_blue"),"King's hills: %s",headhunter_hill_nav_point());
 }
 CASE("no_skull") {
  world(no_ball,3,_game_mode_headhunter);
  CHECK(!strcmp(headhunter_hill_nav_point(),"crown_blue"),"no ball_blue: %s",headhunter_hill_nav_point());
  CHECK(errors==0,"the search said an error: %d",errors);
 }
 CASE("no_hud") {
  world(NULL,0,_game_mode_headhunter);
  CHECK(!strcmp(headhunter_hill_nav_point(),"crown_blue"),"no HUD: %s",headhunter_hill_nav_point());
  CHECK(errors==0,"errors %d",errors);
 }
 CASE("index") {
  world(stock,4,_game_mode_none);
  CHECK(hud_nav_point_index("BALL_BLUE")==2,"ball_blue at %d",hud_nav_point_index("BALL_BLUE"));
  CHECK(hud_nav_point_index("crown_blue")==0,"crown_blue at %d",hud_nav_point_index("crown_blue"));
  CHECK(hud_nav_point_index("skull")==NONE && errors==0,"missing: %d, errors %d",hud_nav_point_index("skull"),errors);
 }
 CASE("find") {
  world(stock,4,_game_mode_none);
  CHECK(find_nav_point("target_blue")==3 && errors==0,"target_blue at %d, errors %d",find_nav_point("target_blue"),errors);
  CHECK(find_nav_point("skull")==NONE && errors==1,"missing: errors %d",errors);
 }
 return 0;
}
