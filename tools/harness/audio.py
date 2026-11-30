"""Audio fixtures use the production structures, enums and capacities."""

import re

from harness import constant, enum_with, function, mutated, read, structure


def class_table():
    """The game's sound class table and names (sound_classes.c), with the class enum: a fixture's
    sound_classes[] and sound_class_names[]."""
    source = read("source/sound/sound_classes.c")
    macro = re.search(r"^#define SOUND_CLASS_DEFINITION\(.*?[^\\]\n", source, re.M | re.S).group(0)
    tables = [source[source.index(start):source.index("};", source.index(start)) + 2]
              for start in ["struct sound_class_definition sound_classes[", "char const *sound_class_names["]]
    return "\n".join([f"#define NUMBER_OF_SOUND_CLASSES {constant(source, 'NUMBER_OF_SOUND_CLASSES')}",
                      enum_with(read("source/sound/sound_classes.h"), "_sound_class_music"), macro, *tables])


def manager_types():
    manager = read("source/sound/sound_manager.c")
    # The symbol table comment contains enum spellings before their declarations.
    manager = manager[manager.index("/* ---------- constants */"):]
    definitions = read("source/sound/sound_definitions.h")
    classes = read("source/sound/sound_classes.h")
    text = "typedef unsigned short word;\nstruct sound_preferences;\n"
    for source, member in [(manager, "_sound_impulse ="), (manager, "_sound_waiting_for_cache_bit"),
                           (manager, "_sound_channel_idle"), (manager, "_sound_fade_mode_linear"),
                           (manager, "_fade_in_at_start_bit"), (manager, "_sound_spatialization_mode_none"),
                           (definitions, "_sound_definition_linked_permutations_bit"),
                           (definitions, "_looping_sound_fake_impulse_sound_bit"),
                           (read("source/sound/sound_manager.h"), "_looping_sound_refresh_start"),
                           (read("port/linux/game/coop_sound_sync.h"), "_coop_sound_sync_start_part"),
                           (read("port/linux/game/coop_sound_sync.h"), "_coop_sound_sync_play")]:
        text += enum_with(source, member) + "\n"
    for source, names in [(classes, ["MAXIMUM_SOUND_INSTANCES_PER_DEFINITION",
                                     "MAXIMUM_SOUND_INSTANCES_PER_OBJECT_PER_DEFINITION"]),
                          (definitions, ["MAXIMUM_DETAIL_SOUNDS_PER_LOOPING_SOUND"]),
                          (read("source/networking/network_connection.h"), ["MAXIMUM_NUMBER_OF_LOCAL_PLAYERS"])]:
        for name in names:
            text += f"#define {name} {constant(source, name)}\n"
    for path, names in [
        ("source/math/real_math.h", ["real_matrix4x3"]),
        ("source/tag_files/tag_groups.h", ["tag_block", "tag_reference", "tag_data"]),
        ("source/objects/objects.h", ["location"]),
        ("source/sound/game_sound.h", ["sound_location"]),
        ("source/sound/sound_environment_definitions.h", ["sound_environment_definition"]),
        ("source/sound/sound_definitions.h", ["real_bounds", "sound_permutation", "sound_pitch_range",
          "sound_definition", "looping_sound_scale_modifiers", "looping_sound_track", "looping_sound_definition"]),
        ("source/sound/sound_classes.h", ["sound_class_definition"]),
        ("source/sound/sound_manager.c", ["sound_source", "sound_listener", "sound_channel_datum",
          "sound_channel_summary", "platform_sound_channel_properties", "platform_sound_listener_properties",
          "sound_datum", "looping_sound_datum", "sound_platform_definition", "sound_manager_globals"]),
    ]:
        for name in names:
            text += structure(read(path), name) + "\n"
            if name == "real_matrix4x3":
                text += "typedef struct real_matrix4x3 real_matrix4x3;\n"
    return text


def channel_selection(fault=None):
    """Production channel eligibility and priority rules shared by the contention and pool tests."""
    manager = read("source/sound/sound_manager.c")
    code = "\n".join(function(manager, name) for name in (
        "sound_valid_for_channel", "sound_class_is_music_or_scripted_dialogue",
        "sound_preempts_sound", "sound_find_best_channel",
    ))
    if fault:
        code = mutated(code, *fault)
    declarations = manager[manager.index("/* ---------- constants */"):]
    types = manager_types() + enum_with(declarations, "_sound_channel_3d_bit") + "\n"
    return (("types.inc", types), ("classes.inc", class_table()), ("under_test.inc", code))


def mixer_source(source=None):
    """The shared backend with its private DSP includes, for source-based tests."""
    text = source if source is not None else read("port/linux/src/dsound_sdl.c")
    for name in ("dsound_xbox_types.h", "xbox_adpcm.h", "dsound_xbox_hrtf.inl", "dsound_xbox_reverb.inl", "dsound_xbox_lfe.inl"):
        text = text.replace(f'#include "{name}"', read("port/linux/src/" + name))
    return text


def stream_types():
    backend = mixer_source()
    game = read("source/sound/sound_dsound_xbox.c")
    xdk = read("port/include/xdk/xdk_pdb.h")
    text = """typedef unsigned long DWORD, ULONG;
typedef long LONG, HRESULT;
typedef int BOOL;
typedef void *LPVOID, *LPDIRECTSOUND, *LPDIRECTSOUNDBUFFER;
#ifndef _WIN32
typedef long long __int64;
#endif
typedef void (*LPFNXMEDIAOBJECTCALLBACK)(void *, void *, unsigned long);
#define CALLBACK
#define STDMETHODCALLTYPE
#define S_OK 0
"""
    statuses = read("port/include/xdk/xdk_dsound.h")
    for name in ["XMEDIAPACKET_STATUS_SUCCESS", "XMEDIAPACKET_STATUS_FLUSHED",
                 "XMEDIAPACKET_STATUS_FAILURE", "XMEDIAPACKET_STATUS_PENDING"]:
        # These SDK status expressions include casts, unlike integer capacities.
        text += next(line for line in statuses.splitlines() if line.startswith("#define " + name + " ")) + "\n"
    for name in ["MAXIMUM_STREAM_PACKETS", "RESAMPLER_HISTORY", "MAXIMUM_OUTPUT_CHANNELS", "CUT_FADE_FRAMES"]:
        text += f"#define {name} {constant(backend, name)}\n"
    for name in ["MAXIMUM_SOUND_CHANNELS", "NUMBER_OF_SOUND_CHANNEL_TYPES"]:
        text += f"#define {name} {constant(game, name)}\n"
    text += enum_with(game, "_sound_channel_idle") + "\n"
    text += structure(xdk, "IDirectSoundStream") + "\n"
    text += structure(xdk, "_XMEDIAPACKET") + "\n"
    text += structure(xdk, "_DSCAPS") + "\n"
    text += """typedef struct IDirectSoundStream IDirectSoundStream, *LPDIRECTSOUNDSTREAM;
typedef struct _XMEDIAPACKET XMEDIAPACKET;
typedef struct _DSCAPS DSCAPS;
"""
    text += structure(read("source/sound/sound_environment_definitions.h"), "sound_environment_definition") + "\n"
    for name in ["sound_virtual_channel", "sound_channel", "dsound_globals"]:
        text += structure(game, name) + "\n"
    for name in ["HRTF_FRAMES", "HRTF_BANDS"]:
        text += f"#define {name} {constant(backend, name)}\n"
    text += structure(backend, "hrtf_parameters") + "\n"
    for name in ["voice_packet", "sdl_stream"]:
        text += structure(backend, name) + "\n"
    return text


def permutation_picker():
    """sound_definitions.c's pick of a pitch range's next permutation (sound_definition_next_permutation)
    with what it calls: the played bits of a range's permutations past 32 kept apart (OpenH1 issue 1170)"""
    picker = read("source/sound/sound_definitions.c")
    picker = picker[picker.index("/* ---------- constants */"):]
    names = ["try_to_reset_permutations", "sound_definitions_played_beyond_clear", "sound_pitch_range_played_beyond_release", "sound_pitch_range_played_beyond",
             "sound_pitch_range_permutation_played", "sound_pitch_range_permutation_set_played",
             "try_to_reset_permutations_beyond", "sound_definition_next_permutation"]
    table = "static struct sound_played_beyond_table sound_played_beyond_table;"
    assert table in picker, "sound_definitions.c's table of played bits past 32 is not where it was"
    macros = "#define LONG_BITS 32\n#define LONG_BITS_BITS 5\n"
    macros += "\n".join(line for line in read("source/cseries/cseries.h").splitlines() if line.startswith("#define BIT_VECTOR_"))
    return "\n".join([macros, enum_with(picker, "SOUND_PLAYED_BEYOND_LONGS"), structure(picker, "sound_played_beyond"),
                      structure(picker, "sound_played_beyond_table"), table,
                      *(function(picker, name) for name in names)]) + "\n"
