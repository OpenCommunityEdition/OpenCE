#include "harness.h"
static unsigned long generation;
static int enabled, reads, change_at, fixture_bits = -1;
unsigned long config_changes(void) { return generation; }
int config_boolean(const char *name)
{
 reads++;if(reads==change_at){enabled=1;generation++;}
 if(fixture_bits>=0 && !strcmp(name,"display.environment_fixtures")) return fixture_bits&1;
 if(fixture_bits>=0 && !strcmp(name,"display.flashlight_shadows")) return (fixture_bits&2)!=0;
 return enabled;
}
#include "under_test.inc"
int main(int argc,char **argv)
{
 unsigned int i, count = sizeof(preferences) / sizeof(preferences[0]);int before;
 CHECK(!lighting_config_boolean("display.plasma_lighting"),"initial zero generation loads off defaults");
 before=reads;
 for(i=0;i<10000;i++) CHECK(!lighting_config_boolean(preferences[i%count].name),"cached value remains off");
 CHECK(reads==before,"ordinary reads do not reenter general configuration");
 enabled=1;generation++;
 for(i=0;i<count;i++) CHECK(lighting_config_boolean(preferences[i].name),"apply refreshes every related preference");
 CHECK(reads==before+(int)count,"one refresh for a settings generation");
 enabled=0;generation++;
 CHECK(!lighting_config_boolean("display.vehicle_lighting"),"defaults/disable is visible immediately");
 before=reads;CHECK(!lighting_config_boolean("unrelated.setting")&&reads==before+1,"unknown names retain ordinary lookup behavior");
 generation++;change_at=reads+2;
 CHECK(!lighting_config_boolean("display.plasma_lighting"),"first value was read before intervening change");
 CHECK(lighting_config_boolean("display.plasma_lighting"),"intervening change cannot leave a stale value cached");
 for(fixture_bits=0;fixture_bits<4;fixture_bits++) {
  generation++;
  CHECK(lighting_fixture_shadows_enabled()==(fixture_bits!=0),"both render paths honour either saved preference");
 }
 return 0;
}
