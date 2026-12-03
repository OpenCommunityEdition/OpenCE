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


