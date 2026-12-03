"""Explicit memory write tracking (port/linux/src/memory_watch.c) and native Linux crash
signal reporting (port/linux/src/posix_crash.c). Needs a C compiler (clang, cc, or gcc),
not the game.

    python -m pytest -q tools/test_memory_watch.py
"""

import os
import shutil
import signal
import subprocess
import sys
from pathlib import Path

import pytest

ROOT = Path(__file__).resolve().parent.parent
WATCH_SOURCE = ROOT / "port/linux/src/memory_watch.c"
CRASH_SOURCE = ROOT / "port/linux/src/posix_crash.c"

PLATFORM_H = r"""
#ifndef TEST_PLATFORM_H
#define TEST_PLATFORM_H
typedef int BOOL;
#define TRUE 1
#define FALSE 0
extern unsigned long test_window;
#define PLATFORM_CONTIGUOUS_BASE test_window
#define PLATFORM_CONTIGUOUS_SIZE 0x100000UL
#endif
"""

WATCH_MAIN = r"""
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#else
#include <pthread.h>
#endif
#include "platform.h"

void memory_watch_protect(unsigned long address, unsigned long size);
unsigned long long memory_watch_generation(unsigned long address, unsigned long size);
unsigned long long memory_watch_serial(void);
void memory_watch_prepare_write(void *address, unsigned long size);
void memory_watch_forget(void *address, unsigned long size);

unsigned long test_window = 0x80000000UL;

static void *ptr(unsigned long address)
{
	return (void *)(uintptr_t)address;
}

static int fail(const char *message)
{
	fprintf(stderr, "FAIL: %s\n", message);
	return 1;
}

/* Multi-threaded stress test for Dekker ordering and post-loop serial publication. */
#define STRESS_PAGES 64
#define STRESS_BYTES (STRESS_PAGES * 0x1000UL)
#define STRESS_ITERS 5000

static uint32_t shared_pages[STRESS_PAGES];
static volatile int writer_done = 0;

static void stress_writer_body(void)
{
	uint32_t iter;

	for (iter = 1; iter <= STRESS_ITERS; iter++)
	{
		int p;

		for (p = 0; p < STRESS_PAGES; p++)
			__atomic_store_n(&shared_pages[p], iter, __ATOMIC_RELAXED);
		memory_watch_prepare_write(ptr(test_window + 0x20000UL), STRESS_BYTES);
	}
	__atomic_store_n(&writer_done, 1, __ATOMIC_RELEASE);
}

#ifdef _WIN32
static DWORD WINAPI stress_writer_thread(LPVOID unused)
{
	(void)unused;
	stress_writer_body();
	return 0;
}
#else
static void *stress_writer_thread(void *unused)
{
	(void)unused;
	stress_writer_body();
	return NULL;
}
#endif

static int test_concurrency(void)
{
	unsigned long base = test_window + 0x20000UL;
	unsigned long long cached_gen = 0;
	unsigned long long watched_serial = 0;
	unsigned long long watched_gen = 0;
	uint32_t cached_first = 0, cached_last = 0;
	int torn_stale = 0;
	int p;

	/* Mirror xgpu_texture_get(): protect, read generation, read payload. */
	memory_watch_protect(base, STRESS_BYTES);
	cached_gen = memory_watch_generation(base, STRESS_BYTES);
	for (p = 0; p < STRESS_PAGES; p++)
		shared_pages[p] = 0;
	writer_done = 0;

#ifdef _WIN32
	HANDLE thread = CreateThread(NULL, 0, stress_writer_thread, NULL, 0, NULL);
	if (!thread)
		return fail("CreateThread failed");
#else
	pthread_t thread;
	if (pthread_create(&thread, NULL, stress_writer_thread, NULL) != 0)
		return fail("pthread_create failed");
#endif

	for (;;)
	{
		unsigned long long serial = memory_watch_serial();
		unsigned long long gen;

		if (watched_serial && watched_serial == serial)
			gen = watched_gen;
		else
		{
			gen = memory_watch_generation(base, STRESS_BYTES);
			watched_serial = serial;
			watched_gen = gen;
		}
		if (gen > cached_gen)
		{
			memory_watch_protect(base, STRESS_BYTES);
			cached_gen = memory_watch_generation(base, STRESS_BYTES);
			cached_first = __atomic_load_n(&shared_pages[0], __ATOMIC_RELAXED);
			cached_last = __atomic_load_n(&shared_pages[STRESS_PAGES - 1], __ATOMIC_RELAXED);
		}
		if (__atomic_load_n(&writer_done, __ATOMIC_ACQUIRE))
			break;
	}

#ifdef _WIN32
	WaitForSingleObject(thread, INFINITE);
	CloseHandle(thread);
#else
	pthread_join(thread, NULL);
#endif

	/* Final pass using the EXACT watched_serial cache from the concurrent loop:
	must observe the writer's final iteration (no stale watched_serial short-circuit!). */
	{
		unsigned long long serial = memory_watch_serial();
		unsigned long long gen = (watched_serial && watched_serial == serial) ?
			watched_gen : memory_watch_generation(base, STRESS_BYTES);

		if (gen > cached_gen)
		{
			memory_watch_protect(base, STRESS_BYTES);
			cached_gen = memory_watch_generation(base, STRESS_BYTES);
			cached_first = __atomic_load_n(&shared_pages[0], __ATOMIC_RELAXED);
			cached_last = __atomic_load_n(&shared_pages[STRESS_PAGES - 1], __ATOMIC_RELAXED);
		}
		if (cached_first != STRESS_ITERS || cached_last != STRESS_ITERS)
			torn_stale = 1;
	}
	if (torn_stale)
		return fail("concurrent serial publication or Dekker ordering left stale cached pages");
	return 0;
}

int main(void)
{
	unsigned long long serial0, g0, g1, g2, g3;

	/* unwatched writes do not bump serial or generation */
	serial0 = memory_watch_serial();
	memory_watch_prepare_write(ptr(test_window + 0x1000), 0x2000);
	if (memory_watch_serial() != serial0)
		return fail("unwatched write bumped serial");
	if (memory_watch_generation(test_window + 0x1000, 0x2000) != 0)
		return fail("unwatched write bumped generation");

	/* out-of-window and zero-size calls are no-ops */
	memory_watch_protect(test_window - 0x2000, 0x1000);
	memory_watch_protect(test_window + PLATFORM_CONTIGUOUS_SIZE, 0x1000);
	memory_watch_protect(test_window, 0);
	memory_watch_prepare_write(ptr(test_window - 0x2000), 0x1000);
	memory_watch_forget(ptr(test_window + PLATFORM_CONTIGUOUS_SIZE), 0x1000);
	if (memory_watch_serial() != serial0)
		return fail("out-of-window call bumped serial");

	/* protect + prepare_write advances generation and keeps page watched */
	memory_watch_protect(test_window + 0x4000, 0x2000);
	g0 = memory_watch_generation(test_window + 0x4000, 0x2000);
	memory_watch_prepare_write(ptr(test_window + 0x4000), 0x1000);
	g1 = memory_watch_generation(test_window + 0x4000, 0x2000);
	if (!(g1 > g0))
		return fail("first prepare_write on watched page did not bump generation");
	/* page 5 (0x5000) was untouched; range max still reflects page 4 */
	if (memory_watch_generation(test_window + 0x5000, 0x1000) != g0)
		return fail("untouched neighbor page changed generation");

	/* repeat write while watched STILL bumps generation (no stale bit-0 drop) */
	memory_watch_prepare_write(ptr(test_window + 0x4000), 0x1000);
	g2 = memory_watch_generation(test_window + 0x4000, 0x1000);
	if (!(g2 > g1))
		return fail("second prepare_write on watched page did not bump generation");

	/* partial overlap from below the window clamps cleanly to page 0 */
	memory_watch_protect(test_window, 0x1000);
	g0 = memory_watch_generation(test_window, 0x1000);
	memory_watch_prepare_write(ptr(test_window - 0x1000), 0x2000);
	if (!(memory_watch_generation(test_window, 0x1000) > g0))
		return fail("partial-below overlap did not invalidate page 0");

	/* partial overlap past the end of the window clamps cleanly to last page */
	memory_watch_protect(test_window + PLATFORM_CONTIGUOUS_SIZE - 0x1000, 0x1000);
	g0 = memory_watch_generation(test_window + PLATFORM_CONTIGUOUS_SIZE - 0x1000, 0x1000);
	memory_watch_prepare_write(ptr(test_window + PLATFORM_CONTIGUOUS_SIZE - 0x1000), 0x3000);
	if (!(memory_watch_generation(test_window + PLATFORM_CONTIGUOUS_SIZE - 0x1000, 0x1000) > g0))
		return fail("partial-above overlap did not invalidate last page");

	/* forget bumps generation unconditionally AND clears watched bit */
	memory_watch_protect(test_window + 0x8000, 0x2000);
	g0 = memory_watch_generation(test_window + 0x8000, 0x2000);
	memory_watch_forget(ptr(test_window + 0x8000), 0x2000);
	g3 = memory_watch_generation(test_window + 0x8000, 0x2000);
	if (!(g3 > g0))
		return fail("forget did not bump generation");
	serial0 = memory_watch_serial();
	memory_watch_prepare_write(ptr(test_window + 0x8000), 0x2000);
	if (memory_watch_serial() != serial0)
		return fail("write after forget bumped serial (watched bit was not cleared)");

	/* re-protect after forget watches the page again */
	memory_watch_protect(test_window + 0x8000, 0x1000);
	memory_watch_prepare_write(ptr(test_window + 0x8000), 0x1000);
	if (!(memory_watch_generation(test_window + 0x8000, 0x1000) > g3))
		return fail("write after re-protect did not bump generation");

	if (test_concurrency() != 0)
		return 1;

	printf("ok\n");
	return 0;
}
"""

CRASH_MAIN = r"""
#include <setjmp.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

void posix_crash_install(void);

static volatile int debug_lines, foreign_calls;
static sigjmp_buf foreign_jump;
static struct sigaction foreign_previous;

void write_to_error_file(char *string, unsigned char date)
{
	(void)string;
	(void)date;
	debug_lines++;
}

/* a library's handler that handles the faults itself (and jumps out) */
static void foreign_jumping(int signal_number, siginfo_t *information, void *context)
{
	(void)signal_number;
	(void)information;
	(void)context;
	foreign_calls++;
	siglongjmp(foreign_jump, 1);
}

/* ... one that hands the fault to the handler it found (this file's) */
static void foreign_chaining(int signal_number, siginfo_t *information, void *context)
{
	foreign_calls++;
	if (foreign_previous.sa_flags & SA_SIGINFO)
		foreign_previous.sa_sigaction(signal_number, information, context);
}

static void foreign_install(void (*handler)(int, siginfo_t *, void *))
{
	struct sigaction action;

	memset(&action, 0, sizeof(action));
	action.sa_sigaction = handler;
	action.sa_flags = SA_SIGINFO | SA_NODEFER;
	sigemptyset(&action.sa_mask);
	sigaction(SIGSEGV, &action, &foreign_previous);
}

static int foreign_installed(void)
{
	struct sigaction current;

	sigaction(SIGSEGV, NULL, &current);
	return (current.sa_flags & SA_SIGINFO) &&
		(current.sa_sigaction == foreign_jumping || current.sa_sigaction == foreign_chaining);
}

int main(int argc, char **argv)
{
	const char *mode = argc > 1 ? argv[1] : "";

	setvbuf(stdout, NULL, _IONBF, 0);
	if (!strcmp(mode, "reinstall"))
	{
		/* the constructor's handler, then a library's over it, then
		posix_crash_install after GL device creation */
		foreign_install(foreign_jumping);
		posix_crash_install();
		printf("foreign_installed=%d\n", foreign_installed());
		/* a fault: reported, and handed to the library's */
		if (!sigsetjmp(foreign_jump, 1))
			*(volatile int *)0x10 = 1;
		printf("unrelated foreign_calls=%d debug_lines=%d\n", foreign_calls, debug_lines > 0);
		/* the library jumped out; reinstalling restores our handler */
		posix_crash_install();
		printf("after_reinstall foreign_installed=%d foreign_calls=%d\n", foreign_installed(), foreign_calls);
		return 0;
	}
	if (!strcmp(mode, "loop"))
	{
		/* a library's handler that chains back to this file's, which chains
		to it: the default action ends it, once reported */
		foreign_install(foreign_chaining);
		posix_crash_install();
		*(volatile int *)0x10 = 1;
		return 0;
	}
	if (!strcmp(mode, "segv"))
		*(volatile int *)0x10 = 1;
	else if (!strcmp(mode, "abort"))
		abort();
	else if (!strcmp(mode, "bus"))
		raise(SIGBUS);
	else if (!strcmp(mode, "fpe"))
		raise(SIGFPE);
	else if (!strcmp(mode, "ill"))
		raise(SIGILL);
	else if (!strcmp(mode, "ignored"))
	{
		/* a handler of the program's own before this file's (here: none
		but SIGFPE ignored), kept as what it chains to */
		signal(SIGFPE, SIG_IGN);
		posix_crash_install();
		raise(SIGFPE);
		printf("survived\n");
		return 0;
	}
	return 0;
}
"""


def find_compiler():
    for candidate in (os.environ.get("CC"), "clang", "cc", "gcc"):
        if candidate and shutil.which(candidate):
            return candidate
    return None


@pytest.fixture(scope="module")
def watch_program(tmp_path_factory):
    compiler = find_compiler()
    if not compiler:
        pytest.skip("no C compiler")
    work = tmp_path_factory.mktemp("memory_watch")
    (work / "platform.h").write_text(PLATFORM_H)
    (work / "memory_watch.c").write_text(WATCH_SOURCE.read_text())
    (work / "main.c").write_text(WATCH_MAIN)
    executable = work / ("watch.exe" if sys.platform == "win32" else "watch")
    flags = [compiler, "-std=gnu11", "-O2", "-Wall", "-Werror", "-I", str(work)]
    if sys.platform != "win32":
        flags.append("-pthread")
    flags.extend([str(work / "main.c"), str(work / "memory_watch.c"), "-o", str(executable)])
    subprocess.run(flags, check=True)
    return executable


@pytest.fixture(scope="module")
def crash_program(tmp_path_factory):
    if sys.platform == "win32":
        pytest.skip("POSIX crash signals are Linux-only")
    compiler = find_compiler()
    if not compiler:
        pytest.skip("no C compiler")
    work = tmp_path_factory.mktemp("posix_crash")
    (work / "posix_crash.c").write_text(CRASH_SOURCE.read_text())
    (work / "main.c").write_text(CRASH_MAIN)
    executable = work / "crash"
    subprocess.run([compiler, "-std=gnu11", "-O1", "-g", "-Wall", "-Werror", "-Wno-unused-result", "-D_GNU_SOURCE",
                    str(work / "main.c"), str(work / "posix_crash.c"), "-o", str(executable)], check=True)
    return executable


def run(program, *args):
    return subprocess.run([str(program), *args], capture_output=True, text=True, timeout=20)


def test_explicit_invalidation_semantics(watch_program):
    result = run(watch_program)
    assert result.returncode == 0, result.stderr
    assert result.stdout.strip() == "ok"


def test_multi_page_generation_crosses_31_bits(tmp_path):
    compiler = find_compiler()
    if not compiler:
        pytest.skip("no C compiler")
    (tmp_path / "platform.h").write_text(PLATFORM_H)
    (tmp_path / "memory_watch.c").write_text(WATCH_SOURCE.read_text())
    source = tmp_path / "rollover.c"
    source.write_text(r"""
#include "memory_watch.c"
unsigned long test_window = 0x80000000UL;
int main(void)
{
    unsigned long long before;
    current_generation = 0x7ffffffe;
    memory_watch_protect(test_window, 8192);
    memory_watch_prepare_write((void *)(uintptr_t)test_window, 1);
    before = memory_watch_generation(test_window, 8192);
    memory_watch_prepare_write((void *)(uintptr_t)(test_window + 4096), 1);
    return before != 0x7fffffff || memory_watch_generation(test_window, 8192) != before + 1;
}
""")
    executable = tmp_path / ("rollover.exe" if os.name == "nt" else "rollover")
    subprocess.run([compiler, "-std=gnu11", str(source), "-o", str(executable)], check=True)
    subprocess.run([str(executable)], check=True)


def test_initialize_puts_the_handler_back_over_a_library(crash_program):
    result = run(crash_program, "reinstall")
    assert result.returncode == 0, result.stderr
    lines = result.stdout.splitlines()
    assert lines[0] == "foreign_installed=0"
    assert lines[1] == "unrelated foreign_calls=1 debug_lines=1"
    assert "halo-linux: segmentation fault" in result.stderr
    assert lines[2] == "after_reinstall foreign_installed=0 foreign_calls=1"


def test_a_handler_chaining_back_does_not_loop(crash_program):
    result = run(crash_program, "loop")
    assert result.returncode == -signal.SIGSEGV
    assert result.stderr.count("halo-linux: segmentation fault") == 1


@pytest.mark.parametrize("mode, number, name", [
    ("segv", getattr(signal, "SIGSEGV", None), "segmentation fault"),
    ("abort", getattr(signal, "SIGABRT", None), "abort"),
    ("bus", getattr(signal, "SIGBUS", None), "bus error"),
    ("fpe", getattr(signal, "SIGFPE", None), "arithmetic exception"),
    ("ill", getattr(signal, "SIGILL", None), "illegal instruction"),
])
def test_crash_reported_then_default(crash_program, mode, number, name):
    result = run(crash_program, mode)
    assert result.returncode == -number
    assert result.stderr.count(f"halo-linux: {name} (signal {int(number)},") == 1
    assert "halo-linux: called from" not in result.stderr  # (debug.txt's lines, not the terminal's)


def test_an_ignored_signal_stays_ignored(crash_program):
    result = run(crash_program, "ignored")
    assert result.returncode == 0, result.stderr
    assert result.stdout.strip() == "survived"
    assert result.stderr == ""
