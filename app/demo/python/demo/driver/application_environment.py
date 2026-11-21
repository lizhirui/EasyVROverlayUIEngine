import os
import sys
from pathlib import Path
APPLICATION_DIRECTORY = Path(__file__).resolve().parents[2]
_application_root = APPLICATION_DIRECTORY.parent.parent.parent
_api_candidate_list = [APPLICATION_DIRECTORY]
_repository_directory = None

if APPLICATION_DIRECTORY == (_application_root / "app/demo/python"):
    _api_candidate_list.insert(0, _application_root / "sdk/api/python")

    if (_application_root / "sdk/api/python/CMakeLists.txt").is_file():
        _repository_directory = _application_root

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

if _repository_directory is not None:
    _native_candidate_list.append(_repository_directory / "sdk/api/python/build/bin")

NATIVE_DIRECTORY = next((candidate for candidate in _native_candidate_list if any(candidate.glob("engine_interface_native*.pyd"))), None,)

if NATIVE_DIRECTORY is None:
    raise ImportError("Build or deploy the EasyVRUI native Python module before starting the demo")

os.environ["EASYVRUI_NATIVE_DIR"] = str(NATIVE_DIRECTORY)

if str(NATIVE_DIRECTORY) not in sys.path:
    sys.path.insert(0, str(NATIVE_DIRECTORY))