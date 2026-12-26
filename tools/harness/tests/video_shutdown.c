#include "harness.h"
/* desktop exit cleanup (sdl_platform.c): destroy the GL context and the window
on the event thread so SDL leaves exclusive fullscreen and restores the
display's desktop mode */

typedef int BOOL;
typedef unsigned long SDL_ThreadID;
typedef void SDL_Window;
typedef void *SDL_GLContext;

static int window_storage;
static int context_storage;
static SDL_Window *platform_window;
static SDL_GLContext platform_gl_context;
static SDL_ThreadID platform_event_thread;
static SDL_ThreadID current_thread;

enum { _step_context = 1, _step_window = 2 };
static int steps[4];
static int step_count;

static SDL_ThreadID SDL_GetCurrentThreadID(void)
{
	return current_thread;
}

static void SDL_GL_DestroyContext(SDL_GLContext context)
{
	CHECK(context == &context_storage, "wrong context %p", context);
	CHECK(step_count < 4, "too many teardown steps");
	steps[step_count++] = _step_context;
}

static void SDL_DestroyWindow(SDL_Window *window)
{
	CHECK(window == &window_storage, "wrong window %p", window);
	CHECK(step_count < 4, "too many teardown steps");
	steps[step_count++] = _step_window;
}

#include "under_test.inc"

static void reset(void)
{
	platform_window = &window_storage;
	platform_gl_context = &context_storage;
	platform_event_thread = 7;
	current_thread = 7;
	step_count = 0;
	memset(steps, 0, sizeof(steps));
}

int main(int argc, char **argv)
{
	const char *mode = argc > 1 ? argv[1] : "";

	if (!strcmp(mode, "shutdown"))
	{
		reset();
		platform_video_shutdown();
		CHECK(step_count == 2, "expected 2 teardown steps, got %d", step_count);
		CHECK(steps[0] == _step_context && steps[1] == _step_window,
			"expected context before window, got %d then %d", steps[0], steps[1]);
		CHECK(!platform_gl_context && !platform_window, "handles not cleared");
		/* a second call is a no-op */
		platform_video_shutdown();
		CHECK(step_count == 2, "second shutdown ran again");
		return 0;
	}
	if (!strcmp(mode, "no-context"))
	{
		reset();
		platform_gl_context = NULL;
		platform_video_shutdown();
		CHECK(step_count == 1 && steps[0] == _step_window, "window not destroyed without context");
		CHECK(!platform_window, "window handle not cleared");
		return 0;
	}
	if (!strcmp(mode, "other-thread"))
	{
		reset();
		current_thread = 99;
		platform_video_shutdown();
		CHECK(step_count == 0, "shutdown ran on another thread");
		CHECK(platform_gl_context == &context_storage && platform_window == &window_storage,
			"handles changed on another thread");
		return 0;
	}
	if (!strcmp(mode, "no-window"))
	{
		reset();
		platform_window = NULL;
		platform_gl_context = NULL;
		platform_video_shutdown();
		CHECK(step_count == 0, "shutdown ran without a window");
		return 0;
	}
	fprintf(stderr, "unknown case: %s\n", mode);
	return 2;
}
