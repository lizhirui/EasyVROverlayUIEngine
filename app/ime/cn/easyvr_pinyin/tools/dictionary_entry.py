import json
import math
import os
import re
import tempfile
import unicodedata
from pathlib import Path
CODE_PATTERN = re.compile(r"[a-z]+(?: [a-z]+)*")

def replace_file(path, data):
    temporary_path = None

    try:
        with tempfile.NamedTemporaryFile(dir = path.parent, prefix = path.name + ".", suffix = ".tmp", delete = False) as stream:
            temporary_path = Path(stream.name)
            stream.write(data)

        os.replace(temporary_path, path)
    finally:
        if (temporary_path is not None) and temporary_path.exists():
            temporary_path.unlink()

def encode_json(value):
    line_list = []

    for line in json.dumps(value, ensure_ascii = False, indent = 4).splitlines():
        if line.endswith((": {", ": [")):
            indent = line[: len(line) - len(line.lstrip(" "))]
            line_list.extend((line[: -2], indent + line[-1]))
        else:
            line_list.append(line)

    return "\n".join(line_list).encode("utf-8")

def normalize_code(code):
    code = unicodedata.normalize("NFD", code.lower()).replace("u\u0308", "v")
    code = "".join(character for character in code if not unicodedata.combining(character))
    code = " ".join(code.replace("'", " ").split())

    if CODE_PATTERN.fullmatch(code) is None:
        raise ValueError("Unsupported pinyin spelling: " + repr(code))

    return code

def validate_entry(word, code, weight):
    if (not word or (word != word.strip()) or word.startswith("#") or any(unicodedata.category(character) in ("Cc", "Cs", "Zl", "Zp") for character in word)):
        raise ValueError("Dictionary text is empty or contains invalid Unicode")

    if isinstance(weight, bool) or not isinstance(weight, int) or (weight < 0):
        raise ValueError("Frequency must be a nonnegative integer")

    try:
        finite = math.isfinite(float(weight))
    except OverflowError as error:
        raise ValueError("Frequency exceeds the finite Rime double range") from error

    if not finite:
        raise ValueError("Frequency exceeds the finite Rime double range")

    return word, normalize_code(code), weight

def merge_entry(entry_map, entry):
    word, code, weight = validate_entry(*entry)
    key = (word, code)
    entry_map[key] = max(entry_map.get(key, weight), weight)

def parse_tsv(text, default_weight = 1):
    result = []

    for line_number, line in enumerate(text.splitlines(), start = 1):
        if not line.strip() or line.startswith("#"):
            continue

        field_list = line.split("\t")

        if (not result) and (field_list in [["text", "code", "weight"], ["word", "pinyin", "frequency"]]):
            continue

        if len(field_list) == 2:
            field_list.append(str(default_weight))

        if (len(field_list) != 3) or (re.fullmatch(r"[0-9]+", field_list[2]) is None):
            raise ValueError(("TSV line " + str(line_number)) + ": expected text, pinyin, optional integer frequency")

        try:
            result.append(validate_entry(field_list[0], field_list[1], int(field_list[2])))
        except ValueError as error:
            raise ValueError((("TSV line " + str(line_number)) + ": ") + str(error)) from error

    return result