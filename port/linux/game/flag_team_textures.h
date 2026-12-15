/*
FLAG_TEAM_TEXTURES.H

The picture of its textures a CTF flag is drawn with: its team's, when its
model's base map has one for each team (flag_team_textures.c).
*/

#ifndef FLAG_TEAM_TEXTURES_H
#define FLAG_TEAM_TEXTURES_H

#include "cseries.h"

/* the shader permutation the model `model_index` is drawn with for the
object `object_index`: `permutation`, the object's own, unless it is 0 and
the object is a flag of the red or blue team in a team game whose model has
a base map of three bitmaps or more (the default, the red team's and the
blue team's): then 1 for the red team, 2 for the blue */
short flag_team_shader_permutation(long object_index, long model_index, short permutation);

#endif
