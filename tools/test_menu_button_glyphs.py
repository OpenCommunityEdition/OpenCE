"""Production menu rendering, shortcut dispatch, fitting, fallback and state."""
import re
from pathlib import Path
from harness import function
from test_hud_button_style import run_c

ROOT = Path(__file__).resolve().parents[1]


def test_menu_glyph_policy_fitting_and_state(tmp_path):
    source = (ROOT/'port/linux/game/menu_button_glyphs.c').read_text()
    source = re.sub(r'^#include .*$', '', source, flags=re.M)
    renderer = (ROOT/'port/linux/game/keyboard_glyphs.c').read_text()
    constants = '\n'.join(re.findall(r'^#define KEYBOARD_GLYPH_COMPACT_.*$', (ROOT/'port/linux/game/keyboard_glyphs.h').read_text(), re.M))
    buttons = (ROOT/'port/linux/src/controller_buttons.c').read_text()
    source = function(buttons, 'controller_button_style_family') + source
    source = constants + '\n' + ''.join(function(renderer, name) for name in ('keyboard_glyph_draw_padded', 'keyboard_glyph_draw', 'keyboard_glyph_draw_compact')) + source
    run_c(tmp_path, (ROOT/'port/linux/include/controller_buttons.h').read_text() + r"""
#include <assert.h>
#include <string.h>
#include <wchar.h>
#define TRUE 1
#define FALSE 0
#define NONE -1
#define NUMBEROF(a) (sizeof(a)/sizeof(*(a)))
#define MIN(a,b) ((a)<(b)?(a):(b))
#define MAX(a,b) ((a)>(b)?(a):(b))
typedef int boolean;typedef float real;typedef unsigned long pixel32;
typedef struct {short x0,y0,x1,y1;}rectangle2d;
typedef struct {real x0,y0,x1,y1;}real_rectangle2d;
typedef struct {real alpha,red,green,blue;}real_argb_color;
struct bitmap_data {int dummy;};
struct dynamic_screen_vertex {struct {real x,y;}position,texture_coordinates;pixel32 color;};
struct rasterizer_dynamic_screen_geometry_parameters {
 struct bitmap_data *map[3];struct {real i,j;}map_texture_scale[3],map_scale[3];int framebuffer_blend_function;
};
static int enabled=1,keyboard=1,style_choice=7,menu_choice=CONTROLLER_XBOX_ONE,fail,backgrounds,labels,quads;
static short observed_port,observed_slot;
static int modern_bumpers,legacy_bitmap;
static char const *menus="pc";
static struct bitmap_data bitmap;
static long current_font=20;
static short current_style=2,current_justification=1,initial_indent=3,paragraph_indent=4;
static unsigned long current_flags=5;
static real_argb_color current_color={.5f,.2f,.3f,.4f};
static real bx,by,bw,bh,tx,ty,ts;
static wchar_t last_text[32];
static struct dynamic_screen_vertex drawn[4];
enum { _gamepad_analog_button_a, _gamepad_analog_button_b };
static int prompts;
static short right_edge;
enum { MENU_PANEL_LEFT, MENU_PANEL_CENTER, MENU_PANEL_RIGHT };
static int cards,disconnect;
static int menu_xbox_selection(void){return cards;}
boolean menu_button_glyph_keyboard_active(short port);
static wchar_t legend[64];
static boolean legend_glow;
static real legend_scale;
static pixel32 legend_color;
static void menu_panel_name(rectangle2d const *r,wchar_t const *text,short alignment,real scale,pixel32 color,boolean caps,boolean selected){
 assert(alignment==MENU_PANEL_LEFT && caps && scale>0 && scale<=1);
 assert(color==0x7f2896ffUL || (color==0x7fffffffUL && !wcscmp(text,L"=SAVE")));
 legend_glow=selected;legend_color=color;legend_scale=scale;
 assert(r->x0<r->x1 && wcslen(text)*8*scale<=r->x1-r->x0+.01f);
 if(!wcscmp(text,L"=CONTINUE")){
  assert(!prompts && (keyboard ? !wcscmp(last_text,L"Enter") : observed_slot==0));
  if(disconnect)assert(r->x0>192 && r->x1<=432 && r->y0==310 && r->y1==330);
  else assert(r->x1==610);
  right_edge=r->x0;
 }
 if(!wcscmp(text,L"=LEAVE")){
  assert(prompts ? r->x1<right_edge : r->x1==610);
  assert(keyboard ? !wcscmp(last_text,L"Esc") : observed_slot==1);
 }
 wcscpy(legend,text);prompts++;
}
static short menu_panel_width(wchar_t const *text,boolean large,real scale){
 return (short)(wcslen(text)*8);
}
static short menu_panel_text(rectangle2d const *r,wchar_t const *text,boolean large,boolean centered,real scale,pixel32 color){
 if(disconnect && r->x0==192){
  assert(centered && r->x1==432 && r->y0==310 && r->y1==330 && !wcscmp(text,L"CONTINUE"));
  return ++prompts;
 }
 assert(r->x0>244 && r->x1<=610 && (color>>24)==127);
 if(!wcscmp(text,L"LEAVE")){
  assert(!prompts && (keyboard ? !wcscmp(last_text,L"Esc") : observed_slot==1));
  right_edge=r->x0;
 }else{
  assert(!wcscmp(text,L"CONTINUE"));
  if(disconnect)assert(!prompts && r->x1<=432 && r->y0==310 && r->y1==330);
  else assert(prompts==1 && r->x1<right_edge);
  assert(keyboard ? !wcscmp(last_text,L"Enter") : observed_slot==0);
 }
 return ++prompts;
}
static int automatic=1,navigation=1,connected,second;
static unsigned long changes;
static int reads;
unsigned long config_changes(void){return changes;}
int keyboard_prompt_pad_connected(short p){return (connected && p==0) || (second && p==1);}
int config_boolean(char const *n){
 reads++;
 if(!strcmp(n,"input.controller_navigation"))return navigation;
 if(!strcmp(n,"input.auto_button_detection"))return automatic;
 assert(!strcmp(n,"display.menu_button_glyphs"));return enabled;
}
char const *config_string(char const *n){assert(!strcmp(n,"display.menus"));return menus;}
static int keyboard_prompt_enabled(short p){observed_port=p;return keyboard;}
int controller_button_style_for_port(short p){observed_port=p;return style_choice;}
int controller_menu_button_style(short p){observed_port=p;return menu_choice;}
static long tag_loaded(long tag,char const *name){assert(!strcmp(name,"ui\\small_ui"));return fail==1?NONE:9;}
static long draw_string_get_font(void){return current_font;}
static void draw_string_get_color(real_argb_color *c){*c=current_color;}
static void draw_string_set_color(real_argb_color const *c){current_color=*c;}
static void draw_string_get_format(short *s,short *j,unsigned long *f){*s=current_style;*j=current_justification;*f=current_flags;}
static void draw_string_get_indents(short *i,short *p){*i=initial_indent;*p=paragraph_indent;}
static void draw_string_set_draw_mode(long f,short s,short j,unsigned long flags,real_argb_color const *c){
 current_font=f;current_style=s;current_justification=j;current_flags=flags;current_color=*c;}
static void draw_string_set_indents(short i,short p){initial_indent=i;paragraph_indent=p;}
static void draw_string_set_format(short s,short j,unsigned long f){current_style=s;current_justification=j;current_flags=f;}
static real text_left,text_right;static int text_runs;
static void rasterizer_draw_unicode_string_offset(rectangle2d const *r,wchar_t const *s,real x,real y){
 if(current_font==9){labels++;wcscpy(last_text,s);tx=x;ty=y+r->y0;ts=1;}
 else {if(!text_runs)text_left=x+2.5f;text_right=x+2.5f+(real)wcslen(s)*6;text_runs++;assert(!y);}}
static void rasterizer_draw_unicode_string_scaled_offset(rectangle2d const *r,wchar_t const *s,real scale,real x,real y){
 assert(current_font==9);labels++;wcscpy(last_text,s);tx=x;ty=y+r->y0*scale;ts=scale;}

static void rasterizer_unicode_string_ink_bounds(rectangle2d const *r,wchar_t const *s,real_rectangle2d *ink){
 assert((current_font==9||current_font==20)&&current_style==NONE&&!current_justification&&!current_flags&&!initial_indent&&!paragraph_indent);
 ink->x0=2.5f;ink->x1=2.5f+(real)wcslen(s)*6;ink->y0=r->y0+4;ink->y1=r->y0+14;
 if(fail==3)ink->x1=ink->x0;}
static int keyboard_glyph_background(int s,real x,real y,real w,real h,pixel32 color){
 assert(!s&&(color==0x802896ffUL||color==0x7f2896ffUL||color==0xff2896ffUL));bx=x;by=y;bw=w;bh=h;backgrounds++;return fail!=2;}
static short draw_unicode_string_capital_middle(rectangle2d const *r,wchar_t const *s){return 100;}
struct bitmap_data *hud_hires_button_bitmap(short s,short slot){assert(s<3&&slot>=0&&slot<6);if(!enabled)assert(s==CONTROLLER_XBOX_MENU_GEMS);observed_slot=slot;legacy_bitmap=1;return fail?NULL:&bitmap;}
static struct bitmap_data *controller_glyph_bitmap(short s,short slot,real_rectangle2d *uv){
 assert(s>=0&&s<CONTROLLER_BUTTON_STYLE_COUNT&&slot>=0&&(slot<8||slot==14||slot==15));
 if(slot<4 && enabled)assert(s==menu_choice);
 if(slot>=4 && slot<8 && style_choice>=3 && enabled)assert(s==style_choice);
 if(slot>=14){uv->x0=uv->y0=0;uv->x1=uv->y1=1;observed_slot=slot;assert(s==(enabled?style_choice:CONTROLLER_XBOX_MENU_GEMS));return s>=4 && s<=10 ? NULL : &bitmap;}
 if(controller_xbox_preset(s)>=0 && (slot==4||slot==5) && !modern_bumpers)return NULL;
 if(s<3){assert(slot==4||slot==5);if(!modern_bumpers)return NULL;}
 observed_slot=slot;legacy_bitmap=0;uv->x0=uv->y0=.25f;uv->x1=.75f;uv->y1=.875f;return fail==1 || (fail==4 && slot==0) ? NULL : &bitmap;}
static void rasterizer_psuedo_dynamic_screen_quad_draw(struct rasterizer_dynamic_screen_geometry_parameters *p,
 struct dynamic_screen_vertex *v){assert(p->map[0]==&bitmap&&!p->framebuffer_blend_function);memcpy(drawn,v,sizeof(drawn));quads++;}
""" + (ROOT/'port/linux/game/hud_button_layout.h').read_text() + source + r"""
static void restored(void){
 assert(current_font==20&&current_style==2&&current_justification==1&&current_flags==5);
 assert(initial_indent==3&&paragraph_indent==4&&current_color.alpha==.5f&&current_color.red==.2f);}
int main(void){
 rectangle2d box={100,80,120,106},clip={0,0,640,480},cursor;
 short b,s;int before;
 assert(!menu_controller_navigation(0));
 before=reads;
 connected=1;assert(menu_controller_navigation(0)&&!menu_controller_navigation(1));
 connected=0;assert(!menu_controller_navigation(0));assert(reads==before);
 navigation=0;connected=1;changes++;assert(!menu_controller_navigation(0));
 automatic=0;changes++;assert(!menu_controller_navigation(0));
 navigation=1;changes++;assert(menu_controller_navigation(1)&&!menu_controller_navigation(4));
 menus="xbox";changes++;assert(!menu_controller_navigation(0));menus="pc";automatic=1;changes++;
 connected=0;assert(menu_join_controller(0)==NONE);
 second=1;assert(menu_join_controller(0)==1&&menu_join_controller(2)==1);
 connected=1;assert(menu_join_controller(1)==1&&menu_join_controller(3)==0);
 navigation=0;changes++;assert(menu_join_controller(1)==NONE);
 navigation=1;automatic=0;second=0;changes++;assert(menu_join_controller(3)==3);
 enabled=0;assert(!menu_button_glyph_draw(0,0,&box,0,0x80ffffff));
 enabled=1;menus="xbox";assert(!menu_button_glyph_draw(0,0,&box,0,0x80ffffff));
 menus="pc";assert(!menu_button_glyph_draw(-1,0,&box,0,0));assert(!menu_button_glyph_draw(4,0,&box,0,0));
 assert(!menu_button_glyph_draw(0,-1,&box,0,0));assert(!menu_button_glyph_draw(0,4,&box,0,0));
 assert(!backgrounds&&!quads&&!labels);
 for(b=0;b<4;b++){
  assert(menu_button_glyph_draw(b,2,&box,&clip,0x80ffffff));assert(observed_port==2);restored();
  assert(bx+bw==120&&bh==20&&by==83&&bw==(b?30:42));
  assert(ts>0&&ts<=1&&tx+2.5f*ts>=bx+2.9f&&ty+4*ts>=by);
  assert(tx+(2.5f+(real)wcslen(last_text)*6)*ts<=bx+bw-2.9f&&ty+14*ts<=by+bh);
 }
 assert(!wcscmp(last_text,L"Tab"));
 box.y1=96;assert(menu_button_glyph_draw(0,0,&box,&clip,0x80ffffff));assert(bh==20);restored();
 box.x1=116;box.y1=100;
 assert(menu_button_glyph_draw(0,0,&box,&clip,0x80ffffff));
 assert(bw==33.5f&&bh==20&&ts==.85f);restored();
 assert(tx+2.5f*ts>=bx+3.99f&&tx+32.5f*ts<=bx+bw-3.99f);
 assert(ty+4*ts>=by+5&&ty+14*ts<=by+bh-5);
 assert(menu_button_glyph_compact_key_width(0)==34);
 assert(menu_button_glyph_draw(1,0,&box,&clip,0x80ffffff));restored();
 assert(ts==.85f&&bw>23.29f&&bw<23.31f);
 assert(tx+2.5f*ts>=bx+3.99f&&tx+20.5f*ts<=bx+bw-3.99f);
 box.x1=114;box.y1=98;
 assert(menu_button_glyph_draw(3,0,&box,&clip,0x80ffffff));restored();
 assert(!wcscmp(last_text,L"Tab")&&by==80&&bh==18&&ty+4*ts>=by&&ty+14*ts<=by+bh);
 box.x1=120;
 box.y1=106;clip.x0=105;before=backgrounds;assert(!menu_button_glyph_draw(0,0,&box,&clip,0x80ffffff));assert(backgrounds==before);
 clip.x0=0;fail=1;assert(!menu_button_glyph_draw(1,0,&box,&clip,0x80ffffff));restored();
 fail=2;assert(menu_button_glyph_draw(1,0,&box,&clip,0x80ffffff));restored();fail=0;
 cursor=box;assert(menu_button_glyph_inline(0,1,&cursor));assert(cursor.x0==146&&bx==104&&bw==42);restored();
 assert(!menu_button_glyph_inline(18,1,&cursor));assert(cursor.x0==146);
 assert(!menu_button_glyph_inline(12,1,&cursor));assert(cursor.x0==146);
 keyboard=0;
 for(s=0;s<CONTROLLER_BUTTON_STYLE_COUNT;s++)for(b=12;b<=13;b++){
  style_choice=s;cursor=box;
  assert(menu_button_glyph_inline(b-8,1,&cursor)==(controller_button_style_family(s)==CONTROLLER_XBOX));
  cursor=box;before=quads;
  if(s>=4&&s<=10){assert(!menu_button_glyph_inline(b,1,&cursor));assert(quads==before&&cursor.x0==100);}
  else {assert(menu_button_glyph_inline(b,1,&cursor));assert(observed_slot==b+2&&cursor.x0==130&&quads==before+1);}
 }
 for(s=0;s<CONTROLLER_BUTTON_STYLE_COUNT;s++)for(b=0;b<4;b++){
  style_choice=CONTROLLER_XBOX_SLIM;menu_choice=s<4?CONTROLLER_XBOX_MENU_GEMS:s;assert(menu_button_glyph_draw(b,3,&box,&clip,0x80ffffff));assert(observed_port==3);
  assert(drawn[0].position.x>=100&&drawn[2].position.x<=120&&drawn[0].position.y>=80&&drawn[2].position.y<=106);
  assert(drawn[0].color==0x80ffffff&&drawn[2].texture_coordinates.x<=1&&drawn[2].texture_coordinates.y<=1);
 }
 menu_choice=CONTROLLER_XBOX_ONE;
 for(b=0;b<4;b++){
  static const short slots[]={5,4,6,7};
  rectangle2d tab={100,80,124,96};
  keyboard=1;menu_button_glyph_tab(b>=2,b&1,3,&tab);restored();
  assert(last_text[0]==L"QEZC"[b]&&!last_text[1]&&bx+bw/2==112&&by+bh/2==88);
  keyboard=0;
  for(s=0;s<CONTROLLER_BUTTON_STYLE_COUNT;s++)for(modern_bumpers=0;modern_bumpers<2;modern_bumpers++){
   style_choice=s;before=quads;menu_button_glyph_tab(b>=2,b&1,3,&tab);
   assert(quads==before+1&&observed_port==3&&observed_slot==slots[b]);
   assert(legacy_bitmap==((s<3||controller_xbox_preset(s)>=0)&&b<2&&!modern_bumpers));
   assert(drawn[0].position.x+drawn[2].position.x==224&&drawn[0].position.y+drawn[2].position.y==176);
  }
 }
 for(b=0;b<4;b++){
  static const short slots[]={5,4,6,7};
  keyboard=1;before=quads;menu_controller_page_glyph(b>=2,b&1,0,112,88,0x80ffffff);
  assert(quads==before+1&&observed_slot==slots[b]);
  assert(drawn[0].position.x+drawn[2].position.x==224&&drawn[0].position.y+drawn[2].position.y==176);
 }
 enabled=0;modern_bumpers=1;menu_choice=CONTROLLER_XBOX_ONE;
 for(keyboard=0;keyboard<2;keyboard++)for(s=0;s<CONTROLLER_BUTTON_STYLE_COUNT;s++){
  style_choice=s;before=backgrounds;
  assert(!menu_button_glyph_keyboard_active(0));
  for(b=0;b<6;b++){
   assert(menu_controller_shortcut(b,0,&box,0xffffffff) && observed_slot==b && legacy_bitmap);
   cursor=box;assert(menu_button_glyph_inline(b,0,&cursor) && observed_slot==b && legacy_bitmap);
  }
  for(b=12;b<=13;b++){
   cursor=box;assert(menu_button_glyph_inline(b,0,&cursor) && observed_slot==b+2);
  }
  menu_button_glyph_tab(0,0,0,&box);assert(legacy_bitmap && observed_slot==5);
  menu_button_glyph_tab(0,1,0,&box);assert(legacy_bitmap && observed_slot==4);
  assert(backgrounds==before);
 }
 enabled=1;keyboard=1;cursor=box;assert(menu_button_glyph_inline(0,0,&cursor)&&!wcscmp(last_text,L"Enter"));
 assert(!menu_button_glyph_inline(4,0,&cursor) && !menu_button_glyph_inline(13,0,&cursor));
 keyboard=0;
 fail=1;before=quads;assert(!menu_button_glyph_draw(0,0,&box,0,0));assert(quads==before);
 fail=0;box.x1=355;box.y1=110;
 enabled=0;before=quads;assert(menu_button_glyph_join_draw(L"Press %a-button to Join",0,&box));
 assert(quads==before+1);enabled=1;navigation=0;changes++;
 for(keyboard=0;keyboard<2;keyboard++){
  text_runs=0;assert(menu_button_glyph_join_draw(L"Press %a-button to Join",0,&box));restored();
  assert(text_runs==2&&(text_left+text_right)*.5f==227.5f);
 }
 assert(!menu_button_glyph_join_draw(L"No icon",0,&box));
 assert(!menu_button_glyph_join_draw(L"Press %a-button %b-button",0,&box));
 keyboard=1;prompts=0;
 assert(menu_postgame_prompts(TRUE,410,.5f) && prompts==2);restored();
 enabled=0;assert(!menu_postgame_prompts(TRUE,410,.5f));enabled=1;
 keyboard=0;navigation=1;automatic=1;connected=0;second=1;changes++;
 prompts=0;before=quads;
 assert(menu_postgame_prompts(FALSE,410,.5f) && prompts==1 && observed_port==1);
 assert(quads==before+1 && drawn[0].color==0x7fffffffUL);restored();
 prompts=0;assert(menu_postgame_prompts(TRUE,410,.5f) && prompts==2);
 fail=1;prompts=0;assert(!menu_postgame_prompts(TRUE,410,.5f) && !prompts);
 fail=4;before=quads;
 assert(!menu_postgame_prompts(TRUE,410,.5f) && !prompts && quads==before);
 assert(menu_postgame_prompts(FALSE,410,.5f) && prompts==1);fail=0;
 cards=1;prompts=0;
 assert(menu_postgame_prompts(TRUE,410,.5f) && prompts==2 && !wcscmp(legend,L"=LEAVE"));restored();
 second=0;keyboard=1;prompts=0;
 assert(menu_postgame_prompts(FALSE,410,.5f) && prompts==1);restored();
 prompts=0;assert(menu_postgame_prompts(TRUE,410,.5f) && prompts==2);restored();
 {
  rectangle2d footer={380,415,508,439};
  assert(menu_xbox_prompt(footer,0,0,L"OK",FALSE,.5f,MENU_PANEL_CENTER) && !wcscmp(legend,L"=OK"));
  assert(menu_xbox_prompt(footer,1,0,L"CANCEL",TRUE,.5f,MENU_PANEL_CENTER) && !wcscmp(legend,L"=CANCEL"));
  assert(legend_glow);
  assert(menu_xbox_action(footer,2,0,L"SAVE",TRUE,.5f,MENU_PANEL_CENTER));
  assert(!legend_glow && legend_color==0x7fffffffUL && legend_scale>.76f && legend_scale<.78f);
  assert(menu_xbox_action(footer,2,0,L"SAVE",FALSE,.5f,MENU_PANEL_CENTER));
  assert(!legend_glow && legend_color==0x7f2896ffUL);
  assert(menu_xbox_prompt(footer,2,0,L"BACKSPACE",FALSE,.5f,MENU_PANEL_LEFT) && !wcscmp(legend,L"=BACKSPACE"));
  assert(!wcscmp(last_text,L"Del"));restored();
  assert(menu_xbox_prompt(footer,6,0,L"MOVE LEFT",FALSE,.5f,MENU_PANEL_LEFT) && !wcscmp(last_text,L"Z"));
  assert(menu_xbox_prompt(footer,7,0,L"MOVE RIGHT",FALSE,.5f,MENU_PANEL_LEFT) && !wcscmp(last_text,L"C"));restored();
 }
 {
  rectangle2d dismiss={192,310,432,330};
  disconnect=1;
  for(cards=0;cards<=1;cards++){
   keyboard=1;second=0;prompts=0;before=backgrounds;
   assert(menu_error_prompt(dismiss,FALSE) && prompts==1 && backgrounds==before+1);restored();
   if(cards)assert(!wcscmp(legend,L"=CONTINUE"));
   keyboard=0;second=1;prompts=0;before=quads;
   assert(menu_error_prompt(dismiss,FALSE) && prompts==1 && observed_port==1 && quads==before+1);
   assert(drawn[0].position.y>=310 && drawn[2].position.y<=330);restored();
   prompts=0;fail=4;assert(!menu_error_prompt(dismiss,FALSE) && !prompts);fail=0;
   enabled=0;assert(!menu_error_prompt(dismiss,FALSE) && !prompts);
   assert(menu_error_prompt(dismiss,TRUE) && prompts==1);enabled=1;
   for(s=0;s<=10;s++){
    style_choice=s;prompts=0;before=quads;
    assert(menu_error_prompt(dismiss,TRUE) && prompts==1 && observed_port==1 && quads==before+1);
    restored();
   }
   menus="xbox";changes++;prompts=0;assert(!menu_error_prompt(dismiss,TRUE)&&!prompts);
   menus="pc";changes++;
  }
  disconnect=0;cards=1;
 }
 keyboard=0;second=1;
 menus="xbox";changes++;assert(!menu_postgame_prompts(TRUE,410,.5f));
 assert(!menu_button_glyph_join_draw(L"Press %a-button to Join",0,&box));restored();
 return 0;
}
""")


def test_menu_toggle_defaults_on_and_generator_owns_screens():
    config=(ROOT/'port/linux/src/port_config.c').read_text()
    assert '"display.menu_button_glyphs", _config_boolean, "true"' in config
    from port_settings import settings_files
    for name,lines in settings_files().items():
        if 'controller_appearance' in name:
            assert (ROOT/'port/assets/menus/ce'/name).read_text()=='\n'.join(lines)
            assert 'MENU GLYPHS:' in '\n'.join(lines)


def test_controller_shortcuts_use_the_existing_menu_actions(tmp_path):
    source = (ROOT / 'port/linux/game/menu_functions.c').read_text()
    functions = ('controller_child', 'controller_prompt_button', 'pc_menu_mods_active', 'pc_menu_controller_button')
    run_c(tmp_path, (ROOT/'port/linux/include/controller_buttons.h').read_text() + r"""
#include <assert.h>
#include <string.h>
#include <wchar.h>
#define NONE -1
#define FALSE 0
#define TRUE 1
typedef int boolean;
enum { BUTTON_A, BUTTON_B, BUTTON_X, BUTTON_Y };
struct widget_instance {
 char const *name;
 int visible,disabled,definition_tag_index;
 struct widget_instance *child,*next,*focused_child;
 int type;
};
static struct { int capturing, proposed; } pad_editor = {NONE,NONE};
static struct { int capturing_control; } controls_screen = {NONE};
static struct widget_instance *pressed;
static int enabled=1, dispatched, xbox, editing;
static int text_field_editing(struct widget_instance *row){return editing;}
static int menu_xbox_selection(void){return xbox;}
static int menu_controller_navigation(short port){return enabled && !port;}
static int pc_menu_tag(int index){return 1;}
static int pc_menu_string_index(int index){return index;}
static int pc_menu_setting_get(int index){return index==1;}
static int ui_widget_port_dispatch_event(struct widget_instance *w,short button,short port,boolean *deleted){
 assert(!port);pressed=w;dispatched=button;return 1;
}
#define browser_controller_button(s,b,p,d) 0
#define lobby_controller_button(s,b,p,d) 0
""" + '\n'.join(function(source, name) for name in functions) + r"""
int main(void){
 struct widget_instance screen={"controller_appearance_screen",1},list={"options_menu",1};
 struct widget_instance row={"op_menu_button_glyphs",1},spinner={"menu_button_glyphs_spinner",1,0,1};
 struct widget_instance bar={"button_bar",1},defaults={"button_defaults",1},ok={"button_ok",1};
 struct widget_instance manager={"player_profile_manager_screen",1};
 struct widget_instance cancel={"confirm_delete_profile_button_cancel",1};
 struct widget_instance create={"playlist_button_new",1},remove_button={"playlist_button_delete",1};
 boolean deleted=1;
 spinner.type=2;
 screen.focused_child=&list;list.child=&bar;list.focused_child=&row;row.focused_child=&spinner;
 bar.child=&defaults;defaults.next=&ok;
 assert(controller_prompt_button(bar.name,defaults.name,L"DEFAULTS")==BUTTON_Y);
 assert(!pc_menu_controller_button(&screen,BUTTON_Y,0,FALSE,&deleted));
 xbox=1;
 assert(pc_menu_controller_button(&screen,BUTTON_Y,0,FALSE,&deleted)&&pressed==&defaults);
 assert(controller_prompt_button("map_vote_list","map_vote_button_lobby",L"LOBBY")==BUTTON_B);
 assert(controller_prompt_button("button_bar","button_ok",L"JOIN GAME")==BUTTON_A);
 xbox=0;
 assert(pc_menu_controller_button(&screen,BUTTON_Y,0,TRUE,&deleted)&&pressed==&defaults&&!deleted&&dispatched==BUTTON_A);
 assert(pc_menu_controller_button(&screen,BUTTON_A,0,TRUE,&deleted)&&pressed==&ok&&dispatched==BUTTON_A);
 spinner.type=1;
 assert(!pc_menu_controller_button(&screen,BUTTON_A,0,TRUE,&deleted));
 spinner.type=2;spinner.definition_tag_index=0;
 assert(!pc_menu_controller_button(&screen,BUTTON_A,0,TRUE,&deleted));
 defaults.disabled=1;
 assert(!pc_menu_controller_button(&screen,BUTTON_Y,0,TRUE,&deleted));
 defaults.disabled=0;bar.visible=0;
 assert(!pc_menu_controller_button(&screen,BUTTON_Y,0,TRUE,&deleted));
 bar.visible=1;screen.name="controller_remapping_screen";pad_editor.capturing=0;
 assert(!pc_menu_controller_button(&screen,BUTTON_Y,0,TRUE,&deleted));
 pad_editor.capturing=NONE;enabled=0;
 assert(!pc_menu_controller_button(&screen,BUTTON_Y,0,TRUE,&deleted));
 screen.name="server_settings_screen";
 assert(!pc_menu_controller_button(&screen,BUTTON_A,0,TRUE,&deleted));
 assert(!pc_menu_controller_button(&screen,BUTTON_X,0,TRUE,&deleted));
 enabled=1;
 assert(controller_prompt_button(bar.name,ok.name,L"START GAME")==BUTTON_X);
 xbox=1;
 editing=1;
 assert(!pc_menu_controller_button(&screen,BUTTON_X,0,FALSE,&deleted));
 editing=0;
 assert(pc_menu_controller_button(&screen,BUTTON_X,0,FALSE,&deleted)&&pressed==&ok);
 xbox=0;
 assert(!pc_menu_controller_button(&screen,BUTTON_A,0,TRUE,&deleted));
 assert(pc_menu_controller_button(&screen,BUTTON_X,0,TRUE,&deleted)&&pressed==&ok&&dispatched==BUTTON_A);
 ok.disabled=1;
 assert(!pc_menu_controller_button(&screen,BUTTON_X,0,TRUE,&deleted));
 ok.disabled=0;
 row.focused_child=NULL;
 assert(!pc_menu_controller_button(&screen,BUTTON_A,0,TRUE,&deleted));
 assert(pc_menu_controller_button(&screen,BUTTON_X,0,TRUE,&deleted)&&pressed==&ok&&dispatched==BUTTON_A);
 assert(controller_prompt_button("lobby_button_bar","lobby_button_host_start",L"START GAME")==BUTTON_A);
 screen.name="indicator_options_screen";list.name="indicator_options_menu";
 bar.name="indicator_button_bar";ok.name="indicator_button_ok";row.focused_child=&spinner;
 assert(pc_menu_controller_button(&screen,BUTTON_A,0,TRUE,&deleted)&&pressed==&ok&&dispatched==BUTTON_A);
 ok.disabled=1;
 assert(!pc_menu_controller_button(&screen,BUTTON_A,0,TRUE,&deleted));
 ok.disabled=0;row.focused_child=NULL;
 assert(!pc_menu_controller_button(&screen,BUTTON_A,0,TRUE,&deleted));
 screen.name="quit_screen";screen.focused_child=&bar;bar.name="quit_button_bar";
 bar.focused_child=bar.child=&cancel;cancel.next=&ok;ok.name="quit_button_ok";
 ok.definition_tag_index=1;cancel.definition_tag_index=2;
 assert(pc_menu_controller_button(&screen,BUTTON_A,0,TRUE,&deleted)&&pressed==&ok);
 assert(!pc_menu_controller_button(&screen,BUTTON_B,0,TRUE,&deleted));
 screen.name="confirm_delete_profile_modal_fu";bar.name="confirm_delete_profile_button_b";
 ok.name=cancel.name="confirm_delete_profile_button_";
 assert(controller_prompt_button(bar.name,cancel.name,L"CANCEL")==BUTTON_B);
 assert(!pc_menu_controller_button(&screen,BUTTON_B,0,TRUE,&deleted));
 assert(pc_menu_controller_button(&screen,BUTTON_A,0,TRUE,&deleted)&&pressed==&ok);
 screen.name="gametype_select_screen";screen.focused_child=&list;list.name="playlist_select_list";
 bar.name="playlist_button_bar";bar.child=&create;create.next=&remove_button;
 assert(controller_prompt_button(bar.name,create.name,L"CREATE NEW")==BUTTON_X);
 assert(controller_prompt_button(bar.name,remove_button.name,L"DELETE")==BUTTON_Y);
 assert(pc_menu_controller_button(&screen,BUTTON_X,0,TRUE,&deleted)&&pressed==&create&&dispatched==BUTTON_A);
 assert(pc_menu_controller_button(&screen,BUTTON_Y,0,TRUE,&deleted)&&pressed==&remove_button&&dispatched==BUTTON_A);
 xbox=1;
 assert(pc_menu_controller_button(&screen,BUTTON_Y,0,TRUE,&deleted)&&pressed==&create);
 assert(pc_menu_controller_button(&screen,BUTTON_X,0,TRUE,&deleted)&&pressed==&remove_button);
 assert(pc_menu_controller_button(&screen,BUTTON_Y,0,FALSE,&deleted)&&pressed==&create);
 assert(!pc_menu_controller_button(&screen,BUTTON_X,0,FALSE,&deleted));
 xbox=0;
 pressed=NULL;create.visible=0;remove_button.disabled=1;
 assert(pc_menu_controller_button(&screen,BUTTON_X,0,TRUE,&deleted)&&!pressed);
 assert(pc_menu_controller_button(&screen,BUTTON_Y,0,TRUE,&deleted)&&!pressed);
 screen.name="mods_screen";list.name="mods_list";
 assert(controller_prompt_button("button_bar","button_up",L"MOVE UP")==BUTTON_Y);
 assert(controller_prompt_button("button_bar","button_down",L"MOVE DOWN")==BUTTON_X);
 bar.name="button_bar";bar.child=&ok;ok.name="button_ok";
 assert(pc_menu_controller_button(&screen,BUTTON_X,0,TRUE,&deleted)&&pressed==&ok&&dispatched==BUTTON_A);
 assert(!pc_menu_controller_button(&screen,BUTTON_X,0,FALSE,&deleted));
 assert(!pc_menu_controller_button(&screen,BUTTON_Y,0,TRUE,&deleted));
 xbox=1;
 assert(pc_menu_controller_button(&screen,BUTTON_X,0,TRUE,&deleted)&&pressed==&ok&&dispatched==BUTTON_A);
 assert(pc_menu_controller_button(&screen,BUTTON_X,0,FALSE,&deleted)&&pressed==&ok&&dispatched==BUTTON_A);
 ok.disabled=1;
 assert(!pc_menu_controller_button(&screen,BUTTON_X,0,TRUE,&deleted));
 xbox=0;ok.disabled=0;
 screen.name="player_profile_manager";screen.focused_child=&manager;
 assert(controller_prompt_button("profile_manager_button_bar","profile_manager_button_new",L"CREATE NEW")==BUTTON_X);
 assert(controller_prompt_button("profile_manager_button_bar","profile_manager_button_delete",L"DELETE")==BUTTON_Y);
 assert(pc_menu_controller_button(&screen,BUTTON_X,0,TRUE,&deleted)&&pressed==&manager&&dispatched==BUTTON_Y);
 assert(pc_menu_controller_button(&manager,BUTTON_Y,0,TRUE,&deleted)&&pressed==&manager&&dispatched==BUTTON_X);
 assert(!pc_menu_controller_button(&manager,BUTTON_A,0,TRUE,&deleted));
 xbox=1;
 assert(!pc_menu_controller_button(&manager,BUTTON_Y,0,TRUE,&deleted));
 assert(!pc_menu_controller_button(&manager,BUTTON_X,0,TRUE,&deleted));
 xbox=0;
 enabled=0;
 assert(!pc_menu_controller_button(&screen,BUTTON_X,0,TRUE,&deleted));
 assert(!pc_menu_controller_button(&manager,BUTTON_Y,0,TRUE,&deleted));
 return 0;
}
""")


def test_legend_expansion_moves_text_and_hit_target_together(tmp_path):
    source=(ROOT/'port/linux/game/menu_functions.c').read_text()
    run_c(tmp_path,r"""
#include <assert.h>
#include <string.h>
#define MAX(a,b) ((a)>(b)?(a):(b))
#define NONE -1
#define TRUE 1
typedef int boolean;
typedef struct {short x0,y0,x1,y1;}rectangle2d;
struct widget_instance {struct widget_instance *parent,*child,*next;short horizontal_offset;long definition_tag_index;};
static int active=1,small=0;
static char const *names[]={"ui\\shell\\main_menu\\button_key","ui\\shell\\main_menu\\b_butn",
 "ui\\shell\\main_menu\\=back","ui\\shell\\main_menu\\a_butn","ui\\shell\\main_menu\\=accept","unrelated"};
static char const *tag_get_name(long t){return names[t];}
static short controller_of(struct widget_instance *w){return 0;}
static int menu_button_glyph_keyboard_active(short p){assert(!p);return active;}
static short menu_button_glyph_key_width(short b){return b?30:38;}
static short menu_button_glyph_compact_key_width(short b){return b?22:30;}
static void pc_menu_widget_text_bounds(long t,rectangle2d *b,short *o){assert(t>=1&&t<=3);b->x0=0;b->x1=t==2?63:small?16:21;*o=0;}
static int mcc_pause_owns(long t){return t==6;}
static short mcc_pause_key_offset(long parent,long child,short width,short back){assert(parent==6&&width==30&&back==22);return child>=3?9:-2;}
static short mcc_pause_key_button(long parent,long child){if(parent!=6)return NONE;return child==1?1:child==3?0:NONE;}
"""+function(source,'menu_functions_glyph_button')+function(source,'menu_functions_glyph_offset')+r"""
int main(void){
 struct widget_instance parent={0},b={0},back={0},a={0},accept={0};
 parent.child=&b;b.next=&back;back.next=&a;a.next=&accept;
 b.parent=back.parent=a.parent=accept.parent=&parent;
 b.definition_tag_index=1;back.definition_tag_index=2;a.definition_tag_index=3;accept.definition_tag_index=4;
 b.horizontal_offset=371;back.horizontal_offset=393;a.horizontal_offset=471;accept.horizontal_offset=493;
 assert(menu_functions_glyph_offset(&b)==-17&&menu_functions_glyph_offset(&back)==-17);
 assert(!menu_functions_glyph_offset(&a)&&!menu_functions_glyph_offset(&accept));
 active=0;assert(!menu_functions_glyph_offset(&b));active=1;
 parent.definition_tag_index=5;assert(!menu_functions_glyph_offset(&b));
 parent.definition_tag_index=0;small=1;
 names[0]="ui\\shell\\main_menu\\button_key_sm";
 names[1]="ui\\shell\\main_menu\\b_butn_sm";names[3]="ui\\shell\\main_menu\\a_butn_sm";
 b.horizontal_offset=0;back.horizontal_offset=16;a.horizontal_offset=90;accept.horizontal_offset=107;
 assert(menu_functions_glyph_offset(&b)==-2&&menu_functions_glyph_offset(&back)==-2);
 assert(menu_functions_glyph_offset(&a)==9&&menu_functions_glyph_offset(&accept)==9);
 /* The imported caps remain inside the 226-wide panel, whose key starts at 25.
    The 63-wide CANCEL label ends before Enter; SELECT remains inside the box. */
 assert(25+16-22+menu_functions_glyph_offset(&b)>=0);
 assert(back.horizontal_offset+menu_functions_glyph_offset(&back)+63+8<=a.horizontal_offset+16+menu_functions_glyph_offset(&a)-30);
 assert(25+accept.horizontal_offset+menu_functions_glyph_offset(&accept)+63<=226);
 /* Confirmation dialogs retain the unsuffixed parent name and small slots. */
 names[0]="ui\\shell\\error\\confirm_buttons";
 a.horizontal_offset=78;accept.horizontal_offset=94;
 assert(back.horizontal_offset+menu_functions_glyph_offset(&back)+63+8<=a.horizontal_offset+16+menu_functions_glyph_offset(&a)-30);
 active=0;assert(!menu_functions_glyph_offset(&a));active=1;
 parent.definition_tag_index=6;assert(menu_functions_glyph_offset(&a)==9);
 assert(menu_functions_glyph_button(&a,NONE)==0);
 assert(menu_functions_glyph_button(&b,NONE)==1);
 assert(menu_functions_glyph_button(&back,NONE)==NONE);
 assert(menu_functions_glyph_button(&a,2)==2);
 active=0;
 assert(menu_functions_glyph_button(&a,NONE)==0);
 assert(menu_functions_glyph_button(&b,NONE)==1);
 assert(!menu_functions_glyph_offset(&a)&&!menu_functions_glyph_offset(&b));
 parent.definition_tag_index=5;assert(menu_functions_glyph_button(&a,NONE)==NONE);
 return 0;
}
""")


def test_map_error_uses_the_visible_dismiss_target(tmp_path):
    draw = function((ROOT/"port/linux/game/menu_functions.c").read_text(), "menu_functions_glyph_text")
    run_c(tmp_path, (ROOT/'port/linux/include/controller_buttons.h').read_text() + r"""
#include <assert.h>
#include <string.h>
typedef int boolean;
typedef struct { short x0,y0,x1,y1; } rectangle2d;
enum { FALSE, TRUE, BUTTON_A, _error_network_server_shut_down, _error_network_connection_lost };
struct widget_instance {
    struct widget_instance *parent, *child, *focused_child;
    const char *name;
    int type, widget_is_error_dialog, horizontal_offset;
    struct { struct { short string_list_index; } text_box; } parameters;
};
#define pc_menu_tag(index) FALSE
#define menu_draw_selected_text(...) ((void)0)
#define menu_option_label(widget, bounds) FALSE
#define join4_text(...) FALSE
static int drawn, targets, available, port_message;
static boolean menu_error_prompt(rectangle2d footer, boolean message) {
    assert(footer.x0==192 && footer.x1==432 && footer.y0==310 && footer.y1==330);
    drawn++; port_message=message;
    return available;
}
static void ui_widget_port_button_target(struct widget_instance *widget, rectangle2d *bounds, short button) {
    assert(button==BUTTON_A && bounds->x0==192 && bounds->x1==432 && bounds->y0==310 && bounds->y1==330);
    targets++;
}
""" + draw + r"""
int main(void) {
    struct widget_instance root={0}, dialog={0}, text={0}, dismiss={0};
    rectangle2d bounds={245,310,445,332};
    root.widget_is_error_dialog=1;
    dialog.parent=&root; dialog.child=&text; dialog.name="dialog";
    dismiss.name="=dismiss"; dismiss.parent=&dialog; dismiss.horizontal_offset=245;
    text.type=1; text.horizontal_offset=192;
    assert(!menu_functions_glyph_text(&dismiss,&bounds,NULL) && !drawn);
    assert(!menu_functions_glyph_text(&dismiss,&bounds,&dialog) && !drawn);
    assert(!menu_functions_glyph_text(&dismiss,&bounds,&text) && drawn==1 && !targets);
    available=1;
    assert(menu_functions_glyph_text(&dismiss,&bounds,&text) && port_message && targets==1);
    text.parameters.text_box.string_list_index=_error_network_connection_lost;
    assert(menu_functions_glyph_text(&dismiss,&bounds,NULL) && !port_message && targets==2);
    return 0;
}
""")
