/*
FORGE_SIDECAR.H

Read-only runtime loader and playback for OpenCE Forge .txt map sidecars
using active-map [MAP] tags (Phase 1).
*/

#ifndef __FORGE_SIDECAR_H
#define __FORGE_SIDECAR_H

/* ---------- prototypes/FORGE_SIDECAR.C */

int forge_sidecar_uses_team_starts(void);
void forge_sidecar_prepare_map(char const *map_name);
void forge_sidecar_dispose_map(void);
void forge_sidecar_clear_selection(void);
void forge_sidecar_set_selected_leaf(char const *leaf, char const *base_map);
char const *forge_sidecar_get_selected_leaf(void);

boolean forge_sidecar_choose_multiplayer_map(
	short level_index);

void forge_sidecar_tick(
	void);

int forge_validate_map_leaf(
	char const *leaf);

int forge_sidecar_verify_checksum(
	char const *text_buf,
	size_t text_len);

int forge_sidecar_should_skip_netgame_equipment_spawn(
	long equipment_block_index);

#endif
