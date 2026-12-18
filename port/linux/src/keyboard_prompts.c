/* Keyboard ownership follows XInput's port assignment, independently of ui.map.
 * Only port zero receives keyboard input; another player's pad cannot steal it. */
#include "keyboard_prompts.h"
#include "port_config.h"
#include <string.h>

static unsigned char previous_keys[512];
static unsigned char pad_buttons[4];
static int connected_ports[4];
static int keyboard_active;
static int previous_mouse;

void keyboard_prompt_pad(short port, unsigned char buttons, int connected)
{
    if (port < 0 || port >= 4) return;
    connected_ports[port] = connected;
    pad_buttons[port] = buttons;
}

void keyboard_prompt_keyboard(int connected)
{
    keyboard_active = connected;
}

/* an external keyboard or mouse takes over from touch */
void keyboard_prompt_keys(unsigned char const *keys, unsigned int count, int mouse)
{
    unsigned int i;
    if ((mouse & 0x100) || (mouse & ~previous_mouse & 0xff)) keyboard_active = 1;
    previous_mouse = mouse;
    if (count > sizeof(previous_keys)) count = sizeof(previous_keys);
    for (i = 0; i < count; i++)
    {
        if (keys[i] && !previous_keys[i]) keyboard_active = 1;
        previous_keys[i] = keys[i];
    }
}

void keyboard_prompt_touch(void)
{
    keyboard_active = 0;
}

int keyboard_prompt_active(short port)
{
    return port == 0 && !connected_ports[port] && keyboard_active;
}

int keyboard_prompt_pad_connected(short port)
{
    return port >= 0 && port < 4 && connected_ports[port];
}

/* only physical controller presses can activate menu shortcuts */
int keyboard_prompt_pad_button(short port, short button)
{
    return keyboard_prompt_pad_connected(port) && button >= 0 && button < 8 &&
        (pad_buttons[port] & (1 << button));
}

int keyboard_prompt_enabled(short port)
{
    if (port < 0 || port >= 4) return 0;
    if (!config_boolean("input.auto_button_detection"))
        return !strcmp(config_string("display.hud_button_style"), "keyboard");
    return config_boolean("display.keyboard_glyphs") && keyboard_prompt_active(port);
}
