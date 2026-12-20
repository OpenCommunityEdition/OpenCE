/*
CUSTOM_EDITION_ERRORS.H

The load keeps only the first refusal. Reasons must be string literals.
*/

#ifndef __CUSTOM_EDITION_ERRORS_H
#define __CUSTOM_EDITION_ERRORS_H

#include "cache_file_formats.h"

void custom_edition_load_begin(void);
boolean custom_edition_load_refuse(char const *reason);
boolean custom_edition_cache_error(enum cache_file_status status, enum resource_map_type resource);

#endif
