/*
SHADER_PRECOMPILE.H

Pure stateless game-side shader universe enumerator. Walks the loaded map's
shader tags and the engine's fixed pass recipes, emitting pixel shader
specifications to d3d8_gl.c without touching live rendering state, targets,
textures, or world simulation.
*/

#ifndef __SHADER_PRECOMPILE_H
#define __SHADER_PRECOMPILE_H
#pragma once

void shader_precompile_vertex_shaders(void);
void shader_precompile_new_map(void);

#endif /* __SHADER_PRECOMPILE_H */
