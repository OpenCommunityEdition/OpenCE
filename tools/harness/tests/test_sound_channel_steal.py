"""Effects never take music's or scripted dialogue's channel (OpenH1 issue 1125); the pools' sizes: test_sound_channel_pools."""
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import CHECK_FAILED, build, run
from harness.audio import channel_selection

CASES = ["music-kept", "speech-kept", "music-takes-effects-channel", "effects-as-before",
         "combat-chatter", "chatter-can-be-preempted", "scripted-classes", "protected-priorities"]
NEGATIVE_CONTROLS = {
    # the class priorities alone, as before the fix: a weapon (4) takes music's (2) channel
    "priorities-alone": (("if (challenger_kept != sound_class_is_music_or_scripted_dialogue(", "if (FALSE && ("), "music-kept"),
}


@pytest.mark.parametrize("case", CASES)
def test_case(case):
    status, output = run(build("sound_channel_steal", channel_selection()), case)
    assert status == 0, output


@pytest.mark.parametrize("control", NEGATIVE_CONTROLS)
def test_negative_control(control):
    fault, case = NEGATIVE_CONTROLS[control]
    status, output = run(build("sound_channel_steal", channel_selection(fault)), case)
    assert status == CHECK_FAILED, f"{control} escaped {case}: {output}"
