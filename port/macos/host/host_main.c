/* Native macOS entry point. SDL video remains on the real main thread. */
#include "host.h"
#include "xiso.h"
#include "android_render_policy.h"
#define SDL_MAIN_HANDLED
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <errno.h>
#include <mach-o/dyld.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
static char data_root[4096], save_root[4096];
static int create_directories(const char *path) {
    char buffer[4096];
    if (strlen(path) >= sizeof(buffer)) {
        errno = ENAMETOOLONG;
        return -1;
    }
    strcpy(buffer, path);
    for (char *p = buffer + 1; *p; p++)
        if (*p == '/') {
            *p = 0;
            if (mkdir(buffer, 0755) && errno != EEXIST)
                return -1;
            *p = '/';
        }
    return mkdir(buffer, 0755) && errno != EEXIST ? -1 : 0;
}
void host_logf(int priority, const char *format, ...) {
    (void)priority;
    va_list a;
    va_start(a, format);
    vfprintf(stderr, format, a);
    fputc('\n', stderr);
    va_end(a);
}
void host_log(int priority, const char *text) { host_logf(priority, "%s", text); }
void host_fatal(const char *format, ...) {
    va_list a;
    va_start(a, format);
    vfprintf(stderr, format, a);
    fputc('\n', stderr);
    va_end(a);
    exit(1);
}
void host_abort(const char *reason) { host_fatal("guest abort: %s", reason); }
void host_exit(int code) {
    host_logf(HOST_LOG_INFO, "Game exited (%d)", code);
    exit(code);
}
int host_errno(void) { return host_linux_errno(errno); }
void host_android_path(int which, char *buffer, uint32_t size) {
    snprintf(buffer, size, "%s", which ? save_root : data_root);
}
extern char **environ;
static uint32_t make_boot(int argc, char **argv) {
    size_t size = 0x20000;
    char *memory = host_low_map(size, PROT_READ | PROT_WRITE);
    if (!memory)
        host_fatal("No guest environment memory");
    struct halo_guest_boot *boot = (void *)memory;
    uint32_t *args = (void *)(memory + sizeof(*boot));
    uint32_t *env = args + argc + 1;
    char *strings = (void *)(env + 256);
    unsigned count = 0;
    if (argc > 256)
        host_fatal("Too many arguments");
    for (int i = 0; i < argc; i++) {
        size_t n = strlen(argv[i]) + 1;
        if (n > (size_t)(memory + size - strings))
            host_fatal("Argument too long");
        args[i] = (uint32_t)(uintptr_t)strings;
        memcpy(strings, argv[i], n);
        strings += n;
    }
    args[argc] = 0;
    for (char **p = environ; *p && count < 255; p++) {
        size_t n = strlen(*p) + 1;
        if (strings + n > memory + size)
            break;
        memcpy(strings, *p, n);
        env[count++] = (uint32_t)(uintptr_t)strings;
        strings += n;
    }
    env[count] = 0;
    *boot = (struct halo_guest_boot){argc, (uint32_t)(uintptr_t)args, (uint32_t)(uintptr_t)env,
                                     HALO_MACOS_PAGE};
    return (uint32_t)(uintptr_t)boot;
}
extern void macos_enter_guest_stack(void *top, uint32_t boot) __attribute__((noreturn));
int macos_import_maps(const char *root, const char *image);
void macos_activate(void);

int host_android_chip_family(void) { return _android_chip_other; }
void host_gesture_insets(int *insets) { memset(insets, 0, 4 * sizeof(int)); }
void host_touch_read(int *state) { memset(state, 0, 7 * sizeof(int)); }
void host_touch_look_read(float *delta) { memset(delta, 0, 4 * sizeof(float)); }
void host_touch_rumble(unsigned int low, unsigned int high) {}
void host_touch_scene(int scene) {}
void host_touch_bindings(const int *controls) {}
int host_touch_devices(void) { return 0; }

void platform_log(const char *format, ...) {
    va_list args;
    va_start(args, format);
    vfprintf(stderr, format, args);
    va_end(args);
    fputc('\n', stderr);
}

static void install_asset(const char *resources, const char *name) {
    char source[4096], destination[4096];
    snprintf(source, sizeof(source), "%s/%s", resources, name);
    snprintf(destination, sizeof(destination), "%s/%s", data_root, name);
    if (access(destination, F_OK) == 0) return;
    size_t size;
    void *data = SDL_LoadFile(source, &size);
    if (!data || !SDL_SaveFile(destination, data, size))
        host_fatal("Cannot install %s: %s", name, SDL_GetError());
    SDL_free(data);
}

int main(int argc, char **argv) {
    setbuf(stderr, NULL);
    host_install_signal_handlers();
    char executable[4096], resources[4096], default_image[4096], default_data[4096], default_saves[4096];
    uint32_t executable_size = sizeof(executable);
    if (_NSGetExecutablePath(executable, &executable_size))
        host_fatal("Executable path is too long");
    char *slash = strrchr(executable, '/');
    if (!slash)
        host_fatal("Cannot locate application resources");
    *slash = 0;
    snprintf(resources, sizeof(resources), "%s/../Resources", executable);
    snprintf(default_image, sizeof(default_image), "%s/opence_guest.elf", resources);
    const char *home = getenv("HOME");
    if (!home) host_fatal("HOME is not set");
    snprintf(default_data, sizeof(default_data), "%s/Library/Application Support/OpenCE", home);
    const char *root = getenv("HALO_DATA_ROOT");
    if (!root) root = default_data;
    if (create_directories(root) || !realpath(root, data_root))
        host_fatal("Cannot open game folder: %s", root);
    snprintf(default_saves, sizeof(default_saves), "%s/save", data_root);
    const char *saves = getenv("HALO_SAVE_ROOT");
    if (!saves) saves = default_saves;
    if (create_directories(saves) || !realpath(saves, save_root))
        host_fatal("Cannot open saves folder: %s", saves);
    SDL_SetMainReady();
    if (getenv("HALO_HIDDEN_WINDOW")) SDL_SetHint(SDL_HINT_MAC_BACKGROUND_APP, "1");
    if (!host_sdl_init(SDL_INIT_VIDEO))
        host_fatal("Cannot initialize display: %s", SDL_GetError());
    if (!getenv("HALO_HIDDEN_WINDOW")) macos_activate();
    char ui[4096];
    snprintf(ui, sizeof(ui), "%s/maps/ui.map", data_root);
    if (argc == 3 && !strcmp(argv[1], "--import"))
        return macos_import_maps(data_root, argv[2]) ? 0 : 1;
    if (access(ui, R_OK) && !macos_import_maps(data_root, NULL)) return 1;
    install_asset(resources, "brokers.txt");
    install_asset(resources, "talking-timer.bin");
    if (chdir(data_root)) host_fatal("Cannot enter game folder");
    host_logf(HOST_LOG_INFO, "Renderer: native Metal");
    char build_info_path[4096], build_info_line[256];
    snprintf(build_info_path, sizeof(build_info_path), "%s/BuildInfo.txt", resources);
    FILE *build_info = fopen(build_info_path, "r");
    if (build_info) {
        while (fgets(build_info_line, sizeof(build_info_line), build_info)) {
            build_info_line[strcspn(build_info_line, "\r\n")] = 0;
            host_logf(HOST_LOG_INFO, "%s", build_info_line);
        }
        fclose(build_info);
    }
    setenv("HALO_DATA_ROOT", data_root, 1);
    setenv("HALO_SAVE_ROOT", save_root, 1);
    const SDL_DisplayMode *display = SDL_GetDesktopDisplayMode(SDL_GetPrimaryDisplay());
    if (display && display->h > 0) {
        char width[32], refresh[32];
        snprintf(refresh, sizeof(refresh), "%g", display->refresh_rate > 0 ? display->refresh_rate : 60.0);
        setenv("HALO_DISPLAY_REFRESH", refresh, 0);
        snprintf(width, sizeof(width), "%d", (480 * display->w / display->h) & ~1);
        setenv("HALO_DISPLAY_WIDTH", width, 0);
        host_logf(HOST_LOG_INFO, "Display %dx%d; game aspect %sx480", display->w,
                  display->h, getenv("HALO_DISPLAY_WIDTH"));
    }
    const char *image_path = default_image;
    FILE *file = fopen(image_path, "rb");
    if (!file)
        host_fatal("Cannot open guest image: %s", image_path);
    fseek(file, 0, SEEK_END);
    long size = ftell(file);
    rewind(file);
    if (size <= 0 || size > 256 * 1024 * 1024)
        host_fatal("Invalid guest image size");
    void *image = malloc((size_t)size);
    if (!image || fread(image, 1, (size_t)size, file) != (size_t)size)
        host_fatal("Cannot read guest image");
    fclose(file);
    if (host_load_image(image, (size_t)size))
        host_fatal("Cannot load rebased game image");
    free(image);
    uint32_t boot = make_boot(argc, argv);
    size_t stack_size = 16 * 1024 * 1024;
    char *stack = host_low_map(stack_size + HALO_MACOS_PAGE, PROT_READ | PROT_WRITE);
    if (!stack)
        host_fatal("Cannot allocate main stack");
    mprotect(stack, HALO_MACOS_PAGE, PROT_NONE);
    host_logf(HOST_LOG_INFO, "Halo ARM64 starting: data %s; saves %s", data_root, save_root);
    macos_enter_guest_stack(stack + stack_size + HALO_MACOS_PAGE, boot);
}
