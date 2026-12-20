#include "harness.h"
#include "enums.inc"
/* The shield effects of a network game (port/linux/game/network_host_policy.c):
the host's choice for every machine, read from network.shield_effects, or
"players", each machine's own settings; the host's message a client takes,
checked whole. */
typedef unsigned short word;
typedef word message_header;
#define GET_MESSAGE_TYPE(message) (((message) >> 2) & 3)
enum { _distributed_to_clients_reliably };
struct distributed_message_header { message_header header; byte type; byte count; long game_time; };
struct distributed_riding_latched { real damage_speed, teleport_step, moved_alone, air_grip; word look_carry, cabin_grace; };
static char const *setting = "stock";
static unsigned long changes = 1;
static short connection = _game_connection_local;
static boolean unreliable;
static boolean coop;
static boolean network_coop_active(void){return coop;}
static boolean allow;
static int look_reads;
int config_boolean(char const *name)
{
 if(strcmp(name,"network.allow_shield_look")) return 0;
 look_reads++;
 return allow;
}
char const *config_string(char const *name){(void)name;return setting;}
unsigned long config_changes(void){return changes;}
static short game_connection(void){return connection;}
static boolean game_in_progress(void){return TRUE;}
static boolean main_menu_is_active(void){return FALSE;}
static boolean network_connection_last_read_was_unreliable(void){return unreliable;}
static short vehicle_riding_map(void){return NONE;}
static void vehicle_riding_map_received(short map){(void)map;}
static void vehicle_riding_latched_get(struct distributed_riding_latched *out){memset(out,0,sizeof(*out));}
static void vehicle_riding_latched_received(struct distributed_riding_latched const *in){(void)in;}
static void vehicle_riding_latched_forget(void){}
static word wire[6];
static int broadcasts, ready;
static void distributed_send(void *data,byte type,int count,word size,int destination)
{
 struct distributed_message_header header = { 2<<2, type, (byte)count, 0 };
 if(type!=_distributed_message_shield_look || size!=sizeof(wire)) return;
 memcpy(wire,data,size);
 memcpy(wire,&header,sizeof(header));
 if(destination==_distributed_to_clients_reliably) broadcasts++;
}
static void distributed_send_to_machine_reliably(long machine,void *data,byte type,int count,word size)
{
 if(machine==7 && type==_distributed_message_shield_look) ready++;
 distributed_send(data,type,count,size,NONE);
}
#include "under_test.inc"

/* the host's message, as host_policy_send_word makes it, from the host's stream */
static struct host_policy_word_message message_of(word effects)
{
 struct host_policy_word_message message;
 memset(&message,0,sizeof(message));
 message.header.header=2<<2;message.header.type=_distributed_message_shield_effects;message.header.count=1;
 message.value=effects;
 return message;
}

static void take(struct host_policy_word_message message)
{
 network_host_policy_handle_message(NONE,(word const *)&message,sizeof(message));
}

int main(int argc,char **argv)
{
 const char *case_name=argc>1?argv[1]:"";
 CASE("offline") {
  setting="light_show";changes++;
  CHECK(network_shield_effects()==NONE,"offline: each player's own settings");
 } else CASE("host") {
  connection=_game_connection_network_server;
  setting="stock";changes++;
  CHECK(network_shield_effects()==_shield_effects_stock,"the default: stock, for everyone");
  setting="light_show_overshield";changes++;
  CHECK(network_shield_effects()==_shield_effects_light_show_overshield,"the host's choice");
  setting="players";changes++;
  CHECK(network_shield_effects()==NONE,"players: the host draws its own settings'");
  setting="nonsense";changes++;
  CHECK(network_shield_effects()==_shield_effects_stock,"an unknown value: stock");
 } else CASE("client") {
  connection=_game_connection_network_client;
  network_host_policy_reset();
  CHECK(network_shield_effects()==_shield_effects_stock,"stock until the host's choice arrives");
  take(message_of(_shield_effects_glow));
  CHECK(network_shield_effects()==_shield_effects_glow,"the host's choice");
  take(message_of(_shield_effects_players));
  CHECK(network_shield_effects()==NONE,"players: the client draws its own settings'");
 } else CASE("client_untrusted") {
  struct host_policy_word_message message;
  connection=_game_connection_network_client;
  network_host_policy_reset();
  take(message_of(_shield_effects_glow));
  take(message_of(NUMBER_OF_SHIELD_EFFECTS));
  CHECK(network_shield_effects()==_shield_effects_glow,"a value past the last refused");
  message=message_of(_shield_effects_players);message.reserved=1;take(message);
  CHECK(network_shield_effects()==_shield_effects_glow,"reserved bytes set refused");
  unreliable=TRUE;take(message_of(_shield_effects_players));unreliable=FALSE;
  CHECK(network_shield_effects()==_shield_effects_glow,"an unreliable read refused");
  message=message_of(_shield_effects_players);
  network_host_policy_handle_message(3,(word const *)&message,sizeof(message));
  CHECK(network_shield_effects()==_shield_effects_glow,"another machine than the host refused");
 } else CASE("look") {
  network_host_policy_reset();
  CHECK(network_shield_look_allowed(),"offline campaign uses the display setting");
  connection=_game_connection_network_server;
  setting="players";changes++;
  CHECK(!network_shield_look_allowed(),"players for glow must not enable enhanced shields");
  network_host_policy_update();
  CHECK(broadcasts==1,"initial policy missing");
  allow=TRUE;changes++;
  CHECK(network_shield_look_allowed(),"host did not allow local choice");
  network_host_policy_update();
  network_host_policy_update();
  CHECK(broadcasts==2,"send on change only");
  memset(wire,0,sizeof(wire));
  network_host_policy_send(7);
  CHECK(look_reads==2,"host should read the setting once per change");
  CHECK(ready==1 && network_host_policy_handles_message(wire,sizeof(wire)),"late join missing");
  connection=_game_connection_network_client;
  CHECK(!network_shield_look_allowed(),"client trusted local server setting before receipt");
  allow=FALSE;changes++;
  network_host_policy_handle_message(NONE,wire,sizeof(wire));
  CHECK(network_shield_look_allowed(),"client did not receive permission");
  connection=_game_connection_network_server;
  network_host_policy_update();
  connection=_game_connection_network_client;
  network_host_policy_handle_message(NONE,wire,sizeof(wire));
  CHECK(!network_shield_look_allowed(),"withdrawn permission survived");
  coop=TRUE;
  CHECK(network_shield_look_allowed(),"co-op client blocked");
  connection=_game_connection_network_server;
  CHECK(network_shield_look_allowed(),"co-op host blocked");
 } else CASE("look_untrusted") {
  struct host_policy_word_message m=message_of(1);
  connection=_game_connection_network_client;
  m.header.type=_distributed_message_shield_look;
  network_host_policy_handle_message(2,(word *)&m,sizeof(m));
  unreliable=TRUE;take(m);unreliable=FALSE;
  network_host_policy_handle_message(NONE,(word *)&m,sizeof(m)-1);
  m.reserved=1;take(m);m.reserved=0;
  m.header.count=2;take(m);m.header.count=1;
  m.value=2;take(m);
  CHECK(!network_shield_look_allowed(),"client accepted an invalid permission");
  m.value=1;take(m);
  CHECK(network_shield_look_allowed(),"valid permission rejected");
  network_host_policy_reset();
  CHECK(!network_shield_look_allowed(),"permission survived a new session");
 } else CASE("coop") {
  /* an online co-op game: each player's own, whatever the host chose */
  connection=_game_connection_network_server;
  setting="light_show_overshield";changes++;
  coop=TRUE;
  CHECK(network_shield_effects()==NONE,"co-op host: each player's own");
  connection=_game_connection_network_client;
  network_host_policy_reset();
  take(message_of(_shield_effects_glow));
  CHECK(network_shield_effects()==NONE,"co-op client: each player's own");
  coop=FALSE;
  CHECK(network_shield_effects()==_shield_effects_glow,"not co-op: the host's choice");
 } else return 2;
 return 0;
}
