import argparse
import hashlib
import json
import re
from pathlib import Path
from dictionary_entry import encode_json, merge_entry, parse_tsv, replace_file
from scel_reader import scel_reader
DICTIONARY_NAME = "easyvrui_user"
RESOURCE_DIRECTORY = Path(__file__).resolve().parent.parent / "resources"
DICTIONARY_HEADER = ('---\nname: easyvrui_user\nversion: "{version}"\nsort: by_weight\nuse_preset_vocabulary: false\n...\n')

def read_text(data, encoding):
    if encoding is not None:
        return data.decode(encoding)

    return data.decode("utf-16" if data.startswith((b"\xff\xfe", b"\xfe\xff")) else "utf-8-sig")

def read_existing_dictionary(path):
    if not path.is_file():
        return []

    text = path.read_text(encoding = "utf-8-sig")
    header, separator, body = text.partition("\n...\n")

    if not separator or (re.search(r"(?m)^name: easyvrui_user$", header) is None):
        raise ValueError("Existing easyvrui_user.dict.yaml has an unsupported header; preserve or rename it before importing")

    return parse_tsv(body)

def read_source(path, encoding, default_weight):
    data = path.read_bytes()

    if path.suffix.lower() == ".scel":
        entry_list = scel_reader(data).read_entry_list()
        source_format = "SCEL"
    else:
        entry_list = parse_tsv(read_text(data, encoding), default_weight)
        source_format = "TSV"

    if not entry_list:
        raise ValueError(str(path) + ": no dictionary entry")

    return entry_list, {"name": path.name, "sha256": hashlib.sha256(data).hexdigest(), "format": source_format, "entry_count": len(entry_list),}

def import_dictionary(source_path_list, user_directory, encoding = None, default_weight = 1):
    user_directory = user_directory.resolve()

    if user_directory.is_relative_to(RESOURCE_DIRECTORY.resolve()):
        raise ValueError("Choose the IME user directory; packaged resources are not a personal dictionary destination")

    target_path = user_directory / (DICTIONARY_NAME + ".dict.yaml")
    origin_path = user_directory / (DICTIONARY_NAME + "_origin.json")
    entry_map = {}

    for entry in read_existing_dictionary(target_path):
        merge_entry(entry_map, entry)

    source_record_list = []

    if origin_path.is_file():
        existing_origin = json.loads(origin_path.read_text(encoding = "utf-8"))

        if not isinstance(existing_origin, dict):
            raise ValueError("Existing dictionary origin must be a JSON object")

        existing_source_record_list = existing_origin.get("source_file_list", [])

        if not isinstance(existing_source_record_list, list) or any(not isinstance(record, dict) for record in existing_source_record_list):
            raise ValueError("Existing dictionary source_file_list must be an array of objects")

        source_record_list.extend(existing_source_record_list)

    for path in source_path_list:
        entry_list, source_record = read_source(path, encoding, default_weight)

        for entry in entry_list:
            merge_entry(entry_map, entry)

        source_record_list.append(source_record)

    body = "".join(((((word + "\t") + code) + "\t") + str(weight)) + "\n" for (word, code), weight in sorted(entry_map.items(), key = lambda item: (item[0][1], -item[1], item[0][0])))
    version = hashlib.sha256(body.encode("utf-8")).hexdigest()
    dictionary_data = (DICTIONARY_HEADER.format(version = version) + body).encode("utf-8")
    origin = {"dictionary": DICTIONARY_NAME, "sha256": hashlib.sha256(dictionary_data).hexdigest(), "entry_count": len(entry_map), "source_file_list": source_record_list, "source_policy": "Only user-supplied local files; the importer does not grant rights to the data or distribute original files.", "frequency_policy": "Retain TSV integer frequencies and the SCEL unsigned little-endian 16-bit value at the start of each extension exactly. The SCEL field is commonly treated as frequency; its vendor semantics are undocumented. Use the highest weight for identical text and normalized pinyin; use default_weight only when TSV omits frequency.", "activation": "Restart the Chinese IME to deploy the user dictionary through pinyin_simp import_tables.", "format_reference_url": "https://github.com/lewangdev/scel2txt#readme",}
    user_directory.mkdir(parents = True, exist_ok = True)
    previous_dictionary = target_path.read_bytes() if target_path.is_file() else None
    replace_file(target_path, dictionary_data)

    try:
        replace_file(origin_path, encode_json(origin))
    except OSError:
        if previous_dictionary is None:
            target_path.unlink(missing_ok = True)
        else:
            replace_file(target_path, previous_dictionary)

        raise

    return origin

def run_import():
    parser = argparse.ArgumentParser(description = "Import local SCEL or TSV files that you have permission to use into the Chinese IME user directory. Close the IME before importing; restart it to deploy.")
    parser.add_argument("source", metavar = "SOURCE", nargs = "+", type = Path)
    parser.add_argument("--user-directory", required = True, type = Path)
    parser.add_argument("--encoding", choices = ("utf-8-sig", "utf-16", "gb18030"), help = "TSV encoding; default detects UTF-16 BOM, otherwise UTF-8",)
    parser.add_argument("--default-weight", type = int, default = 1, help = "Frequency for two-column TSV rows only")
    option = parser.parse_args()

    try:
        if option.default_weight < 0:
            raise ValueError("Default frequency must be nonnegative")

        origin = import_dictionary(option.source, option.user_directory, option.encoding, option.default_weight)
    except (OSError, ValueError) as error:
        parser.exit(1, ("Dictionary import failed: " + str(error)) + "\n")

    print(json.dumps({"dictionary": str(option.user_directory / (DICTIONARY_NAME + ".dict.yaml")), "entry_count": origin["entry_count"], "sha256": origin["sha256"], "next_step": origin["activation"],}, ensure_ascii = False,))

if __name__ == "__main__":
    run_import()