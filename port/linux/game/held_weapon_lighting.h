#ifndef HELD_WEAPON_LIGHTING_H
#define HELD_WEAPON_LIGHTING_H

/* Pose result: 0 unavailable, 1 world model, 2 first-person model. */
int ammo_counter_lighting_position(long weapon, real_point3d *position, real_vector3d *direction);

struct shader;
void ammo_counter_lighting_screen(struct shader *shader, real_rgb_color *color);
/* Balanced around one model material draw, before any following fog pass. */
void ammo_counter_lighting_draw_begin(struct shader *shader, unsigned long output);
void ammo_counter_lighting_draw_end(void);
void ammo_counter_lighting_forget(void);

int needler_lighting_position(long weapon, real_point3d *position, real_vector3d *direction);

void needler_lighting_material(struct shader *shader, real_rgb_color *color);
void needler_lighting_forget(void);
struct pixel_shader_definition;
void needler_lighting_transparent(struct shader *shader, struct pixel_shader_definition *pixel, int stages);

#endif
