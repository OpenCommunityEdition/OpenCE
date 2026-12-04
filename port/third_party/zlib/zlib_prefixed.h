/*
ZLIB_PREFIXED.H

The port's zlib (1.3.2, inflate and deflate: what the port inflates or deflates
is other people's data, the maps, the menus' and the HUD's PNGs, updates, and
compressed map transfers), beside the game's own (source/memory/zlib, 1.1.3):
its names begin z_, so the two never meet. Include this, not zlib.h, so that
the names always match.

Taken unchanged from the release (zlib.net, signed by Mark Adler): adler32.c,
crc32.c, crc32.h, deflate.c, deflate.h, gzguts.h, inffast.c, inffast.h,
inffixed.h, inflate.c, inflate.h, inftrees.c, inftrees.h, trees.c, trees.h,
uncompr.c, zconf.h, zlib.h, zutil.c, zutil.h, LICENSE and README. To update,
copy those from a newer release.
*/

#ifndef ZLIB_PREFIXED_H
#define ZLIB_PREFIXED_H

#ifndef Z_PREFIX
#define Z_PREFIX
#endif
#include "zlib.h"

#endif
