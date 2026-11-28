from array import array
from pathlib import Path
import gzip
import hashlib
import json
import re
import struct
import sys

def load_source(directory, name, digest_map):
    data = gzip.decompress((directory / (name + ".gz")).read_bytes())

    if hashlib.sha256(data).hexdigest() != digest_map[name]:
        raise ValueError("Mozc source digest mismatch: " + name)

    return data

def build_boundary(pos_list, rule_text):
    row_list = [0] * len(pos_list)

    for line in reversed(rule_text.splitlines()):
        if not line.strip() or line.lstrip().startswith("#"):
            continue

        left, right, boundary = line.split()
        left_pattern = re.compile(left.replace("*", "[^,]+"))
        right_pattern = re.compile(right.replace("*", "[^,]+"))
        mask = sum(1 << index for index, pos in enumerate(pos_list) if right_pattern.match(pos))

        for index, pos in enumerate(pos_list):
            if left_pattern.match(pos):
                if boundary == "true":
                    row_list[index] |= mask
                else:
                    row_list[index] &= ~mask

    row_list[0] = (1 << len(pos_list)) - 1
    stride = (len(pos_list) + 7) // 8
    return b"".join((row | 1).to_bytes(stride, "little") for row in row_list)

def apply_sentence_penalty(matrix, pos_list, rule_text):
    rule_map = {"PREFIX": [], "SUFFIX": []}

    for line in rule_text.splitlines():
        if not line.strip() or line.startswith("#"):
            continue

        side, pattern, cost = line.split()[: 3]
        expression = pattern.replace("*", "[^,]+")

        if not pattern.endswith(","):
            expression += "(?:,|$)"

        rule_map[side].append((re.compile(expression), int(cost)))

    # BOS is row zero and EOS is column zero.
    for index, pos in enumerate(pos_list[1: ], start = 1):
        for side, offset in (("PREFIX", index), ("SUFFIX", index * len(pos_list))):
            matrix[offset] += next((cost for pattern, cost in rule_map[side] if pattern.match(pos)), 0)

def compile_dictionary(directory, output):
    origin = json.loads((directory.parent / "resource_origin.json").read_text(encoding = "utf-8"))
    digest_map = {Path(record["source_path"]).name: record["sha256"] for record in origin["source_list"]}
    pos_list = [line.split(" ", 1)[1] for line in load_source(directory, "id.def", digest_map).decode().splitlines()]
    boundary = build_boundary(pos_list, load_source(directory, "segmenter.def", digest_map).decode())
    line_list = iter(load_source(directory, "connection_single_column.txt", digest_map).splitlines())
    dimension = int(next(line_list))
    matrix = array("H", map(int, line_list))

    if (dimension != len(pos_list)) or (len(matrix) != (dimension ** 2)):
        raise ValueError("Invalid connection matrix dimensions")

    apply_sentence_penalty(matrix, pos_list, load_source(directory, "boundary.def", digest_map).decode())
    kana_request = "おねがい".encode()
    kanji_request = "お願い".encode()
    row_list = []

    for index in range(10):
        for line in load_source(directory, f"dictionary{index:02d}.txt", digest_map).splitlines():
            reading, left, right, cost, surface = line.split(b"\t")[: 5]
            row_list.append((reading, surface, int(left), int(right), int(cost)))

            # Preserve POS and inflection of compound entries when offering conventional kanji spelling.
            if kana_request in surface:
                row_list.append((reading, surface.replace(kana_request, kanji_request), int(left), int(right), int(cost) - 1,))

    row_list.sort()
    pool = bytearray()
    offset_map = {}

    def get_offset(value):
        if value not in offset_map:
            offset_map[value] = len(pool)
            pool.extend(value + b"\0")

        return offset_map[value]

    record_buffer = bytearray()
    block_size = 128

    for start in range(0, len(row_list), block_size):
        block = row_list[start: start + block_size]

        def get_score(index):
            reading, surface, left, right, cost = block[index]
            return (matrix[left] + cost) + matrix[right * dimension]

        rank_list = sorted(range(len(block)), key = get_score)

        for row, rank in zip(block, rank_list):
            reading, surface, left, right, cost = row
            record_buffer.extend(struct.pack("<IIHHhH", get_offset(reading), get_offset(surface), left, right, cost, rank))

    if sys.byteorder != "little":
        matrix.byteswap()

    temporary = output.with_suffix(".tmp")

    with temporary.open("wb") as stream:
        stream.write(struct.pack("<4sIII", b"JPD1", len(row_list), dimension, len(pool)))
        stream.write(record_buffer)
        matrix.tofile(stream)
        stream.write(boundary)
        stream.write(pool)

    temporary.replace(output)

if __name__ == "__main__":
    compile_dictionary(Path(sys.argv[1]), Path(sys.argv[2]))