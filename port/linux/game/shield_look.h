/*
SHIELD_LOOK.H

Optional player shield presentation (shield_look.c).
*/

#ifndef SHIELD_LOOK_H
#define SHIELD_LOOK_H

struct render_model_effect;

void shield_look_apply(long object_index, long model_index, real_matrix4x3 const *nodes,
	struct render_model_effect *effect, boolean arms);
void shield_look_update(void);
void shield_look_reset(void);

#endif
