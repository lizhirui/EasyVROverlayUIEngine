import argparse
import hashlib
import json
import re
import tempfile
import time
import urllib.request
from pathlib import Path
from dictionary_entry import encode_json, normalize_code, replace_file, validate_entry
UPSTREAM_REPOSITORY = "amzxyz/rime-wanxiang"
UPSTREAM_COMMIT = "6a676cfdc5718c1da08cbaecf8f4e33a26a15129"
SOURCE_HASH_MAP = {"LICENSE": "9e5f1b3c610b9c2da5c313bf81d577a7d1acec686bdb0384edefa6df0f90cd94", "dicts/zi.dict.yaml": "14501560e6fa5d3eb018660f6e74c48a8514756de9f9a05a8b1df94a5a424472", "dicts/jichu.dict.yaml": "c3062ec40ec1142cb8f1e8621b59f77d7007876bd54bf6e20f5a61767457b0e5", "dicts/duoyin.dict.yaml": "f89a50949e93ac60746aa3058f67bc3a6bbd4a9a5c2d43652df0cb2ae973d555", "dicts/diming.dict.yaml": "34939c7ae4bcfa35b311627c0804c955c3ff30d19d4d378420e4570180c1a4e6", "dicts/mingren.dict.yaml": "c4818aeceb18c98ddb0cde4947404c329ade2de69064d9b2729f8dd1ddf1f1eb", "dicts/yiren.dict.yaml": "2fa45bf1ce6dc396e81261903d8bd50eac11c7f18b28d692c18d89790968057c",}
RESOURCE_DIRECTORY = Path(__file__).resolve().parent.parent / "resources"
RAW_BASE_URL = ((("https://raw.githubusercontent.com/" + UPSTREAM_REPOSITORY) + "/") + UPSTREAM_COMMIT) + "/"
SOURCE_URL = (("https://github.com/" + UPSTREAM_REPOSITORY) + "/tree/") + UPSTREAM_COMMIT

def get_sha256(data):
    return hashlib.sha256(data).hexdigest()

def read_source(path, cache_directory, offline):
    cache_file = cache_directory / Path(path).name
    data = cache_file.read_bytes() if cache_file.is_file() else None

    if ((data is None) or (get_sha256(data) != SOURCE_HASH_MAP[path])) and offline:
        raise FileNotFoundError("Missing pinned source in offline cache: " + str(cache_file))

    if (data is None) or (get_sha256(data) != SOURCE_HASH_MAP[path]):
        request = urllib.request.Request(RAW_BASE_URL + path, headers = {"User-Agent": "EasyVRUI-Pinyin-Dictionary-Importer"})

        with urllib.request.urlopen(request, timeout = 60) as response:
            data = response.read()

    if get_sha256(data) != SOURCE_HASH_MAP[path]:
        raise ValueError("Pinned source SHA-256 mismatch: " + path)

    cache_directory.mkdir(parents = True, exist_ok = True)

    if (not cache_file.is_file()) or (cache_file.read_bytes() != data):
        replace_file(cache_file, data)

    return data

def import_source(path, data, entry_map):
    text = data.decode("utf-8-sig")
    header, separator, body = text.partition("\n...")

    if not separator:
        raise ValueError("Missing Rime dictionary header terminator: " + path)

    source_count = 0
    collision_count = 0
    default_weight_count = 0
    normalized_weight_list = []

    for line_number, line in enumerate(body.splitlines(), start = len(header.splitlines()) + 2):
        if not line.strip() or line.startswith("#"):
            continue

        field_list = line.split("\t")

        if len(field_list) == 2:
            field_list.append("1")
            default_weight_count += 1

        if len(field_list) != 3:
            raise ValueError(((path + ":") + str(line_number)) + ": expected text, code and weight")

        word, source_code, weight_text = field_list
        weight_match = re.fullmatch(r"([0-9]+)(?:N|s)?", weight_text)

        if weight_match is None:
            raise ValueError(((path + ":") + str(line_number)) + ": invalid upstream weight")

        weight = int(weight_match[1])

        if weight_match[1] != weight_text:
            normalized_weight_list.append({"text": word, "original_weight": weight_text, "weight": weight})

        try:
            word, code, weight = validate_entry(word, source_code, weight)
        except ValueError as error:
            raise ValueError((((path + ":") + str(line_number)) + ": ") + str(error)) from error

        key = (word, code)
        source_count += 1

        if key in entry_map:
            collision_count += 1
            entry_map[key] = max(entry_map[key], weight)
        else:
            entry_map[key] = weight

    return {"path": path, "url": RAW_BASE_URL + path, "sha256": get_sha256(data), "byte_count": len(data), "entry_count": source_count, "merged_entry_count": collision_count, "default_weight_count": default_weight_count, "normalized_weight_list": normalized_weight_list, "original_notice_list": [line for line in header.splitlines() if line.startswith("#")],}

def create_dictionary(entry_map):
    header = ('---\nname: pinyin_simp\nversion: "wanxiang-' + UPSTREAM_COMMIT) + '"\nsort: by_weight\nuse_preset_vocabulary: false\nimport_tables:\n    - easyvrui_user\n...\n'
    entry_list = sorted(entry_map.items(), key = lambda item: (item[0][1], -item[1], item[0][0]))
    body = "".join(((((word + "\t") + code) + "\t") + str(weight)) + "\n" for (word, code), weight in entry_list)
    return (header + body).encode("utf-8")

def create_origin(source_record_list, license_data, dictionary_data, entry_map):
    character_count = sum(len(word) == 1 for word, code in entry_map)
    return {"repository": UPSTREAM_REPOSITORY, "commit": UPSTREAM_COMMIT, "source_url": SOURCE_URL, "file": "pinyin_simp.dict.yaml", "sha256": get_sha256(dictionary_data), "byte_count": len(dictionary_data), "entry_count": len(entry_map), "character_reading_count": character_count, "phrase_reading_count": len(entry_map) - character_count, "source_entry_count": sum(record["entry_count"] for record in source_record_list), "merged_entry_count": sum(record["merged_entry_count"] for record in source_record_list), "source_file_list": source_record_list, "attribution": "Wanxiang Pinyin dictionary by amzxyz and the rime-wanxiang contributors. Adapted for EasyVRUI; this does not imply upstream endorsement.", "license": {"identifier": "CC-BY-4.0", "url": "https://creativecommons.org/licenses/by/4.0/", "source_url": RAW_BASE_URL + "LICENSE", "sha256": get_sha256(license_data), "text": license_data.decode("utf-8"), "distribution_requirement": "Distribute this dictionary_origin.json with the dictionary and compiled dictionary assets. Retain attribution, source links, license and warranty notices, and the modification record; apply no additional restrictions to this licensed data.", "warranty_notice": "The upstream license provides the material as-is and as-available and disclaims warranties and liability; see the complete original license text above.",}, "modification_list": ["Replaced the previous rime-pinyin-simp data with selected Wanxiang data.", "Imported the character, base, alternate pronunciation, place, notable person and entertainer tables; omitted intentional misspellings, English data, Lua code and grammar models.", "Converted the 15 pinned upstream malformed frequency values ending in N or s to their numeric prefix.", "Assigned weight 1 only to the 18 upstream entries without an explicit weight.", "Lowercased pinyin, converted u with diaeresis to v, removed tone marks and normalized syllable spacing.", "Merged identical text and normalized pinyin pairs using the highest original frequency, without summing tone variants; retained distinct alternate readings.", "Combined the selected tables under the existing pinyin_simp dictionary identifier and sorted deterministically by pinyin, descending weight and text.", "Preserved upstream source header notices in each source_file_list record; the original license is embedded verbatim in this manifest.",], "runtime_dependency_list": ["Existing librime core and existing script_translator; no Lua or grammar-model dependency."], "sogou_assessment": {"status": "No permission to embed or redistribute Sogou program dictionaries was established; no Sogou program dictionary or cell dictionary was imported.", "official_desktop_agreement_url": "https://pinyin.sogou.com/help.php?list=9&q=1", "official_service_agreement_url": "https://shouji.sogou.com/wap/htmls/user_agreement.html", "finding": "The official input-method service agreement reserves dictionary intellectual property in section 7.1, limits the software-use grant in section 7.2, and requires written authorization for reproduction, redistribution, derivative products and providing third-party products or services in section 7.3. Public download availability does not establish an embedding or redistribution license.", "required_before_future_import": "Obtain written permission covering the exact dictionary, third-party embedding, redistribution and intended product use, or a separate explicit compatible license from the actual rights holder.", "review_date": "2026-11-09",}, "generator": "tools/import_wanxiang_dictionary.py",}

def verify_resource(path, data, check):
    if check:
        if not path.is_file() or (path.read_bytes() != data):
            raise ValueError("Generated resource differs: " + str(path))
    else:
        replace_file(path, data)

def run_import():
    parser = argparse.ArgumentParser(description = "Import the pinned CC-BY-4.0 Wanxiang dictionary without Lua or a grammar model.")
    parser.add_argument("--cache-directory", type = Path, default = (Path(tempfile.gettempdir()) / "easyvrui-pinyin-source") / UPSTREAM_COMMIT,)
    parser.add_argument("--offline", action = "store_true")
    parser.add_argument("--check", action = "store_true")
    option = parser.parse_args()
    start = time.perf_counter()
    entry_map = {}
    source_record_list = []
    license_data = read_source("LICENSE", option.cache_directory, option.offline)

    for path in SOURCE_HASH_MAP:
        if path == "LICENSE":
            continue

        data = read_source(path, option.cache_directory, option.offline)
        source_record_list.append(import_source(path, data, entry_map))

    dictionary_data = create_dictionary(entry_map)
    origin = create_origin(source_record_list, license_data, dictionary_data, entry_map)
    manifest_data = encode_json(origin)
    verify_resource(RESOURCE_DIRECTORY / "pinyin_simp.dict.yaml", dictionary_data, option.check)
    verify_resource(RESOURCE_DIRECTORY / "dictionary_origin.json", manifest_data, option.check)
    print(json.dumps({"checked": option.check, "entry_count": origin["entry_count"], "character_reading_count": origin["character_reading_count"], "phrase_reading_count": origin["phrase_reading_count"], "source_entry_count": origin["source_entry_count"], "merged_entry_count": origin["merged_entry_count"], "byte_count": origin["byte_count"], "sha256": origin["sha256"], "elapsed_second": round(time.perf_counter() - start, 3),}, ensure_ascii = False,))

if __name__ == "__main__":
    run_import()