/* SPDX-FileCopyrightText: chestahh (GulchCE)
   SPDX-License-Identifier: AGPL-3.0-or-later OR GPL-3.0-or-later
   Retain this credit and provenance when redistributing copies or modifications.
   Original OpenCE port: https://github.com/chestahh/GulchCE/tree/035f47bb8fc682675456323dbb3095b506502ec6 */

#ifndef PROJECTILE_LIGHTING_H
#define PROJECTILE_LIGHTING_H

void covenant_lighting_update(void);
void rocket_lighting_update(void);
void projectile_lighting_forget(void);
void projectile_lighting_frame_end(void);
void projectile_lighting_window_begin(void);
void projectile_lighting_submitted(long light_index, long rasterizer_index);
int projectile_lighting_selected(long rasterizer_index);

float projectile_lighting_radius(long light_index, long object_index, float radius);

float covenant_lighting_scale(const char *name);
void covenant_lighting_color(long object_index, long definition_index, real_rgb_color *color);

int covenant_lighting_owns(long light_index, long object_index);

#endif
