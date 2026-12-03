#include "harness.h"
/* the main menu's switch between the Xbox's menus and the PC version's
(port/linux/game/menu_switch.c), its includes taken out */
typedef struct { short x, y; } point2d;
typedef union { short v[4]; struct { short y0, x0, y1, x1; }; } rectangle2d;
typedef struct { real alpha, red, green, blue; } real_argb_color;
#include "under_test_types.inc"
/* the main menu's own screen, another screen on top of it */
#define MAIN_MENU_TAG 10
#define SETTINGS_TAG 11
static boolean at_main_menu=TRUE,movie,network_game;
static long tag_loaded(long group,char const *name){(void)group;return !strcmp(name,"main menu")?MAIN_MENU_TAG:NONE;}
static boolean main_menu_is_active(void){return at_main_menu;}
static boolean bink_playback_active(void){return movie;}
/* the controllers: Y's ticks held on the first */
static struct gamepad_state pads[MAXIMUM_GAMEPADS];
static boolean input_has_gamepad(short index){return index==0;}
static struct gamepad_state const *input_get_gamepad_state(short index){return &pads[index];}
/* ui.map loaded again */
static int reloads;
static void main_menu_unload(void){reloads++;}
static void main_goto_main_menu(void){}
static int lines_drawn;
static real line_alpha;
static void draw_string_set_draw_mode(long font,short style,short justification,unsigned long flags,real_argb_color const *color)
{(void)font;(void)style;(void)justification;(void)flags;line_alpha=color->alpha;}
static void rasterizer_draw_string(rectangle2d const *bounds,rectangle2d const *clip,point2d *cursor,short height,char const *text)
{(void)bounds;(void)clip;(void)cursor;(void)height;(void)text;lines_drawn++;}
#include "under_test.inc"
/* display.menus, as config.toml has it */
static char menus[8]="pc";
static unsigned long changes;
static int touchscreen;
int platform_menu_has_touchscreen(void){return touchscreen;}
void platform_log(char const *format,...){(void)format;}
int config_write(char const *name,char const *value)
{CHECK(!strcmp(name,"display.menus"),"%s written",name);snprintf(menus,sizeof(menus),"%s",value);changes++;return TRUE;}
unsigned long config_changes(void){return changes;}
boolean menu_tags_pc_chosen(void){return !strcmp(menus,"pc");}
char const *menu_tags_main_menu_name(void){return "main menu";}
boolean network_game_is_active(void){return network_game;}
/* the clock, in milliseconds */
static unsigned long now;
unsigned long system_milliseconds(void){return now;}
/* ui.map loaded with display.menus' menus (menu_tags.c), as at start-up */
static void ui_load(char const *choice)
{snprintf(menus,sizeof(menus),"%s",choice);menu_switch_pc_for_map(TRUE);reloads=0;}
/* frames on the screen, as process_ui_widgets runs them: the reloads asked */
static int frames(long tag,int count)
{int index,asked=0;for(index=0;index<count;index++)asked+=menu_switch_update(tag);return asked;}
int main(int argc,char **argv)
{
 const char *case_name=argc>1?argv[1]:"";
 CASE("pc_loaded_stays") {
  /* (start-up on the PC version's menus, nothing changed since: no reload,
  every frame) */
  ui_load("pc");
  CHECK(frames(MAIN_MENU_TAG,30)==0&&reloads==0,"the PC version's menus loaded again");
 } else CASE("xbox_y") {
  ui_load("xbox");
  pads[0].buttons[_gamepad_analog_button_y]=7;
  CHECK(frames(MAIN_MENU_TAG,3)==0&&!strcmp(menus,"xbox"),"Y held from before switched");
  pads[0].buttons[_gamepad_analog_button_y]=0;
  CHECK(frames(MAIN_MENU_TAG,3)==0,"switched with nothing pressed");
  menu_switch_render(MAIN_MENU_TAG);
  CHECK(lines_drawn==1,"the Xbox's main menu has no line");
  pads[0].buttons[_gamepad_analog_button_y]=1;
  CHECK(frames(SETTINGS_TAG,1)==0&&!strcmp(menus,"xbox"),"Y switched from another screen");
  CHECK(frames(MAIN_MENU_TAG,1)==1&&reloads==1,"Y on the main menu did not switch");
  CHECK(!strcmp(menus,"pc"),"Y did not choose the PC version's menus");
  pads[0].buttons[_gamepad_analog_button_y]=0;
  ui_load("pc");
  CHECK(frames(MAIN_MENU_TAG,3)==0,"the PC version's menus switched again");
  menu_switch_render(MAIN_MENU_TAG);
  CHECK(lines_drawn==1,"the PC version's main menu has the line");
 } else CASE("campaign_transition") {
  CHECK(menu_switch_pc_for_map(FALSE), "direct launch lost the configured PC menus");
  config_write("display.menus","xbox");
  CHECK(menu_switch_pc_for_map(FALSE), "a campaign transition applied the pending menu change");
  CHECK(!menu_switch_pc_for_map(TRUE), "the main menu did not apply the choice");
  CHECK(!menu_switch_pc_for_map(FALSE), "the next game lost the Xbox menu choice");
 } else CASE("touch_return") {
  ui_load("xbox");
  touchscreen=TRUE;
  frames(MAIN_MENU_TAG,1);
  now=12000;
  menu_switch_render(MAIN_MENU_TAG);
  CHECK(lines_drawn==1 && line_alpha==1.0f, "the touch action timed out");
  CHECK(menu_switch_click(MAIN_MENU_TAG,100,410), "the visible touch action rejected a tap");
  CHECK(frames(MAIN_MENU_TAG,1)==1, "the tap did not switch to the PC menus");
 } else CASE("video_setup") {
  /* (Video Setup's OK writes xbox; Settings stays open, its profile's
  changes not saved yet; the main menu has the focus again) */
  ui_load("pc");
  config_write("display.menus","xbox");
  CHECK(frames(SETTINGS_TAG,10)==0&&reloads==0,"switched while Settings was open");
  CHECK(frames(MAIN_MENU_TAG,1)==1&&reloads==1,"not switched on the way back to the main menu");
  ui_load("xbox");
  CHECK(frames(MAIN_MENU_TAG,10)==0&&reloads==0,"the Xbox's menus loaded again");
 } else CASE("not_now") {
  /* (a network game's lobby, a movie, or not at the main menu at all) */
  ui_load("xbox");
  pads[0].buttons[_gamepad_analog_button_y]=1;
  network_game=TRUE;
  CHECK(frames(MAIN_MENU_TAG,1)==0&&!strcmp(menus,"xbox"),"switched in a network game");
  network_game=FALSE;movie=TRUE;
  CHECK(frames(MAIN_MENU_TAG,1)==0&&!strcmp(menus,"xbox"),"switched during a movie");
  movie=FALSE;at_main_menu=FALSE;
  CHECK(frames(MAIN_MENU_TAG,1)==0&&!strcmp(menus,"xbox"),"switched in a game");
  CHECK(!menu_switch_click(MAIN_MENU_TAG,100,410),"a click in a game took it");
 } else CASE("line_fades") {
  /* (shown for five seconds each time the main menu's screen has the focus,
  the last half second fading; Y works on without it) */
  ui_load("xbox");
  now=1000;
  frames(MAIN_MENU_TAG,1);
  menu_switch_render(MAIN_MENU_TAG);
  CHECK(lines_drawn==1&&line_alpha==1.0f,"the line not shown at first");
  now=5500;
  frames(MAIN_MENU_TAG,1);
  menu_switch_render(MAIN_MENU_TAG);
  CHECK(lines_drawn==2&&line_alpha==1.0f,"the line faded before its last half second");
  now=5750;
  menu_switch_render(MAIN_MENU_TAG);
  CHECK(lines_drawn==3&&line_alpha>0.45f&&line_alpha<0.55f,"the line not half faded (%g)",line_alpha);
  now=6500;
  menu_switch_render(MAIN_MENU_TAG);
  CHECK(lines_drawn==3,"the line still shown after five seconds");
  CHECK(!menu_switch_click(MAIN_MENU_TAG,100,410),"a click where the line was took it");
  CHECK(!strcmp(menus,"xbox"),"a click where the line was chose");
  frames(SETTINGS_TAG,1);
  now=7000;
  frames(MAIN_MENU_TAG,1);
  menu_switch_render(MAIN_MENU_TAG);
  CHECK(lines_drawn==4&&line_alpha==1.0f,"the line not shown again back at the main menu");
  now=13000;
  menu_switch_render(MAIN_MENU_TAG);
  CHECK(lines_drawn==4,"the line shown again without leaving the main menu");
  pads[0].buttons[_gamepad_analog_button_y]=1;
  CHECK(frames(MAIN_MENU_TAG,1)==1&&!strcmp(menus,"pc"),"Y did nothing once the line was gone");
 } else CASE("click") {
  ui_load("xbox");
  frames(MAIN_MENU_TAG,1);
  CHECK(!menu_switch_click(MAIN_MENU_TAG,200,320),"a click on the menu's items took it");
  CHECK(!menu_switch_click(SETTINGS_TAG,100,410),"a click on another screen took it");
  CHECK(!strcmp(menus,"xbox"),"a click elsewhere chose");
  CHECK(menu_switch_click(MAIN_MENU_TAG,100,410),"a click on the line did not take it");
  CHECK(!strcmp(menus,"pc"),"a click on the line did not choose the PC version's menus");
  CHECK(frames(MAIN_MENU_TAG,1)==1,"a click on the line did not switch");
  ui_load("pc");
  CHECK(!menu_switch_click(MAIN_MENU_TAG,100,410),"a click on the PC version's main menu took it");
 } else {
  fprintf(stderr,"no case %s\n",case_name);
  return 2;
 }
 return 0;
}
