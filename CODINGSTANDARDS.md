# OpenCE — coding standards

Read [AGENTS.md](AGENTS.md) first. Apply these standards to the work at
hand. Leave unrelated code alone.

## Scope and implementation boundaries

Follow [the ownership rules](AGENTS.md#engine-preservation-and-module-ownership).
Check the actual data, who owns it, how long it lives and which decisions
belong to the host or client. Use this table to find the MCC code, then
trace its callers.

| Boundary | Existing MCC-owned modules in `port/linux/game/` |
| --- | --- |
| Map selection, loading, packages and resources | `mcc_main`, `mcc_maps`, `mcc_cache`, `mcc_loading`, `mcc_errors`, `mcc_precache`, `mcc_validation.inl`, `mcc_identity`, `mcc_cache_format`, `mcc_package`, `mcc_resources`, `mcc_tags`, `mcc_tag_validate` |
| Script interpretation, parameters and object names | `mcc_scripts`, `mcc_syntax`, `mcc_script_parameters`, `mcc_script_runtime.inl`, `mcc_script_threads.inl`, `mcc_object_names`, `mcc_game_speed` |
| Checkpoints and campaign state | `mcc_checkpoint`, `mcc_campaign`, `mcc_script_effects`, `mcc_progress` |
| Local package layouts, explicit campaigns and progression | `mcc_maps`, `mcc_main`, with `port/linux/src/mcc_local_package.c` and `mcc_manifest.c`; Android imports in `MccPackageImporter` and `MccImportActivity` |
| Weapon-authored camera selection | `mcc_camera` |
| Camera-relative player projectile rays | `mcc_projectiles` |
| Networking and named-object synchronization | `mcc_server` (dedicated rotation/header validation and catalog), `mcc_network`, `mcc_object_names_network`, `mcc_admission`, `mcc_admission_game`, `mcc_load_network`, `mcc_load_network_game`, `mcc_workshop`, `mcc_share`, `mcc_share_package`, `mcc_share_session`, `mcc_share_stage`, `mcc_share_storage`, `mcc_share_list`, `mcc_share_rules`; metadata checks in `port/linux/src/mcc_share_metadata.c`, file handling in `posix_mcc_share.c` |
| Player inventory, objects, movement penalties, damage impulses, seats and recordings | `mcc_player`, `mcc_first_person.inl`, `mcc_grenades`, `mcc_objects`, `mcc_movement`, `mcc_damage`, `mcc_seats`, `mcc_recordings` |
| Rendering, HUD and audio conversion | `mcc_geometry`, `mcc_bitmaps`, `mcc_texture_cache`, `mcc_environment_shader` (with `port/linux/src/mcc_environment_shader_gl.c`), `mcc_chicago.inl`, `mcc_hud`, `mcc_hud_draw`, `mcc_sprites`, `mcc_particles`, `mcc_audio`, `mcc_vorbis` |
| Menus and pause UI | `mcc_ui`, `mcc_ui_teams`, `mcc_pause`, `mcc_pause_runtime`, `mcc_menu_preview`, `mcc_menu_text` |

### Map compatibility

- Trace the input through loading, conversion and use. Check the format,
  flags, units and bounds. Record the evidence for the interpretation and
  distinguish it from assumptions. Map names, checksums and texture sizes
  alone cannot establish the intended behaviour.
- Check lengths, arithmetic and indices before allocating or reading.
  Reject unsafe or unsupported data with a reason and enough context to
  find it. Do not drop scripts, substitute assets or change gameplay just
  to get a map to load.
- Test equivalent content under a different name and include a case that
  must stay unchanged. Check failed loads, unloading and changing formats.
  Distinguish a successful load from playing a level or finishing it.

## Readability

### Original engine vocabulary

- Keep original names for functions, macros, constants, types, fields and
  variables. Use the same engine term for the same thing at every call site.
  Rename only to correct a misleading name, resolve a real conflict or
  reflect a necessary change in meaning. Explain any non-obvious rename.
- Keep compile-time constants intact. For example, if MCC needs more
  storage, manage it in the MCC module. Leave `MAXIMUM_SQUADS_PER_MAP`
  and `MAXIMUM_PLATOONS_PER_MAP` in place for the original engine.

### References and source provenance

When a name, type or behaviour is uncertain, check nearby callers and
consult the relevant references.

- Use matching program database (PDB) symbols to check original names and
  types where the build records them.
- Publicly available human-authored source code can show how a subsystem
  groups state and how callers use it.
- Publicly available human-authored documentation, such as a format
  specification, can explain what a field represents and which units it uses.

Identify the build, source revision or document section you relied on.
State what remains uncertain. Follow the project's licensing, source
provenance and Xbox SDK rules in `AGENTS.md`.

### Plain language and simple code

- Write names, comments and diagnostics in the words a programmer working
  on this subsystem would use. Say what the function does or the value
  holds. Distinguish an index from a count and ticks from seconds.
- Prefer `player_ui_end_editing_profile()` to inventing a wrapper called
  `invalidate_profile_editing_session()`. Avoid vague labels like
  `context`, `payload` or `manager` when the engine already has a precise
  name. Keep technical terms that carry a specific meaning.
- Keep decisions close to the state they change. Prefer direct conditions,
  early returns and short call paths. Extract a helper for a meaningful
  operation. Avoid chains of wrappers, deep nesting and abstractions for
  hypothetical future uses.
- Keep related fields with the same lifetime together. Use the narrowest
  scope that works. Make it clear who sets, reads and clears shared state.
- Explain constraints in ordinary English. For example, “Saving the
  profile ends the edit.” Skip filler and invented jargon. If a simple
  operation needs a long explanation, simplify the code first.

## Comments

- **Comments explain a non-obvious *why*, never a *what*.** Well-named code already says what it does; a comment earns its place by saying something the code cannot.
- Write one for: a hidden constraint, a workaround for a specific bug, a subtle invariant, a deliberate deviation from convention, or a trap the next reader would otherwise fall into.
- Don't restate what the code does ("// loop over tokens"). Don't reference AGENTS.md rules — the rules live in AGENTS.md.
- Don't write commit-message-style narration ("added X to fix Y") — that belongs in PR descriptions and rots as the codebase evolves.
- **Length follows the reasoning, not a limit.** If the *why* genuinely takes a paragraph — a lock that must be keyed on the file rather than the instance, a guard that must not be narrowed, a measured trade with an accepted cost — write the paragraph. A reason worth recording is worth recording completely. What's forbidden is padding, not length.
- The test is whether removing the comment would let someone reasonably "fix" the code into a bug. If yes, it stays.
- **Match the repository's existing code and comment style.** Before writing, look at how the surrounding code names things and comments functions, and do the same, so new code reads like its neighbours.
- **This codebase's comment format: plain C comments only.**
  - Never `@brief`, `@param`, `@return` or other natspec/Doxygen tags, and no `/**` doc blocks or ` * ` leading-star continuation lines. Continuation lines just carry on under the text.
  - Lowercase sentence fragments that read on from the code: `/* the tunnel's version 2 (0x68 was the first) */`, a function's comment above it says what it gives back or why it exists: `/* how often the host sends again the state a client that joined since */`.
  - A reason inside a function goes in parentheses: `/* (the index buffer's binding is the vertex array's) */`.
  - Inside the decompiled `source/` tree, the comment that introduces a port addition (a new function or global, or an added block inside a decompiled function) starts with `port:` (`/* port: a client of another's game runs at the host's speed */`), so the decompiled original stays distinguishable. A reason further inside port code may stay a plain parenthesised `/* (...) */`, as upstream does.
  - Files start with the upstream header block (`/*` / FILE_NAME.C / blank line / a paragraph / `*/`), section rulers are `/* ---------- name */`.
  - Keep them short; length only where the why needs it (see above).

## Git

- **Upstream PRs:** rebase onto current testing and keep merge commits (`Merge upstream testing`) out of the branch; confirm `ninja android` and the Windows build pass after rebasing code changes, alongside the affected checks required by AGENTS.md. Documentation-only changes need document checks, not game builds.
- Keep commit messages short.
- For features, work with branches, have them reviewed both per-task and as a whole branch before merge.

## Working method

- Ask when a gap or edge case leaves the intended behaviour, scope or a consequential tradeoff unresolved by the instructions and evidence. Explain the options and why the answer matters; continue independent work that does not depend on it.
- Communicate with concise to-do lists
- What Sapien or Guerilla (Halo's Editing Kit) could have resolved is not resolved in code (e.g. hard-coding how a shader behaves for a specific tag).

### Skills to use

- Skills can help with design, planning, debugging, testing and review. Use relevant
  available skills through the tools the environment provides, reading their current
  instructions and any templates needed for the task before applying them.
- A particular skill package or tool is not a prerequisite for contributing. An
  equivalent workflow is sufficient; do not require an installation just to proceed.

### Testing and review

- Use mutation tests selectively to check that a regression test catches the intended
  fault. Run them in isolated temporary copies, never a shared live checkout, and
  remove deliberate faults before handing the work back.
- For reproducible bugs and new logic, prefer a failing regression test that exercises
  the real implementation, then implement the change and verify it passes. If an
  automated regression is impractical, explain why and record the alternative check.
  Documentation, investigations and upstream merges do not need artificial failing
  tests; use checks appropriate to the work without waiving AGENTS.md requirements.
- Choose tests by the failures they catch, not their size relative to the code.
  Preserve distinct boundary, lifecycle, platform, map-compatibility and network
  cases, including wire format, untrusted input and authority. Include longer
  sequences and reusable live-run tooling when needed to reproduce a regression;
  document any local-only prerequisites and keep retail assets out of the repository.
- Work within the agreed scope. Resolve routine choices from the instructions and
  evidence, explain consequential decisions, and ask about unresolved tradeoffs or
  changes to scope before implementing them. Do not repeat an approval already given.
  Specific approval requirements in AGENTS.md still apply.
- Scale the [final review](AGENTS.md#final-review) to the risk. Break
  substantial work into steps that can each be reviewed and tested.
- Be conservative where it's costly to be wrong. For correctness/security/trust-critical
  logic, seek independent review where available and report unresolved uncertainty.
  Distinguish self-review from independent review; neither replaces validation.
- Delegation and model selection depend on the task, available tools and the user's
  instructions. No particular provider, model or subagent workflow is required.
  Delegate only when permitted and when the separate context, tests or review justify
  the handoff cost. Working directly still requires the same review and verification.
- Check the result in a real run where feasible. For visual changes inspect
  the actual output. Report failures, limitations and skipped checks.

### Final pass

- Read the combined diff from its callers, including declarations, settings,
  build changes, tests and docs. Keep unrelated renames and formatting out.
- Remove dead code, redundant checks, conversions, aliases, temporary
  variables, wrappers and unused includes. Reuse existing functions and
  constants where their meaning matches. Remove temporary instrumentation,
  abandoned approaches and stale comments.
- Check for repeated work, allocations and retained resources, especially
  in rendering, simulation and networking. Justify changes with concrete
  evidence and measure any claimed speedup. Preserve deterministic results.
- Check all supported configurations before dropping a stub or dependency.
  Keep bounds checks, diagnostics, compatibility paths, source credits and
  evidence. Keep separate implementations where isolation requires them.
- Share test setup and duplicate controls where practical. Keep distinct
  failure, boundary, lifecycle, platform and map cases. Never weaken a test
  to make it pass.
- Simplify only within scope. A smaller diff is useful when it is still
  correct and easy to read. A sound implementation needs no cosmetic rewrite.
