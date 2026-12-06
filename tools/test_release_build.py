"""Release heap behavior, assertion reporting and idle profiling."""

import os
import re
import shutil
import subprocess
from pathlib import Path

import pytest

ROOT = Path(__file__).resolve().parent.parent

HARNESS_C = r"""
#define HALO_LINUX_PLATFORM_LAYER
#define __NO_INLINE__ 1
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifndef _WIN32
#include <strings.h>
#define _stricmp strcasecmp
#endif
#define strnlen halo_test_strnlen
#undef LONG_MAX
#undef LONG_MIN
#undef CHAR_MAX
#undef CHAR_MIN
#define __inline static __inline__
#define _inline static __inline__

struct memory_status;
#include "source/cseries/cseries.h"

static int assert_hits = 0;
static int csstrcpy_hits = 0;
static int csstrcat_hits = 0;
#ifdef HALO_RELEASE
static int release_assert_hits = 0;
#endif

void display_assert(char *information, char *file, long line, boolean fatal)
{
	(void)information; (void)file; (void)line; (void)fatal;
	assert_hits++;
}

void system_exit(long code) { (void)code; }
void halt_and_catch_fire(void) { abort(); }
void error(long priority, const char *format, ...) { (void)priority; (void)format; }

char *csstrcpy(char *dst, const char *src)
{
	csstrcpy_hits++;
	return (char *)memmove(dst, src, strlen(src) + 1);
}

char *csstrcat(char *dst, const char *src)
{
	size_t n = strlen(dst);
	csstrcat_hits++;
	memmove(dst + n, src, strlen(src) + 1);
	return dst;
}

#undef memcpy
#undef memmove
#undef memset
#undef strcmp
#undef strlen
void *csmemcpy(void *dst, const void *src, unsigned long size) { return memcpy(dst, src, size); }
void *csmemmove(void *dst, const void *src, unsigned long size) { return memmove(dst, src, size); }
void *csmemset(void *buf, long c, unsigned long size) { return memset(buf, c, size); }
long csstrcmp(const char *a, const char *b) { return strcmp(a, b); }
unsigned long csstrlen(const char *s) { return (unsigned long)strlen(s); }
#define memcpy csmemcpy
#define memmove csmemmove
#define memset csmemset
#define strcmp csstrcmp
#define strlen csstrlen
#ifdef HALO_RELEASE
void release_assert_failed(char const *information, char const *file, long line, boolean fatal)
{
	(void)information; (void)file; (void)line; (void)fatal;
	release_assert_hits++;
}
#endif

static int side_effect_count = 0;
int bump(void) { side_effect_count++; return 1; }

int main(void)
{
	char buf[32];
	char copy[8];

#ifdef HALO_RELEASE
	unsigned char *p;
	unsigned char *z;
#endif
	match_assert("test.c", 1, bump());
	match_assert("test.c", 2, bump());
	match_vassert("test.c", 3, bump(), "msg");
	match_warn("test.c", 4, bump());
	match_vwarn("test.c", 5, bump(), "msg");

	match_assert("test.c", 6, 0);

	/* strcpy/strcat stay routed through csstrcpy/csstrcat in both builds */
	strcpy(buf, "hi");
	strcat(buf, "!");
	if (csstrcpy_hits != 1 || csstrcat_hits != 1 || strcmp(buf, "hi!") != 0)
		return 19;
	csmemset(copy, 0, sizeof(copy));
	csmemcpy(copy, buf, 4);
	if (csstrlen(copy) != 3)
		return 22;

#ifdef HALO_RELEASE
	if (side_effect_count != 5) return 11;
	if (assert_hits != 0 || release_assert_hits != 1) return 12;

	z = (unsigned char *)debug_malloc(64, TRUE, "test.c", 7);
	if (!z) return 13;
	{
		int i;
		for (i = 0; i < 64; i++)
			if (z[i] != 0) return 14;
	}
	if (debug_realloc(z, 0, "test.c", 8) != NULL) return 15;
	debug_free(NULL, "test.c", 9);

	p = (unsigned char *)malloc(32);
	if (!p) return 16;
	p[0] = 42;
	p = (unsigned char *)match_realloc("test.c", 10, p, 64);
	if (!p || p[0] != 42) return 17;
	if (match_realloc("test.c", 11, p, 0) != NULL) return 18;
#else
	if (side_effect_count != 5) return 20;
	if (assert_hits != 1) return 21;
#endif
	printf("PASS\n");
	return 0;
}
"""

DM_REL_C = r"""
#define __NO_INLINE__ 1
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifndef _WIN32
#include <strings.h>
#define _stricmp strcasecmp
#endif
#define strnlen halo_test_strnlen
#undef LONG_MAX
#undef LONG_MIN
#undef CHAR_MAX
#undef CHAR_MIN
#define __inline static __inline__
#define _inline static __inline__
#define __CSERIES_WINDOWS_H
#define __ERRORS_H
#define __REAL_MATH_H
#define __CRC_H
#define GlobalMemoryStatus(s) memset((s), 0, sizeof(*(s)))
typedef struct { unsigned long dwAvailPhys; } MEMORYSTATUS;
struct memory_status;
enum { _error_silent = 0 };
void error(long priority, const char *format, ...);
#include "source/cseries/debug_memory.c"
"""

PROFILE_TEST_C = r"""
#define HALO_LINUX_PLATFORM_LAYER
#define __NO_INLINE__ 1
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifndef _WIN32
#include <strings.h>
#define _stricmp strcasecmp
#endif
#define strnlen halo_test_strnlen
#undef LONG_MAX
#undef LONG_MIN
#undef CHAR_MAX
#undef CHAR_MIN
#define __inline static __inline__
#define _inline static __inline__
#ifndef __int64
#define __int64 long long
#endif

#define __REAL_MATH_H
#define __RASTERIZER_H
#define __RENDER_H
#define __MAIN_H
#define __PLAYERS_H
#define _XTL_H

struct memory_status;
#include "source/cseries/cseries.h"
#include "profile_host.h"
#define __PROFILE_H

typedef union { __int64 QuadPart; } LARGE_INTEGER;
enum { MAXIMUM_WINDOWS = 4 };
static struct { long frame_index; } render;
static struct { __int64 vertical_blank_index; } rasterizer_globals;
static boolean global_frame_rate_throttle = FALSE;
static short local_player_count(void) { return 1; }
boolean profile_graph = FALSE;
char temporary[256];

static int qpc_calls = 0;
static __int64 fake_clock = 1000;
static int QueryPerformanceFrequency(LARGE_INTEGER *f) { f->QuadPart = 1000000; return 1; }
static int QueryPerformanceCounter(LARGE_INTEGER *c) { qpc_calls++; fake_clock += 100; c->QuadPart = fake_clock; return 1; }

char *csprintf(char *buf, char *fmt, ...) { (void)fmt; buf[0] = 0; return buf; }
char *csstrcpy(char *dst, const char *src) { return (char *)(memmove)(dst, src, (strlen)(src) + 1); }
#undef memcpy
#undef memmove
#undef memset
#undef strcmp
#undef strncat
#undef strlen
void *csmemcpy(void *dst, const void *src, unsigned long size) { return memcpy(dst, src, size); }
void *csmemmove(void *dst, const void *src, unsigned long size) { return memmove(dst, src, size); }
void *csmemset(void *buf, long c, unsigned long size) { return memset(buf, c, size); }
long csstrcmp(const char *a, const char *b) { return strcmp(a, b); }
char *csstrncat(char *a, const char *b, unsigned long n) { return strncat(a, b, n); }
unsigned long csstrlen(const char *s) { return (unsigned long)strlen(s); }
#define memcpy csmemcpy
#define memmove csmemmove
#define memset csmemset
#define strcmp csstrcmp
#define strncat csstrncat
#define strlen csstrlen
void display_assert(char *i, char *f, long l, boolean fatal) { (void)i; (void)f; (void)l; (void)fatal; abort(); }
void system_exit(long code) { (void)code; abort(); }
void halt_and_catch_fire(void) { abort(); }
#ifdef HALO_RELEASE
void release_assert_failed(char const *i, char const *f, long l, boolean fatal) { (void)i; (void)f; (void)l; (void)fatal; abort(); }
#endif

#include "source/cseries/profile.c"

int main(void)
{
	static struct profile_section test_section = { "test", NONE, TRUE, NONE };

	profile_initialize();
	profile_global_enable = FALSE;
	qpc_calls = 0;

	/* idle frame: zero QPC syscalls, and initialization_pending clears */
	profile_frame_start();
	profile_tick_start();
	profile_tick_end();
	profile_render_start();
	profile_render_window_start(TRUE);
	profile_texture_start();
	profile_texture_end();
	/* mid-frame flag flip must not fire texture timers on an idle frame */
	profile_graph = TRUE;
	profile_texture_start();
	profile_texture_end();
	profile_graph = FALSE;
	profile_render_window_end();
	profile_render_end();
	profile_idle_start();
	profile_idle_end();
	profile_frame_end();

	if (qpc_calls != 0) return 30;
	if (profile_globals.initialization_pending) return 31;

	/* first active frame: enter/exit must register section and balance stack_depth to 0 */
	profile_global_enable = TRUE;
	profile_frame_start();
	profile_tick_start();
	profile_enter(test_section);
	profile_exit(test_section);
	profile_tick_end();
	profile_render_start();
	profile_render_window_start(TRUE);
	profile_texture_start();
	profile_texture_end();
	profile_render_window_end();
	profile_render_end();
	profile_frame_end();

	if (profile_globals.section_count != 1) return 34;
	if (profile_globals.stack_depth != 0) return 32;
	if (qpc_calls == 0) return 33;

	/* symmetric profile_timebase_ticks == TRUE idle path clears initialization_pending */
	profile_initialize();
	profile_global_enable = FALSE;
	profile_timebase_ticks = TRUE;
	qpc_calls = 0;
	profile_frame_start();
	profile_tick_start();
	profile_tick_end();
	profile_frame_end();
	if (qpc_calls != 0) return 35;
	if (profile_globals.initialization_pending) return 36;

	printf("PASS\n");
	return 0;
}
"""


def _compiler():
    for name in ("clang", "cc", "gcc"):
        found = shutil.which(name)
        if found:
            return found
    return None


def _base_flags(compiler):
    return [
        compiler, "-std=gnu89", "-Wall", "-Werror", "-O2",
        "-Wno-nonportable-include-path", "-Wno-visibility",
        "-Wno-c99-compat", "-Wno-duplicate-decl-specifier",
        "-I", str(ROOT),
        "-I", str(ROOT / "port/linux/include"),
        "-I", str(ROOT / "source/cseries"),
        "-I", str(ROOT / "source"),
    ]


def _link_flags():
    return [] if os.name == "nt" else ["-lm"]


def _exe_path(tmp_path, stem):
    return tmp_path / (stem + (".exe" if os.name == "nt" else ""))


@pytest.mark.parametrize("release", [True, False])
def test_release_assert_and_debug_memory_behavior(tmp_path, release):
    compiler = _compiler()
    if not compiler:
        pytest.skip("no C compiler available")
    src = tmp_path / "release_check.c"
    src.write_text(HARNESS_C, encoding="utf-8")
    exe = _exe_path(tmp_path, "release_check_rel" if release else "release_check_dbg")

    sources = [str(src)]
    flags = _base_flags(compiler)
    if release:
        flags.append("-DHALO_RELEASE")
        dm_shim = tmp_path / "dm_rel.c"
        dm_shim.write_text(DM_REL_C, encoding="utf-8")
        sources.append(str(dm_shim))

    built = subprocess.run([*flags, *sources, "-o", str(exe), *_link_flags()], capture_output=True, text=True)
    assert built.returncode == 0, built.stderr
    run = subprocess.run([str(exe)], capture_output=True, text=True)
    assert run.returncode == 0, f"rc={run.returncode} out={run.stdout} err={run.stderr}"
    assert "PASS" in run.stdout


@pytest.mark.parametrize("release", [True, False])
def test_profile_idle_latch_and_first_active_frame(tmp_path, release):
    compiler = _compiler()
    if not compiler:
        pytest.skip("no C compiler available")
    src = tmp_path / "profile_check.c"
    src.write_text(PROFILE_TEST_C, encoding="utf-8")
    exe = _exe_path(tmp_path, "profile_check_rel" if release else "profile_check_dbg")

    # Provide real profile.h without 32-bit pointer offset static asserts so the
    # real source/cseries/profile.c compiles natively on 64-bit hosts too.
    profile_h = (ROOT / "source/cseries/profile.h").read_text(encoding="utf-8")
    profile_h = re.sub(r"typedef char \w+_assert\[[^\]]*\];", "", profile_h, flags=re.S)
    (tmp_path / "profile_host.h").write_text(profile_h, encoding="utf-8")
    (tmp_path / "xtl.h").write_text("", encoding="utf-8")
    flags = [
        *_base_flags(compiler), "-D_CRT_SECURE_NO_WARNINGS",
        "-Wno-unused-function", "-Wno-format-security", "-I", str(tmp_path),
    ]
    if release:
        flags.append("-DHALO_RELEASE")
    built = subprocess.run([*flags, str(src), "-o", str(exe), *_link_flags()], capture_output=True, text=True)
    assert built.returncode == 0, built.stderr
    run = subprocess.run([str(exe)], capture_output=True, text=True)
    assert run.returncode == 0, f"rc={run.returncode} out={run.stdout} err={run.stderr}"
    assert "PASS" in run.stdout
