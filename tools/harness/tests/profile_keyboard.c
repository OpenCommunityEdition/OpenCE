/* Real virtual keyboard exits and keyboard mapping over an in-memory name. */
#include "harness.h"
#include <wchar.h>
typedef unsigned short word;
typedef int BOOL;
typedef unsigned char BYTE;
typedef short SHORT;
typedef struct { short y0, x0, y1, x1; } rectangle2d;
#include "config.inc"
static int navigation = TRUE;
static int xbox_style;
#define menu_xbox_prompts() xbox_style
#define NUMBEROF(a) (sizeof(a) / sizeof((a)[0]))
#define menu_join_controller(player) (navigation ? 0 : NONE)
#define set_rectangle2d(r,l,t,h,b) (*(r)=(rectangle2d){(t),(l),(b),(h)})

struct platform_input_state { unsigned char keys[TEST_SCANCODE_COUNT], mouse_buttons[8]; BOOL mouse_released, menus; };
#define SDL_SCANCODE_COUNT TEST_SCANCODE_COUNT
#define console_is_active() FALSE
#define network_chat_typing() FALSE
static boolean choosing_map, community, dialog;
#define menu_community_dialog() dialog
#define ui_widget_community_maps_active() community
#define ui_widget_map_selection_active() choosing_map
#define platform_screen_keyboard(show, password) ((void)0)
typedef struct { unsigned short wButtons; BYTE bAnalogButtons[8]; SHORT sThumbLX, sThumbLY; } XINPUT_GAMEPAD;
#define SDL_BUTTON_X1 4
static BOOL text_typing, text_typing_enter_armed, text_typing_keyboard, text_typing_field;
static struct { boolean active, shift_active, caps_active, symbols_active;
    void *keyboard; short row, column; word buffer_size; short last_event, last_key,
    number_of_event_repeats, caption_index; boolean last_exit_saved_text, first_key_replaces_buffer;
    wchar_t *text_buffer, *cursor; unsigned long time_of_last_event;
    long caret_bitmap_index; wchar_t saved_text[MAXIMUM_VIRTUAL_KEYBOARD_SAVED_TEXT_LENGTH];
} virtual_keyboard_globals;
static boolean unique = TRUE, clean = TRUE, keyboard_available = TRUE;
static int processed, errors;
#define VIRTUAL_KEYBOARD_TAG 1
#define BITMAP_GROUP_TAG 2
#define tag_loaded(group, name) (keyboard_available ? 0 : NONE)
#define virtual_keyboard_definition_get(index) ((void *)1)
#define error(...) ((void)0)
#define _error_already_a_saved_game_file_with_that_name 1
#define _error_cannot_create_saved_game_file_with_empty_name 2
#define display_error(...) (++errors)
#define player_name_clean(buffer, count) (clean)
#define saved_game_file_name_unique(buffer) (unique)
#define event_manager_flush() ((void)0)
#define ui_play_audio_feedback_sound(sound) ((void)0)
#define system_milliseconds() 0UL
#define ustrlen wcslen
#define ustrncpy wcsncpy
#define ustrcmp wcscmp
#define ustrcpy wcscpy
#define csmemset memset
#define csmemmove memmove
#define MIN(a,b) ((a)<(b)?(a):(b))
#define virtual_keyboard_backspace() ((void)0)
#define virtual_keyboard_free_space_in_text_buffer() 0
#define virtual_keyboard_get_current_character() L'a'
static void virtual_keyboard_process_internal(void) { ++processed; }
static boolean virtual_keyboard_cancel(void);
#include "under_test.inc"

static void launch(wchar_t *name, short caption)
{
    CHECK(virtual_keyboard_initialize(), "keyboard initialization failed");
    CHECK(virtual_keyboard_launch(name, 12 * sizeof(wchar_t), caption), "keyboard launch failed");
    CHECK(text_typing, "launch did not immediately enable typing");
    /* The old code enabled typing only when the active keyboard processed. */
    virtual_keyboard_process();
    CHECK(text_typing && virtual_keyboard_globals.active, "keyboard did not own typing");
    struct platform_input_state input = {0}; XINPUT_GAMEPAD pad = {0};
    keyboard_gamepad(&input, &pad); /* let go of the Enter that opened it */
    input.keys[SDL_SCANCODE_RETURN] = 1;
    keyboard_gamepad(&input, &pad);
    CHECK(pad.wButtons & XINPUT_GAMEPAD_START, "typing Enter stopped choosing Done");
    CHECK(!pad.bAnalogButtons[XINPUT_GAMEPAD_A], "typing Enter selected a character");
}

static void ordinary_input(void)
{
    struct platform_input_state input = {0}; XINPUT_GAMEPAD pad = {0};
    CHECK(!virtual_keyboard_globals.active, "keyboard remained active");
    CHECK(!text_typing, "closed keyboard left typing mode enabled");
    input.keys[SDL_SCANCODE_RETURN] = 1;
    input.keys[SDL_SCANCODE_W] = 1;
    keyboard_gamepad(&input, &pad);
    CHECK(pad.bAnalogButtons[XINPUT_GAMEPAD_A] && !(pad.wButtons & XINPUT_GAMEPAD_START),
        "menu Enter was not A after closing keyboard");
    CHECK(pad.sThumbLY == 32767, "keyboard movement still suppressed");
    memset(&pad, 0, sizeof(pad)); input.keys[SDL_SCANCODE_RETURN] = 0;
    input.keys[SDL_SCANCODE_KP_ENTER] = 1;
    keyboard_gamepad(&input, &pad);
    CHECK(pad.bAnalogButtons[XINPUT_GAMEPAD_A] && !(pad.wButtons & XINPUT_GAMEPAD_START),
        "numpad Enter was not A");
}

int main(int argc, char **argv)
{
    const char *case_name = argc > 1 ? argv[1] : "";
    wchar_t name[12] = L"Probe";
    short caption = FIRST_VIRTUAL_KEYBOARD_CAPTION_STRING_INDEX;

    if (!strcmp(case_name, "gametype-entry")) caption = 9;
    if (!strcmp(case_name, "rename-entry")) caption = 10;
    launch(name, caption);
    if (!strcmp(case_name, "name-entry") || !strcmp(case_name, "gametype-entry") || !strcmp(case_name, "rename-entry"))
    {
        rectangle2d keys[64];
        int n = virtual_keyboard_target_rectangles(keys, 64);
        CHECK(n == NUMBER_OF_VIRTUAL_KEYS + 4, "missing controller shortcuts");
        CHECK(virtual_keyboard_target_rectangles(keys, 1) == 1, "capacity ignored");
        for (int i = 0; i < n; i++)
        {
            rectangle2d a = keys[i];
            CHECK(a.x0 >= 0 && a.x1 <= 640 && a.y0 >= 0 && a.y1 <= 480 &&
                a.x0 < a.x1 && a.y0 < a.y1, "invalid target %d", i);
            for (int j = 0; j < i; j++)
            {
                rectangle2d b = keys[j];
                CHECK(a.x1 <= b.x0 || b.x1 <= a.x0 || a.y1 <= b.y0 || b.y1 <= a.y0,
                    "targets %d and %d overlap", i, j);
            }
        }
        CHECK(virtual_keyboard_click(480, 367, NULL) && virtual_keyboard_globals.cursor == name + 4,
            "left bumper missed");
        CHECK(virtual_keyboard_click(543, 367, NULL) && virtual_keyboard_globals.cursor == name + 5,
            "right bumper missed");
        CHECK(virtual_keyboard_click(190, 427, NULL) && virtual_keyboard_globals.shift_active,
            "Shift shortcut missed");
        CHECK(virtual_keyboard_click(440, 427, NULL) && virtual_keyboard_globals.active,
            "Select finished instead of pressing the focused key");
        CHECK(virtual_keyboard_click(580, 427, NULL) && !virtual_keyboard_globals.active, "Back missed");
        launch(name, caption);
        xbox_style = TRUE;
        CHECK(virtual_keyboard_click(190, 427, NULL) && virtual_keyboard_globals.shift_active,
            "Xbox Shift shortcut missed");
        CHECK(virtual_keyboard_click(480, 367, NULL), "Xbox left bumper missed");
        CHECK(virtual_keyboard_click(580, 427, NULL) && virtual_keyboard_globals.active,
            "Xbox Select did not press the focused key");
        CHECK(virtual_keyboard_click(440, 427, NULL) && !virtual_keyboard_globals.active,
            "Xbox Back missed");
        launch(name, caption);
        navigation = FALSE;
        CHECK(virtual_keyboard_click(445, 427, NULL) && !virtual_keyboard_globals.active &&
            !virtual_keyboard_globals.last_exit_saved_text, "Xbox keyboard Back did not cancel");
        launch(name, caption);
        xbox_style = FALSE;
        CHECK(virtual_keyboard_target_rectangles(keys, 64) == NUMBER_OF_VIRTUAL_KEYS + 2,
            "hidden shortcuts still active");
        CHECK(virtual_keyboard_click(120, 277, NULL) && virtual_keyboard_globals.caps_active,
            "Caps Lock did not latch");
        CHECK(virtual_keyboard_click(120, 318, NULL) && virtual_keyboard_globals.symbols_active &&
            virtual_keyboard_globals.caps_active, "Symbols lost Caps Lock");
        CHECK(virtual_keyboard_click(120, 277, NULL) && !virtual_keyboard_globals.caps_active &&
            virtual_keyboard_globals.symbols_active, "Caps Lock cleared Symbols");
        CHECK(!virtual_keyboard_click(509, 427, NULL) && !virtual_keyboard_click(445, 414, NULL),
            "empty space beside the keyboard buttons activated a shortcut");
        CHECK(virtual_keyboard_click(574, 427, NULL) && !virtual_keyboard_globals.active &&
            !virtual_keyboard_globals.last_exit_saved_text, "keyboard Back did not cancel");
        launch(name, caption);
        CHECK(virtual_keyboard_click(445, 427, NULL) && virtual_keyboard_globals.last_exit_saved_text,
            "Done missed");
    }
    else CASE("original-keyboard")
    {
        rectangle2d keys[64];
        keyboard_available = FALSE; /* No PC header bitmap in this menu. */
        CHECK(virtual_keyboard_target_rectangles(keys, 64) == NUMBER_OF_VIRTUAL_KEYS + 2,
            "PC shortcuts exposed without the PC menu art");
        CHECK(virtual_keyboard_click(400, 425, NULL) && !virtual_keyboard_globals.last_exit_saved_text,
            "original Back legend did not cancel");
    }
    else CASE("done") { virtual_keyboard_select(); CHECK(virtual_keyboard_globals.last_exit_saved_text, "Done lost the name"); }
    else CASE("cancel") { wcscpy(name, L"Changed"); virtual_keyboard_cancel(); CHECK(!wcscmp(name,L"Probe"), "cancel did not restore name"); }
    else CASE("external-close") { virtual_keyboard_close(); }
    else CASE("dispose") { virtual_keyboard_dispose(); }
    else CASE("initialize") { virtual_keyboard_initialize(); }
    else CASE("invalid-name") { clean = FALSE; virtual_keyboard_select(); CHECK(errors==1 && !virtual_keyboard_globals.last_exit_saved_text, "invalid name accepted"); }
    else CASE("duplicate-name") { unique = FALSE; wcscpy(name,L"Other"); virtual_keyboard_select(); CHECK(errors==1 && !virtual_keyboard_globals.last_exit_saved_text, "duplicate name accepted"); }
    else CASE("field-owner")
    {
        platform_text_field(TRUE, FALSE); virtual_keyboard_select();
        CHECK(!virtual_keyboard_globals.active && text_typing, "closing keyboard cleared text field ownership");
        platform_text_field(FALSE, FALSE);
    }
    else CASE("reopen")
    {
        for (int i=0; i<20; ++i) { virtual_keyboard_select(); ordinary_input(); launch(name, caption); }
        virtual_keyboard_cancel();
    }
    else CASE("launch-failure")
    {
        virtual_keyboard_dispose(); keyboard_available=FALSE; virtual_keyboard_initialize();
        CHECK(!virtual_keyboard_launch(name,sizeof(name),8), "missing keyboard launched");
    }
    else CASE("map-tabs")
    {
        struct platform_input_state input = { .menus = TRUE };
        XINPUT_GAMEPAD pad = {0};
        int keys[] = { SDL_SCANCODE_Q, SDL_SCANCODE_E, SDL_SCANCODE_Z, SDL_SCANCODE_C };
        int buttons[] = { XINPUT_GAMEPAD_WHITE, XINPUT_GAMEPAD_BLACK, XINPUT_GAMEPAD_LEFT_TRIGGER,
            XINPUT_GAMEPAD_RIGHT_TRIGGER };
        int i;

        virtual_keyboard_cancel();
        choosing_map = TRUE;
        for (i = 0; i < 4; i++)
        {
            input.keys[keys[i]] = 1;
            keyboard_gamepad(&input, &pad);
            CHECK(pad.bAnalogButtons[buttons[i]] && !pad.bAnalogButtons[XINPUT_GAMEPAD_X],
                "key %d did not operate its tab", i);
            input.keys[keys[i]] = 0;
            memset(&pad, 0, sizeof(pad));
        }
        input.keys[SDL_SCANCODE_SLASH] = input.keys[SDL_SCANCODE_D] = input.keys[SDL_SCANCODE_F] = 1;
        keyboard_gamepad(&input, &pad);
        CHECK(!pad.bAnalogButtons[XINPUT_GAMEPAD_X] && !pad.bAnalogButtons[XINPUT_GAMEPAD_Y] &&
            !pad.wButtons && pad.sThumbLX, "Community Maps shortcut outside the browser");
        memset(&pad, 0, sizeof(pad));
        community = TRUE;
        keyboard_gamepad(&input, &pad);
        CHECK(pad.bAnalogButtons[XINPUT_GAMEPAD_X] && pad.bAnalogButtons[XINPUT_GAMEPAD_Y] &&
            (pad.wButtons & XINPUT_GAMEPAD_START) && !pad.sThumbLX, "browser shortcuts");
        memset(&pad, 0, sizeof(pad));
        dialog = TRUE;
        keyboard_gamepad(&input, &pad);
        CHECK(!pad.bAnalogButtons[XINPUT_GAMEPAD_X] && !pad.bAnalogButtons[XINPUT_GAMEPAD_Y] &&
            !pad.wButtons && !pad.sThumbLX, "shortcut confirmed or moved a dialog");
        dialog = FALSE;
        platform_text_field(TRUE, FALSE);
        keyboard_gamepad(&input, &pad);
        CHECK(!pad.bAnalogButtons[XINPUT_GAMEPAD_X] && !pad.bAnalogButtons[XINPUT_GAMEPAD_Y] &&
            !pad.wButtons && !pad.sThumbLX, "typing a query activated a shortcut");
        platform_text_field(FALSE, FALSE);
        choosing_map = community = FALSE;
        memset(&input, 0, sizeof(input));
        input.keys[SDL_SCANCODE_E] = 1;
        keyboard_gamepad(&input, &pad);
        CHECK(pad.bAnalogButtons[XINPUT_GAMEPAD_X] && !pad.bAnalogButtons[XINPUT_GAMEPAD_BLACK],
            "E stopped pressing X outside map selection");
    }
    else CASE("held-enter")
    {
        struct platform_input_state input = { .menus = TRUE }; XINPUT_GAMEPAD pad = {0};
        keys_held_over_switch(&input);
        input.keys[SDL_SCANCODE_RETURN] = 1;
        keys_held_over_switch(&input); keyboard_gamepad(&input,&pad);
        CHECK(pad.wButtons & XINPUT_GAMEPAD_START, "Enter did not accept keyboard");
        virtual_keyboard_select();
        memset(&pad,0,sizeof(pad));
        keys_held_over_switch(&input); keyboard_gamepad(&input,&pad);
        CHECK(!pad.wButtons && !pad.bAnalogButtons[XINPUT_GAMEPAD_A], "held Done also activated the next menu");
        input.keys[SDL_SCANCODE_RETURN] = 0; keys_held_over_switch(&input);
        input.keys[SDL_SCANCODE_RETURN] = 1; keys_held_over_switch(&input);
        keyboard_gamepad(&input,&pad);
        CHECK(pad.bAnalogButtons[XINPUT_GAMEPAD_A], "fresh Enter was still suppressed");
    }
    else CHECK(FALSE, "unknown case");
    ordinary_input();
    int before = processed; virtual_keyboard_process();
    CHECK(before == processed, "inactive keyboard processed input");
    return 0;
}
