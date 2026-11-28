"""Add a timeline instance of the compiled recorder to a local copy of PB2."""
import argparse
import lzma
import os
from pathlib import Path
import struct
import tempfile
import zlib


def read_movie(path):
    data = path.read_bytes()
    size = int.from_bytes(data[4:8], "little") - 8
    if data[:3] == b"FWS":
        body = data[8:]
    elif data[:3] == b"CWS":
        body = zlib.decompress(data[8:])
    elif data[:3] == b"ZWS":
        # SWF stores the five LZMA properties separately and permits no end marker.
        prop = data[12]
        filters = [{"id": lzma.FILTER_LZMA1, "lc": prop % 9, "lp": prop // 9 % 5,
                    "pb": prop // 45, "dict_size": int.from_bytes(data[13:17], "little")}]
        body = lzma.LZMADecompressor(lzma.FORMAT_RAW, filters=filters).decompress(data[17:])
    else:
        raise ValueError(f"Unrecognized SWF header in {path}")
    if len(body) != size:
        raise ValueError(f"Incomplete movie in {path}")
    offset = (5 + 4 * (body[0] >> 3) + 7) // 8 + 4
    return data[3], body[:offset], body[offset:]


def tags(data):
    pos = 0
    while pos < len(data):
        start = pos
        header, = struct.unpack_from("<H", data, pos)
        pos += 2
        size = header & 63
        if size == 63:
            size, = struct.unpack_from("<I", data, pos)
            pos += 4
        end = pos + size
        if end > len(data):
            raise ValueError("Truncated SWF tag")
        yield header >> 6, data[pos:end], start
        pos = end


def tag(kind, content):
    return struct.pack("<HI", kind << 6 | 63, len(content)) + content


def symbols(payload):
    offset = 2
    for _ in range(int.from_bytes(payload[:2], "little")):
        number, = struct.unpack_from("<H", payload, offset)
        end = payload.index(0, offset + 2)
        yield number, payload[offset + 2:end]
        offset = end + 1


def build(game, recorder, output):
    if output.resolve() in (game.resolve(), recorder.resolve()):
        raise ValueError("Choose a separate output path")
    version, header, timeline = read_movie(game)
    _, _, recorder_timeline = read_movie(recorder)
    abc = [tag(82, data) for kind, data, _ in tags(recorder_timeline) if kind == 82]
    game_tags = list(tags(timeline))
    classes = dict(pair for kind, data, _ in game_tags if kind == 76 for pair in symbols(data))
    if classes.get(0) != b"pb2_re34_fla.MainTimeline" or b"PB2Capture" in classes.values():
        raise ValueError("Expected an original PB2 MainTimeline movie")
    if not abc or not any((0, b"PB2Capture") in list(symbols(data))
                           for kind, data, _ in tags(recorder_timeline) if kind == 76):
        raise ValueError("Expected the compiled PB2Capture recorder")

    # Character definitions may also appear inside nested timelines.
    definitions = {2, 6, 7, 10, 11, 14, 20, 21, 22, 32, 33, 34, 35, 36, 37, 39,
                   46, 48, 60, 75, 83, 84, 87, 90, 91}
    def character_ids(entries):
        for kind, data, _ in entries:
            if kind in definitions:
                yield int.from_bytes(data[:2], "little")
            if kind == 39:
                yield from character_ids(tags(data[4:]))

    sprite = max(character_ids(game_tags)) + 1
    depth_offsets = {4: 2, 26: 1, 70: 2}
    depths = {struct.unpack_from("<H", data, depth_offsets[kind])[0]
              for kind, data, _ in game_tags if kind in depth_offsets}
    depth = next(i for i in range(65534, 0, -1) if i not in depths)
    first_frame = next(start for kind, _, start in game_tags if kind == 1)
    # Keep the original stage, document class, bytecode, Flash attributes and frames.
    overlay = b"".join(abc) + tag(39, struct.pack("<HHHH", sprite, 1, 1 << 6, 0))
    overlay += tag(76, struct.pack("<HH", 1, sprite) + b"PB2Capture\0")
    overlay += tag(26, struct.pack("<BHH", 0x06, depth, sprite) + b"\0")
    body = header + timeline[:first_frame] + overlay + timeline[first_frame:]
    movie = b"CWS" + bytes([version]) + struct.pack("<I", len(body) + 8) + zlib.compress(body, 3)
    output.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.NamedTemporaryFile(dir=output.parent, delete=False) as tmp:
        tmp.write(movie)
    try:
        os.replace(tmp.name, output)
    finally:
        Path(tmp.name).unlink(missing_ok=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("game", "recorder", "output"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    build(args.game, args.recorder, args.output)
