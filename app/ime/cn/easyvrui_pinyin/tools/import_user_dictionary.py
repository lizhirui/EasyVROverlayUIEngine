import argparse
from base64 import b64decode, b64encode
import hashlib
import json
import msvcrt
import os
import re
import subprocess
from pathlib import Path
import dictionary_entry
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

def import_dictionary(source_path_list, user_directory, encoding = None, default_weight = 1, prepare_command = None):
    user_directory = user_directory.resolve()

    if user_directory.is_relative_to(RESOURCE_DIRECTORY.resolve()):
        raise ValueError("Choose the IME user directory; packaged resources are not a personal dictionary destination")

    source_list = [read_source(path, encoding, default_weight) for path in source_path_list]
    user_directory.mkdir(parents = True, exist_ok = True)

    with (user_directory / ".easyvrui.import.lock").open("a+b") as lock:
        lock.seek(0)
        msvcrt.locking(lock.fileno(), msvcrt.LK_LOCK, 1)
        return publish_dictionary(source_list, user_directory, prepare_command)

def publish_dictionary(source_list, user_directory, prepare_command):
    target_path = user_directory / (DICTIONARY_NAME + ".dict.yaml")
    origin_path = user_directory / (DICTIONARY_NAME + "_origin.json")
    journal_path = user_directory / ".easyvrui.import.json"
    recover_dictionary(target_path, origin_path, journal_path)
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

    for entry_list, source_record in source_list:
        for entry in entry_list:
            merge_entry(entry_map, entry)

        source_record_list.append(source_record)

    body = "".join(((((word + "\t") + code) + "\t") + str(weight)) + "\n" for (word, code), weight in sorted(entry_map.items(), key = lambda item: (item[0][1], -item[1], item[0][0])))
    version = hashlib.sha256(body.encode("utf-8")).hexdigest()
    dictionary_data = (DICTIONARY_HEADER.format(version = version) + body).encode("utf-8")
    origin = {"dictionary": DICTIONARY_NAME, "sha256": hashlib.sha256(dictionary_data).hexdigest(), "entry_count": len(entry_map), "source_file_list": source_record_list, "source_policy": "Only user-supplied local files; the importer does not grant rights to the data or distribute original files.", "frequency_policy": "Retain TSV integer frequencies and the SCEL unsigned little-endian 16-bit value at the start of each extension exactly. The SCEL field is commonly treated as frequency; its vendor semantics are undocumented. Use the highest weight for identical text and normalized pinyin; use default_weight only when TSV omits frequency.", "activation": "Restart the Chinese IME to deploy the user dictionary through rime_ice import_tables.", "format_reference_url": "https://github.com/lewangdev/scel2txt#readme",}
    previous_dictionary = target_path.read_bytes() if target_path.is_file() else None
    previous_origin = origin_path.read_bytes() if origin_path.is_file() else None

    if prepare_command is not None:
        origin["activation"] = "Restart the Chinese IME to load the prepared dictionary."

    origin_data = encode_json(origin)
    journal = {"old_dictionary": b64encode(previous_dictionary).decode("ascii") if (previous_dictionary is not None) else None, "old_origin": b64encode(previous_origin).decode("ascii") if (previous_origin is not None) else None, "new_origin_sha256": hashlib.sha256(origin_data).hexdigest(),}
    dictionary_entry.replace_file(journal_path, encode_json(journal))
    dictionary_written = False

    try:
        replace_file(target_path, dictionary_data)
        dictionary_written = True

        if prepare_command is not None:
            subprocess.run(prepare_command, check = True, stdout = subprocess.DEVNULL)

        replace_file(origin_path, origin_data)
    except (OSError, subprocess.CalledProcessError):
        if dictionary_written:
            restore_file(target_path, previous_dictionary)

        journal_path.unlink()
        raise

    journal_path.unlink()
    return origin

def restore_file(path, data):
    if data is None:
        path.unlink(missing_ok = True)
    else:
        replace_file(path, data)

def recover_dictionary(target_path, origin_path, journal_path):
    if not journal_path.is_file():
        return

    journal = json.loads(journal_path.read_text(encoding = "utf-8"))
    current_origin = hashlib.sha256(origin_path.read_bytes()).hexdigest() if origin_path.is_file() else None

    if current_origin != journal["new_origin_sha256"]:
        previous_dictionary = journal["old_dictionary"]
        previous_origin = journal["old_origin"]
        restore_file(target_path, b64decode(previous_dictionary, validate = True) if (previous_dictionary is not None) else None,)
        restore_file(origin_path, b64decode(previous_origin, validate = True) if (previous_origin is not None) else None)

    journal_path.unlink()

def get_prepare_command(ime_path, user_directory):
    profile = os.environ.get("USERPROFILE")

    if (ime_path is None) and profile:
        profile_dictionary = (Path(profile) / "easyvrui") / "chinese_pinyin"

        if user_directory.resolve() == profile_dictionary.resolve():
            ime_path = (RESOURCE_DIRECTORY.parent / "build/bin") / "easyvrui_ime_chinese_pinyin.exe"

            if not ime_path.is_file():
                raise ValueError("Build the Chinese IME or use --ime to select its installed executable")

    if ime_path is None:
        return None

    return [str(ime_path.resolve()), "--prepare-user", str(user_directory.resolve())]

def run_import():
    parser = argparse.ArgumentParser(description = "Import local SCEL or TSV files into the Chinese IME user directory. Close the IME before importing and restart it to load the dictionary.")
    parser.add_argument("source", metavar = "SOURCE", nargs = "+", type = Path)
    parser.add_argument("--user-directory", required = True, type = Path)
    parser.add_argument("--encoding", choices = ("utf-8-sig", "utf-16", "gb18030"), help = "TSV encoding; default detects UTF-16 BOM, otherwise UTF-8",)
    parser.add_argument("--default-weight", type = int, default = 1, help = "Frequency for two-column TSV rows only")
    parser.add_argument("--ime", type = Path, help = "Path to easyvrui_ime_chinese_pinyin.exe. Prepare the compiled dictionary during import.",)
    option = parser.parse_args()

    try:
        if option.default_weight < 0:
            raise ValueError("Default frequency must be nonnegative")

        prepare_command = get_prepare_command(option.ime, option.user_directory)
        origin = import_dictionary(option.source, option.user_directory, option.encoding, option.default_weight, prepare_command)
    except (OSError, subprocess.CalledProcessError, ValueError) as error:
        parser.exit(1, ("Dictionary import failed: " + str(error)) + "\n")

    print(json.dumps({"dictionary": str(option.user_directory / (DICTIONARY_NAME + ".dict.yaml")), "entry_count": origin["entry_count"], "sha256": origin["sha256"], "next_step": origin["activation"],}, ensure_ascii = False,))

if __name__ == "__main__":
    run_import()