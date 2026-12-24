#ifndef CONTROLLER_BUTTONS_H
#define CONTROLLER_BUTTONS_H

enum controller_family
{
    CONTROLLER_UNKNOWN,
    CONTROLLER_XBOX,
    CONTROLLER_PLAYSTATION,
    CONTROLLER_SWITCH
};

enum controller_button_style
{
    CONTROLLER_XBOX_CLASSIC,
    CONTROLLER_XBOX_CLASSIC_GEMS,
    CONTROLLER_XBOX_MENU_GEMS,
    CONTROLLER_XBOX_FLAT,
    CONTROLLER_XBOX_360 = 11,
    CONTROLLER_XBOX_ONE,
    CONTROLLER_XBOX_DUKE,
    CONTROLLER_XBOX_SLIM,
    CONTROLLER_BUTTON_STYLE_COUNT
};

/* paired bumper and Start/Back settings in menu order */
static inline int controller_xbox_preset(int style)
{
    switch (style)
    {
    case CONTROLLER_XBOX_DUKE: return 0;
    case CONTROLLER_XBOX_SLIM: return 1;
    case CONTROLLER_XBOX_360: return 2;
    default: return -1;
    }
}

struct controller_device
{
    int family;
    int type;
    unsigned int instance;
    unsigned short vendor, product;
    char name[128];
};

/* Uses the same port assignment as XInput, including keyboard/pad split screen.
 * A disconnected port returns a cleared identity; no saved mapping is changed. */
void controller_device_get(short port, struct controller_device *device);
void controller_device_read(void *gamepad, struct controller_device *device);
void controller_device_update(short port, void *gamepad);
int controller_button_style_index(char const *name);
int controller_button_style_family(int style);
char const *controller_button_family_setting(int family);
int controller_button_style_for_port(short port);
int controller_menu_button_style(short port);

#endif
