#include "harness.h"
#include <string.h>
static int values[9], writes;
static char shadow_mode[16]="off";
static const char *keys[] = {"display.weapon_glow", "display.fuel_rod_lighting",
	"display.ammo_counter_lighting", "display.needler_lighting",
	"display.jackal_shield_lighting", "display.covenant_shield_lighting", "display.vehicle_lighting",
	"display.environment_fixtures", "display.flashlight_shadows"};
static long config_integer(const char *name) { return !strcmp(name, "display.shadow_resolution") ? 8192 : 0; }
int config_boolean(const char *name)
{
	int i;
	for (i = 0; i < 9; i++) if (!strcmp(keys[i], name)) return values[i];
	return 0;
}
int config_write(const char *name, const char *value)
{
	int i;
	if (!strcmp(name,"display.modern_shadows")) { snprintf(shadow_mode,sizeof(shadow_mode),"%s",value);writes++;return 1; }
	for (i = 0; i < 9; i++) if (!strcmp(keys[i], name))
	{
		values[i] = !strcmp(value, "true"); writes++; return 1;
	}
	return 0;
}

#ifndef _WIN32
#include <strings.h>
#define _stricmp strcasecmp
#endif
#define NUMBEROF(a) ((short)(sizeof(a)/sizeof((a)[0])))
#define MAXIMUM_STRINGS 32
enum {_third_person_player_choice};
static int third_person_policy(void) { return _third_person_player_choice; }
struct widget_instance {
 long definition_tag_index; short type, vertical_offset;
 struct widget_instance *parent,*child,*next,*focused_child;
 const char *name;
 boolean visible;
 union {struct {short selected_index,number_of_items;} list;} parameters;
};
struct player_profile {byte fields[8];};
#include "under_test_types.inc"
static struct {char const *name;short field;long default_value;} profile_settings[1]={{"profile.none",0,0}};
static struct player_profile *player_ui_get_edit_player_profile(void) { return NULL; }
static byte *profile_setting_field(struct player_profile *p,short f) { return p->fields+f; }
static boolean profile_setting_boolean(short f) { return FALSE; }
static boolean config_default(const char *n,char *t,unsigned int size) { snprintf(t,size,"%s",!strcmp(n,"display.modern_shadows")?"off":"false");return TRUE; }
static boolean config_text(const char *n,char *t,unsigned int size) { snprintf(t,size,"%s",!strcmp(n,"display.modern_shadows")?shadow_mode:config_boolean(n)?"true":"false");return TRUE; }
static void platform_log(const char *format,...) {}
static int player_link_needed_master(void) { return -1; }
static int player_link_begin(int master) { return 0; }
static void player_link_unlink(void) {}
static struct pc_menu_setting group_setting={7,"lighting.weapon_glow",2,{"false","true"},NONE};
static struct pc_menu_setting vehicle_setting={8,"display.vehicle_lighting",2,{"false","true"},NONE};
static struct pc_menu_setting shadow_setting={9,"display.modern_shadows",3,{"off","hard","soft"},NONE};
static struct pc_menu_setting sun_setting={10,"display.environment_sun",2,{"true","false"},NONE};
static struct pc_menu_setting resolution_setting={11,"display.shadow_resolution",5,{"128","256","512","1024","2048"},NONE};
static struct pc_menu_setting *pc_menu_setting_get(long i)
{
	switch (i)
	{
	case 7: return &group_setting;
	case 8: return &vehicle_setting;
	case 9: return &shadow_setting;
	case 10: return &sun_setting;
	case 11: return &resolution_setting;
	default: return NULL;
	}
}
static boolean main_menu_is_active(void) { return FALSE; }
#define ui_widget_port_going_back() FALSE
static struct pc_menu_setting *pc_menu_setting_kept(char const *name) { return NULL; }
static boolean network_game_is_active(void) { return FALSE; }
static void main_goto_main_menu(void) { CHECK(0,"lighting must not reload the frontend"); }
static int soft_available=1;
static int modern_shadows_soft_available(void) { return soft_available; }
struct halo_menu_widget { const char *setting, *strings, *values; };
#define allocate(size) calloc(1, size)
#define platform_audio_devices(recording,names,max) 0
#define platform_window_sizes(widths,heights,max) 0
#define platform_display_resolutions(widths,heights,max) 0
#define pc_menu_custom_reticle_size(value,label,size) 0
#define pc_menu_custom_draw_distance(value,size) 0
#include "under_test.inc"

static void check_amd_shadow_menu(void)
{
 struct halo_menu_widget source={"display.modern_shadows",
#include "spinner.inc"
 };
 struct widget_instance spinner={0};
 const char *labels[MAXIMUM_STRINGS], *values[MAXIMUM_STRINGS];
 int before=writes;
 soft_available=0;
 CHECK(spinner_split(&source,FALSE,labels)==2 && spinner_split(&source,TRUE,values)==2,
       "AMD offers only two shadow modes");
 CHECK(!strcmp(labels[0],"CLASSIC") && !strcmp(values[0],"off") &&
       !strcmp(labels[1],"MODERN HARD") && !strcmp(values[1],"hard"),"AMD labels match their values");
 spinner.definition_tag_index=9;
 shadow_setting.value_count=spinner.parameters.list.number_of_items=2;
 strcpy(shadow_mode,"soft");
 CHECK(setting_load(&spinner) && spinner.parameters.list.selected_index==1,"saved Soft displays Hard on AMD");
 CHECK(setting_save(&spinner) && setting_changed_save(&spinner,&shadow_setting) &&
       writes==before && !strcmp(shadow_mode,"soft"),"unchanged OK preserves Soft");
 spinner.parameters.list.selected_index=0;
 CHECK(setting_changed_save(&spinner,&shadow_setting) && !strcmp(shadow_mode,"off"),"explicit Classic saves");
 soft_available=1;
 CHECK(spinner_split(&source,FALSE,labels)==3 && spinner_split(&source,TRUE,values)==3 &&
       !strcmp(labels[2],"MODERN SOFT") && !strcmp(values[2],"soft"),"other GPUs retain both Soft filters");
}
static void check_shadow_rows(void)
{
	static const char *names[] = {"op_modern_shadows", "op_shadow_resolution", "op_soft_shadow_filter", "op_environment_sun",
		"op_environment_distant_sun", "op_sun_colour_tint", "op_sun_shadow_detail_range",
		"op_near_shadow_filter", "op_fixture_shadows", "op_flashlight_extra_slot", "button_bar"};
	struct widget_instance list = {0}, rows[NUMBEROF(names)] = {0}, mode = {0}, sun = {0};
	int i, m, toggle, writes_before = writes;
	list.child = rows;
	for (i = 0; i < NUMBEROF(names); i++)
	{
		rows[i].name = names[i];
		rows[i].visible = TRUE;
		rows[i].vertical_offset = i == NUMBEROF(names)-1 ? 414 : 73 + 29*i;
		if (i+1 < NUMBEROF(names)) rows[i].next = &rows[i+1];
	}
	rows[0].child = &mode;
	mode.name = "modern_shadows_spinner";
	mode.parent = &rows[0];
	mode.definition_tag_index = 9;
	rows[3].child = &sun;
	sun.name = "environment_sun_spinner";
	sun.parent = &rows[3];
	sun.definition_tag_index = 10;
	for (m = 0; m < 3; m++)
	{
		mode.parameters.list.selected_index = m;
		for (toggle = 0; toggle < 3; toggle++)
		{
			int off = toggle == 1, top = 73;
			sun.parameters.list.selected_index = off;
			list.focused_child = &rows[5];
			list.parameters.list.selected_index = 5;
			shadow_rows_show(&list);
			for (i = 0; i < NUMBEROF(names)-1; i++)
			{
				int visible = i == 2 ? m == 2 : i < 2 || (m && (i == 3 || i > 6 || !off));
				CHECK(rows[i].visible == visible, "rows follow pending shadow mode and sun choices");
				if (visible)
				{
					CHECK(rows[i].vertical_offset == top, "visible rows use their normal spacing");
					top += 29;
				}
			}
			i = !m ? 0 : off ? 3 : 5;
			CHECK(list.focused_child == &rows[i] && list.parameters.list.selected_index == i,
				"hiding the focused option selects its visible parent setting");
			CHECK(rows[10].visible && rows[10].vertical_offset == 414, "buttons keep their position");
			list.focused_child = &rows[2];
			list.parameters.list.selected_index = 2;
			shadow_rows_show(&list);
			CHECK(list.focused_child == &rows[m == 2 ? 2 : 0], "a hidden filter returns focus to Shadow Mode");
		}
	}
	CHECK(writes == writes_before, "switching visible settings preserves saved values");
}
int main(int argc, char **argv)
{
	char text[32];
	int i;
	struct widget_instance spinner;
	(void)argc; (void)argv;
	check_shadow_rows();
	for (i=0;i<4;i++) {
		values[7]=i&1; values[8]=(i&2)!=0;
		CHECK(lighting_menu_text("lighting.fixture_shadows", text, sizeof(text), 0) &&
			!strcmp(text,i?"true":"false"),"load both legacy fixture and beam preferences");
	}
	CHECK(lighting_menu_write("lighting.fixture_shadows","false") && !values[7] && !values[8],"Off disables fixtures and beam");
	CHECK(lighting_menu_write("lighting.fixture_shadows","true") && values[7] && values[8],"On enables fixtures and beam");
	writes=0;
	CHECK(setting_text("display.shadow_resolution", text, sizeof(text), FALSE) && !strcmp(text, "4096"),
		"an oversized config value reads back as the supported maximum");
	memset(&spinner, 0, sizeof(spinner));
	spinner.definition_tag_index = 11;
	spinner.type = 2;
	spinner.parameters.list.number_of_items = resolution_setting.value_count;
	CHECK(setting_load(&spinner) && spinner.parameters.list.selected_index == 4,
		"the last available shadow resolution is 2048");
	CHECK(setting_changed_save(&spinner, &resolution_setting) && !writes,
		"OK without changing the resolution preserves a higher configured value");
	CHECK(lighting_menu_text("display.unknown", text, sizeof(text), 0) == -1,
		"unrelated controls keep their normal route");
	values[2] = 1;
	CHECK(lighting_menu_text("lighting.weapon_glow", text, sizeof(text), 0) == 1 && !strcmp(text, "true"),
		"any explicitly enabled member is shown as ON");
	CHECK(!lighting_menu_write("lighting.weapon_glow", "custom") && !writes, "CUSTOM is not a valid selection");
	CHECK(lighting_menu_text("lighting.weapon_glow", text, sizeof(text), 1) && !strcmp(text, "false") && !writes,
		"defaults are staged without applying before Save");
	CHECK(values[2] && !values[0], "cancelling staged defaults preserves old preferences");
	CHECK(lighting_menu_write("lighting.weapon_glow", "false"), "save off");
	for (i = 0; i < 4; i++) CHECK(!values[i], "off disables every member");
	CHECK(lighting_menu_write("lighting.weapon_glow", "true"), "save on");
	CHECK(lighting_menu_text("lighting.weapon_glow", text, sizeof(text), 0) && !strcmp(text, "true"),
		"reopening reflects saved group");
	CHECK(!values[4] && !values[5], "weapon group does not change shields");
	CHECK(lighting_menu_write("lighting.shield_emitters", "true") && values[4] && values[5], "shield group");
	CHECK(!lighting_menu_write("lighting.weapon_glow", "invalid"), "invalid values do not write");
	memset(&spinner,0,sizeof(spinner));spinner.definition_tag_index=7;spinner.type=2;
	spinner.parameters.list.number_of_items=2;
	values[0]=values[1]=values[3]=0;values[2]=1;writes=0;
	CHECK(setting_load(&spinner)&&spinner.parameters.list.selected_index==1,"menu has only OFF and ON");
	spinner.parameters.list.selected_index=1;
	CHECK(!writes&&values[0]==0,"changing spinner is staged");
	CHECK(setting_load(&spinner)&&spinner.parameters.list.selected_index==1&&!writes,"Cancel/reopen discards staged choice");
	CHECK(setting_default_show(&spinner,&group_setting)&&spinner.parameters.list.selected_index==0&&!writes,"Defaults stages OFF without writes");
	CHECK(setting_load(&spinner)&&spinner.parameters.list.selected_index==1&&!writes,"Cancel after Defaults preserves preferences");
	spinner.parameters.list.selected_index=0;
	CHECK(setting_changed_save(&spinner,&group_setting)&&writes==4,"Save writes all four group members");
	CHECK(setting_load(&spinner)&&spinner.parameters.list.selected_index==0,"reopened menu reads persisted OFF members");
	spinner.parameters.list.selected_index=1;
	CHECK(setting_save(&spinner)&&writes==8,"alternate save handler enables group");
	CHECK(setting_default_show(&spinner,&group_setting)&&setting_save(&spinner)&&writes==12,"alternate save handler applies grouped defaults");
	for(i=0;i<4;i++)CHECK(!values[i],"all weapon members default OFF");
	CHECK(values[4]&&values[5],"weapon defaults do not alter another group");
	spinner.definition_tag_index=8;spinner.parameters.list.number_of_items=2;
	CHECK(setting_load(&spinner)&&spinner.parameters.list.selected_index==0,"vehicle toggle defaults off independently");
	spinner.parameters.list.selected_index=1;
	CHECK(!values[6]&&setting_load(&spinner)&&spinner.parameters.list.selected_index==0,"Cancel discards staged vehicle lighting");
	spinner.parameters.list.selected_index=1;
	CHECK(setting_changed_save(&spinner,&vehicle_setting)&&values[6],"Save enables standalone vehicle lighting");
	CHECK(setting_load(&spinner)&&spinner.parameters.list.selected_index==1,"reopen retains standalone selection");
	CHECK(lighting_menu_write("lighting.weapon_glow","false")&&values[6],"Weapon Glow leaves vehicle lighting untouched");
	CHECK(setting_default_show(&spinner,&vehicle_setting)&&values[6],"Defaults stages vehicle lighting without writing");
	CHECK(setting_load(&spinner)&&spinner.parameters.list.selected_index==1,"Cancel defaults preserves vehicle lighting");
	CHECK(setting_default_show(&spinner,&vehicle_setting)&&setting_save(&spinner)&&!values[6],"Save defaults disables vehicle lighting");
	spinner.definition_tag_index=9;spinner.parameters.list.number_of_items=3;
	CHECK(setting_load(&spinner)&&spinner.parameters.list.selected_index==0,"modern shadows default off");
	for(i=1;i<=2;i++) {
		int before=writes;
		spinner.parameters.list.selected_index=(short)i;
		CHECK(setting_load(&spinner)&&spinner.parameters.list.selected_index==i-1&&writes==before,"Cancel discards shadow edit");
		spinner.parameters.list.selected_index=(short)i;
		CHECK(setting_changed_save(&spinner,&shadow_setting)&&writes==before+1,"Save writes selected shadow mode only");
		CHECK(setting_load(&spinner)&&spinner.parameters.list.selected_index==i,"reopen retains shadow mode");
	}
	CHECK(!values[6]&&!values[0]&&values[4],"shadow changes do not enable light categories");
	CHECK(setting_default_show(&spinner,&shadow_setting)&&!strcmp(shadow_mode,"soft"),"shadow defaults are staged");
	CHECK(setting_load(&spinner)&&spinner.parameters.list.selected_index==2,"Cancel defaults retains saved Soft");
	CHECK(setting_default_show(&spinner,&shadow_setting)&&setting_changed_save(&spinner,&shadow_setting)&&!strcmp(shadow_mode,"off"),"Save defaults restores Off");
	check_amd_shadow_menu();
	return 0;
}
