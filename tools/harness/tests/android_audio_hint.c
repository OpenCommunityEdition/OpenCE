/*
ANDROID_AUDIO_HINT.C (test)

An SDL stream's real callback thread runs to shutdown with a simulated
Android performance hint and a fixed sequence of callback requests.
*/

#include "harness.h"
#include <stdint.h>

typedef int APerformanceHintSession;
#define pthread_mutex_t int
#define pthread_cond_t int
#include "binding.inc"

static struct audio_binding binding, *calling_back;
static int attempts, reports, callbacks, closes, available;
static APerformanceHintSession session;

static APerformanceHintSession *performance_hint_session(const char *name, int64_t target)
{
	attempts++;
	return available ? &session : NULL;
}

static int report(APerformanceHintSession *hint, int64_t duration)
{
	CHECK(hint == &session && callbacks > reports, "reported outside a completed callback");
	reports++;
	return 0;
}

static void close_hint(APerformanceHintSession *hint)
{
	CHECK(hint == &session && reports == callbacks, "closed before the final report");
	closes++;
}

static struct {
	int (*report_actual_work_duration)(APerformanceHintSession *, int64_t);
	void (*close_session)(APerformanceHintSession *);
} performance_hint = { report, close_hint };

static void next_callback(void)
{
	binding.quit = callbacks == 2;
	binding.pending = !binding.quit;
}

static void host_call_guest(uint32_t callback, uint32_t userdata, uint32_t handle, uint32_t additional,
	uint32_t total)
{
	CHECK(calling_back == &binding, "callback lost its stream");
	callbacks++;
}

#define HINT_AUDIO_TARGET 4000000LL
#define monotonic_nanoseconds() ((int64_t)callbacks)
#define pthread_mutex_lock(lock) ((void)0)
#define pthread_mutex_unlock(lock) ((void)0)
#define pthread_mutex_destroy(lock) ((void)0)
#define pthread_cond_wait(cond, lock) next_callback()
#define pthread_cond_signal(cond) ((void)0)
#define pthread_cond_destroy(cond) ((void)0)
#define SDL_free(ptr) ((void)0)
#include "under_test.inc"

int main(int argc, char **argv)
{
	int used = strcmp(argv[1], "unused") != 0;

	available = strcmp(argv[1], "unavailable") != 0;
	binding.quit = !used;
	audio_thread(&binding);
	CHECK(callbacks == 2 * used && attempts == used, "unexpected callback or session count");
	CHECK(reports == available * callbacks, "missing callback report");
	CHECK(closes == (used && available), "each acquired session must be released once");
	return 0;
}
