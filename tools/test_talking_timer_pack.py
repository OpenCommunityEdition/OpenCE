import struct
from pathlib import Path

from tools.talking_timer_pack import CLIPS, pack


def test_all_packaged_lines_match_the_recordings(tmp_path):
    root = Path(__file__).resolve().parents[1]
    clips = [root / CLIPS / f"{line:02d}.opus.bin" for line in range(42)]
    output = tmp_path / "talking-timer.bin"
    pack(output, clips)
    data = output.read_bytes()
    offsets = struct.unpack_from("<43I", data)
    assert offsets[0] == 43 * 4
    assert offsets[-1] == len(data)
    for line, clip in enumerate(clips):
        assert data[offsets[line]:offsets[line + 1]] == clip.read_bytes()
