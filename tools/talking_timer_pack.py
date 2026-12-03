"""Pack the talking timer's Opus clips as a seekable file beside the game."""

import struct
import sys
from pathlib import Path

CLIPS = Path("port/assets/sound/talking_timer")
NOTICE = CLIPS / "LICENSE"
NAME = "talking-timer.bin"


def build(n, platform, directory):
    script = Path("tools/talking_timer_pack.py")
    clips = [CLIPS / f"{line:02d}.opus.bin" for line in range(42)]
    rule = f"{platform}_talking_timer"
    n.rule(name=rule, command=f"$python {script} $out $in", description="PACK $out")
    output = directory / NAME
    n.build(outputs=output, rule=rule, inputs=clips, implicit=[script])
    return output


def pack(output, sources):
    clips = [source.read_bytes() for source in sources]
    # Little-endian 32-bit offsets, including the end of the last clip.
    offsets = [4 * (len(clips) + 1)]
    for clip in clips:
        if not 0 < len(clip) <= 8192:
            raise ValueError("talking timer clip exceeds the reader's bounds or is empty")
        offsets.append(offsets[-1] + len(clip))
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_bytes(struct.pack(f"<{len(offsets)}I", *offsets) + b"".join(clips))


if __name__ == "__main__":
    pack(Path(sys.argv[1]), [Path(path) for path in sys.argv[2:]])
