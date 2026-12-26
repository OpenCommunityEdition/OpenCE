"""display.hdr's default curve: the picture as drawn, its brightest light rolled off, and no hole where a blend broke."""
import re
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import CHECK_FAILED, build, function, mutated, read, run

CONTROLS = {
    # (max alone, which lets what is not a number through)
    "holes": ("usable", ("value >= 0.0 ? min(value, 65504.0) : 0.0", "value < 0.0 ? 0.0 : value"), "usable"),
    # (the extended Reinhard curve goes on past its white point)
    "past-peak": ("neutral_rolled", ("return min(", "return max("), "rolled"),
    # (a fire's heart in one flat colour)
    "no-fade": ("neutral_fade", ("1.0 - 1.0 / (FADE * (largest - rolled) / peak + 1.0)", "0.0"), "fade"),
}


def text(name):
    source = read("port/linux/src/xgpu_post.c")
    start = source.index(f"static const char {name}[] =")
    lines = re.findall(r'^\t"(.*)";?$', source[start:source.index('}\\n";', start) + 5], re.M)
    return "".join(lines).replace("\\n", "\n").replace("\\t", "\t")


def shader(control=None):
    curve = text("tone_map_source")
    sources = {"usable": text("usable_light"), "extended_reinhard": curve, "neutral_rolled": curve, "neutral_fade": curve}
    code = re.findall(r"^const float (?:KNEE|WHITE|FADE) = [\d.]+;$", curve, re.M)
    assert len(code) == 3
    code = [line.replace("const float", "static const float") for line in code]
    for name, source in sources.items():
        body = function(source, name)
        if control and CONTROLS[control][0] == name:
            body = mutated(body, *CONTROLS[control][1])
        code.append(body)
    return (("curve.inc", "\n".join(code)),)


@pytest.mark.parametrize("case", ["usable", "rolled", "fade"])
def test_case(case):
    status, output = run(build("tone_mapping", shader()), case)
    assert status == 0, output


@pytest.mark.parametrize("control", CONTROLS)
def test_negative_control(control):
    status, output = run(build("tone_mapping", shader(control)), CONTROLS[control][2])
    assert status == CHECK_FAILED, f"{control} escaped its check: {output}"


def test_every_reader_of_the_float_buffer_drops_what_is_not_light():
    source = read("port/linux/src/xgpu_post.c")
    program = function(source, "program_build")
    for piece in ("tone_map_source", "hdr_bloom_source_light"):
        for use in re.findall(r"xgpu_text_append\([^;]*\b%s\b[^;]*;" % piece, program):
            assert "usable_light" in use, use
        assert "usable(encoded.r), usable(encoded.g), usable(encoded.b)" in source[source.index(piece + "[] ="):]


def test_the_default_leaves_the_picture_as_drawn():
    assert re.search(r'"display\.hdr_tone_mapping", _config_string, "\\"neutral\\""', read("port/linux/src/port_config.c"))
