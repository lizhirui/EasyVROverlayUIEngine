import os
import sys
from pathlib import Path
APPLICATION_DIRECTORY = Path(__file__).resolve().parents[2]
_installation_directory = next((parent for parent in APPLICATION_DIRECTORY.parents if ((parent / "installation.json").is_file() and (parent / "bin/easyvrui_engine.exe").is_file())), None,)
_repository_directory = next((parent for parent in APPLICATION_DIRECTORY.parents if (parent / "repo/sdk/api/python/easyvrui/__init__.py").is_file()), None,)
_api_candidate_list = [APPLICATION_DIRECTORY]

if _installation_directory is not None:
    _api_candidate_list.insert(0, _installation_directory / "sdk/api/python")

if _repository_directory is not None:
    _api_candidate_list.append(_repository_directory / "repo/sdk/api/python")

API_DIRECTORY = next((candidate for candidate in _api_candidate_list if (candidate / "easyvrui/__init__.py").is_file()), None)

if API_DIRECTORY is None:
    raise ImportError("EasyVRUI Python API package was not found in the installation, beside the demo or in its repository")

if str(API_DIRECTORY) not in sys.path:
    sys.path.insert(0, str(API_DIRECTORY))

_configured_native_directory = os.environ.get("EASYVRUI_NATIVE_DIR")
_native_candidate_list = []

if _configured_native_directory:
    _configured_native_path = Path(_configured_native_directory).expanduser().resolve()

    if not any(_configured_native_path.glob("engine_interface_native*.pyd")):
        raise ImportError("EASYVRUI_NATIVE_DIR does not contain the EasyVRUI native Python module")

    _native_candidate_list.append(_configured_native_path)

_native_candidate_list.extend((API_DIRECTORY, APPLICATION_DIRECTORY))

if (_repository_directory is not None) and not any(any(candidate.glob("engine_interface_native*.pyd")) for candidate in _native_candidate_list):
    _native_file_list = sorted((_repository_directory / "build").glob("*/bin/engine_interface_native*.pyd"), key = lambda item: item.stat().st_mtime_ns, reverse = True,)
    _native_candidate_list.extend(item.parent for item in _native_file_list)

NATIVE_DIRECTORY = next((candidate for candidate in _native_candidate_list if any(candidate.glob("engine_interface_native*.pyd"))), None,)

if NATIVE_DIRECTORY is None:
    raise ImportError("Build or deploy the EasyVRUI native Python module before starting the demo")

os.environ["EASYVRUI_NATIVE_DIR"] = str(NATIVE_DIRECTORY)

if str(NATIVE_DIRECTORY) not in sys.path:
    sys.path.insert(0, str(NATIVE_DIRECTORY))