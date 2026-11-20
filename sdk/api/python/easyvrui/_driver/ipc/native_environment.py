import os
import sys
from pathlib import Path
_dll_directory_handle_list = []
_native_directory_candidate_list = []
_configured_directory = os.environ.get("EASYVRUI_NATIVE_DIR")
_configured_library = os.environ.get("EASYVRUI_ENGINE_INTERFACE")

if _configured_directory:
    _native_directory_candidate_list.append(Path(_configured_directory).resolve())

if _configured_library:
    _native_directory_candidate_list.append(Path(_configured_library).resolve().parent)

_module_path = Path(__file__).resolve()
_native_directory_candidate_list.extend((_module_path.parents[3], _module_path.parent))

for _parent in _module_path.parents:
    _candidate_directory = _parent / "build/native/bin"

    if any(_candidate_directory.glob("engine_interface_native*.pyd")):
        _native_directory_candidate_list.append(_candidate_directory)
        break

_native_directory = next((candidate for candidate in _native_directory_candidate_list if any(candidate.glob("engine_interface_native*.pyd"))), None,)

if _native_directory is not None:
    sys.path.insert(0, str(_native_directory))

    if hasattr(os, "add_dll_directory"):
        _dll_directory_handle_list.append(os.add_dll_directory(str(_native_directory)))