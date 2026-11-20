import argparse
import base64
import json
import os
import re
import secrets
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path
REPOSITORY_DIRECTORY = Path(__file__).resolve().parents[3]
DEFAULT_BUILD_DIRECTORY = REPOSITORY_DIRECTORY.parent / "build/easyvrui_distribution"
MANIFEST_EXTENSION = ".easyvrui"
LANGUAGE_MAP = {"cn": "zh", "en": "en", "jp": "ja"}

def read_document(path):
    with path.open("r", encoding = "utf-8-sig") as stream:
        result = json.load(stream)

    if not isinstance(result, dict):
        raise ValueError(f"Expected a JSON object: {path}")

    return result

def encode_document(value, depth = 0):
    indent = "    " * depth

    if isinstance(value, dict):
        if not value:
            return "{}"

        line_list = ["{"]

        for index, (key, item) in enumerate(value.items()):
            prefix = (("    " * (depth + 1)) + json.dumps(key, ensure_ascii = False)) + ":"
            encoded = encode_document(item, depth + 1)

            if isinstance(item, (dict, list)) and item:
                line_list.append(prefix)
                line_list.append(("    " * (depth + 1)) + encoded)
            else:
                line_list.append((prefix + " ") + encoded)

            if index < (len(value) - 1):
                line_list[-1] += ","

        line_list.append(indent + "}")
        return "\n".join(line_list)

    if isinstance(value, list):
        if not value:
            return "[]"

        line_list = ["["]

        for index, item in enumerate(value):
            encoded = ("    " * (depth + 1)) + encode_document(item, depth + 1)
            line_list.append(encoded + ("," if (index < (len(value) - 1)) else ""))

        line_list.append(indent + "]")
        return "\n".join(line_list)

    return json.dumps(value, ensure_ascii = False, allow_nan = False)

def write_document(path, value):
    path.parent.mkdir(parents = True, exist_ok = True)
    descriptor, temporary = tempfile.mkstemp(prefix = path.name + ".", suffix = ".tmp", dir = path.parent)

    try:
        with os.fdopen(descriptor, "w", encoding = "utf-8", newline = "\n") as stream:
            stream.write(encode_document(value))
            stream.flush()
            os.fsync(stream.fileno())

        os.replace(temporary, path)
    finally:
        if os.path.exists(temporary):
            os.unlink(temporary)

def get_application_directory_list():
    result = []
    application_root = REPOSITORY_DIRECTORY / "app"

    for candidate in sorted(application_root.rglob("CMakeLists.txt")):
        directory = candidate.parent

        if "third_party" in directory.relative_to(application_root).parts:
            continue

        if any((parent / "CMakeLists.txt").is_file() for parent in directory.parents if parent.is_relative_to(application_root)):
            continue

        if "add_executable(" in candidate.read_text(encoding = "utf-8-sig"):
            result.append(directory)

    return result

def get_visual_studio_directory():
    installer = (Path(os.environ.get("ProgramFiles(x86)", "C:/Program Files (x86)")) / "Microsoft Visual Studio/Installer/vswhere.exe")

    if installer.is_file():
        result = subprocess.run([str(installer), "-latest", "-products", "*", "-requires", "Microsoft.VisualStudio.Component.VC.Tools.x86.x64", "-property", "installationPath", "-utf8",], check = True, capture_output = True, encoding = "utf-8",)
        directory = Path(result.stdout.strip())

        if (directory / "VC/Auxiliary/Build/vcvarsall.bat").is_file():
            return directory

    configured = os.environ.get("VSINSTALLDIR")

    if configured and (Path(configured) / "VC/Auxiliary/Build/vcvarsall.bat").is_file():
        return Path(configured)

    raise RuntimeError("Install Visual Studio C++ Desktop tools (MSVC x64 and Windows SDK)")

def get_build_environment(visual_studio):
    command_processor = os.environ.get("COMSPEC", "cmd.exe")
    command = f'"{command_processor}" /u /d /s /c "call "{visual_studio / "VC/Auxiliary/Build/vcvarsall.bat"}" x64 >nul && set"'
    environment = dict(os.environ)
    environment["VSCMD_SKIP_SENDTELEMETRY"] = "1"
    result = subprocess.run(command, capture_output = True, env = environment)

    if result.returncode != 0:
        detail = result.stderr.decode("utf-16-le", errors = "replace").strip()
        raise RuntimeError(f"MSVC environment initialization failed: {detail}")

    for line in result.stdout.decode("utf-16-le").splitlines():
        key, separator, value = line.partition("=")

        if separator and key:
            environment[key] = value

    environment["VSLANG"] = "1033"
    environment["PYTHONIOENCODING"] = "utf-8"
    return environment

def get_build_tool(name, visual_studio, suffix):
    located = shutil.which(name)

    if located:
        return Path(located)

    candidate = visual_studio / ("Common7/IDE/CommonExtensions/Microsoft/CMake/" + suffix)

    if candidate.is_file():
        return candidate

    raise RuntimeError(f"Required build tool is missing: {name}")

def generate_project(build_directory):
    directory_list = get_application_directory_list()
    subdirectory_list = []
    record_list = []

    for directory in directory_list:
        relative = directory.relative_to(REPOSITORY_DIRECTORY / "app").as_posix()
        subdirectory_list.append(f'add_subdirectory("${{REPOSITORY_DIRECTORY}}/app/{relative}" "app/{relative}")')
        record_list.append(f'write_application_record("${{REPOSITORY_DIRECTORY}}/app/{relative}" "{relative}")')

    template = (Path(__file__).parent / "RepositoryBuild.cmake.in").read_text(encoding = "utf-8")
    template = (template.replace("@REPOSITORY_DIRECTORY@", REPOSITORY_DIRECTORY.as_posix()).replace("@APPLICATION_SUBDIRECTORY_LIST@", "\n".join(subdirectory_list)).replace("@APPLICATION_RECORD_LIST@", "\n".join(record_list)))
    record_directory = build_directory / "application_record"

    if record_directory.is_dir():
        for path in record_directory.glob("*.json"):
            path.unlink()

    source = build_directory / "superproject"
    source.mkdir(parents = True, exist_ok = True)
    (source / "CMakeLists.txt").write_text(template, encoding = "utf-8")
    return source

def build_repository(argument):
    visual_studio = get_visual_studio_directory()
    environment = get_build_environment(visual_studio)
    cmake = get_build_tool("cmake.exe", visual_studio, "CMake/bin/cmake.exe")
    ninja = get_build_tool("ninja.exe", visual_studio, "Ninja/ninja.exe")
    build_directory = argument.build_directory.resolve()

    if build_directory.is_relative_to(REPOSITORY_DIRECTORY):
        raise ValueError("The build directory must be outside the source repository")

    source = generate_project(build_directory)
    completion = build_directory / "distribution.json"

    if completion.exists():
        completion.unlink()

    subprocess.run([str(cmake), "-S", str(source), "-B", str(build_directory), "-G", "Ninja", f"-DCMAKE_MAKE_PROGRAM={ninja}", f"-DCMAKE_BUILD_TYPE={argument.configuration}", f"-DPython3_EXECUTABLE={sys.executable}",], env = environment, check = True,)
    subprocess.run([str(cmake), "--build", str(build_directory), "--parallel", str(argument.parallel)], env = environment, check = True,)
    record_list = [read_document(path) for path in sorted((build_directory / "application_record").glob("*.json"))]
    engine_name = "easyvrui_engine.exe"

    if not ((build_directory / "bin") / engine_name).is_file():
        raise RuntimeError(f"Build did not produce {engine_name}")

    write_document(completion, {"repository": str(REPOSITORY_DIRECTORY), "configuration": argument.configuration, "engine": engine_name, "application_list": record_list, "python_version": list(sys.version_info[: 2]),},)
    print(f"Build completed: {build_directory}")

def copy_directory(source, destination):
    if not source.is_dir():
        raise FileNotFoundError(source)

    shutil.copytree(source, destination, dirs_exist_ok = True, ignore = shutil.ignore_patterns("__pycache__", "*.pyc", ".git", "*.pdb", "*.ilk", "*.obj", "*.tmp"),)

def get_manifest_list():
    result = []

    for path in sorted((REPOSITORY_DIRECTORY / "app").rglob("*" + MANIFEST_EXTENSION)):
        description = read_document(path)

        if "launch" in description:
            result.append((path, description))

    return result

def get_provider_name(directory):
    source = directory / "src/main.cpp"

    if not source.is_file():
        source = directory / "main.cpp"

    text = source.read_text(encoding = "utf-8-sig")
    match = re.search(r'register_provider\([^;]*?(?:true|false)\s*,\s*U"([^"\\]+)"', text)

    if match is None:
        raise ValueError(f"Cannot determine the input provider registration name: {source}")

    return match.group(1)

def copy_sdk_directory(source, destination, installation_root):
    script = REPOSITORY_DIRECTORY / "sdk/engine_interface/cmake/synchronize_sdk_tree.py"
    subprocess.run([sys.executable, str(script), "--source", str(source), "--target", str(destination), "--managed-root", str(installation_root),], check = True,)

def install_python_application(source, destination, installed_api_directory):
    for path in sorted(source.rglob("*")):
        relative = path.relative_to(source)

        if any(part in {"easyvrui", "__pycache__", "third_party"} for part in relative.parts):
            continue

        if not path.is_file() or ((path.suffix != ".py") and ("resources" not in relative.parts[: -1])):
            continue

        target = destination / relative
        target.parent.mkdir(parents = True, exist_ok = True)
        shutil.copy2(path, target)

    requirement = source / "requirements.txt"

    if requirement.is_file():
        line_list = []

        for line in requirement.read_text(encoding = "utf-8-sig").splitlines():
            if line.startswith("-r "):
                dependency = (source / line[3: ].strip()).resolve()
                api_directory = REPOSITORY_DIRECTORY / "sdk/api/python"

                if dependency.is_relative_to(api_directory):
                    installed_dependency = installed_api_directory / dependency.relative_to(api_directory)
                    line = "-r " + Path(os.path.relpath(installed_dependency, destination)).as_posix()

            line_list.append(line)

        (destination / "requirements.txt").write_text("\n".join(line_list), encoding = "utf-8")

def install_application_resource(source, destination, resource_list):
    for name in resource_list:
        relative = Path(name)
        path = (source / relative).resolve()

        if relative.is_absolute() or not path.is_relative_to(source.resolve()):
            raise ValueError(f"Application resource must stay within its source directory: {name}")

        target = destination / relative

        if path.is_dir():
            copy_directory(path, target)
        else:
            target.parent.mkdir(parents = True, exist_ok = True)
            shutil.copy2(path, target)

def install_repository(argument):
    configured = argument.destination

    if configured is None:
        configured = input("Installation directory: ").strip().strip('"')

    if not configured:
        raise ValueError("An installation directory is required")

    destination = Path(configured).expanduser().resolve()
    build_directory = argument.build_directory.resolve()

    if destination.is_relative_to(REPOSITORY_DIRECTORY) or REPOSITORY_DIRECTORY.is_relative_to(destination):
        raise ValueError("The installation directory must be separate from the source repository")

    if destination.is_relative_to(build_directory) or build_directory.is_relative_to(destination):
        raise ValueError("The installation directory must be separate from the build directory")

    completion = read_document(build_directory / "distribution.json")

    if Path(completion["repository"]).resolve() != REPOSITORY_DIRECTORY:
        raise ValueError("The build belongs to a different repository; run build.bat first")

    runtime_directory = build_directory / "bin"

    if not (runtime_directory / completion["engine"]).is_file():
        raise FileNotFoundError("Build output is incomplete; run build.bat first")

    native_list = list(runtime_directory.glob("engine_interface_native*.pyd"))
    binding_descriptor = runtime_directory / "engine_interface_native.json"

    if (len(native_list) != 1) or (read_document(binding_descriptor).get("link_shared") is not False):
        raise ValueError("Expected a single statically linked native Python SDK module; run build.bat first")

    for name in ("engine_interface.lib", "engine_interface_static.lib"):
        if not ((build_directory / "lib") / name).is_file():
            raise FileNotFoundError((build_directory / "lib") / name)

    package_configuration = REPOSITORY_DIRECTORY / "sdk/engine_interface/cmake/EngineInterfaceConfig.cmake"

    if not package_configuration.is_file():
        raise FileNotFoundError(package_configuration)

    export_file_list = list((build_directory / "engine_interface/CMakeFiles/Export").glob("*/EngineInterfaceTargets*.cmake"))
    required_export_name_set = {"EngineInterfaceTargets.cmake", ("EngineInterfaceTargets-" + completion["configuration"].lower()) + ".cmake",}

    if not required_export_name_set.issubset({path.name for path in export_file_list}):
        raise FileNotFoundError("EngineInterface CMake export is incomplete; run build.bat first")

    bin_directory = destination / "bin"
    engine_configuration_path = bin_directory / "config.json"
    configuration = read_document(engine_configuration_path) if engine_configuration_path.exists() else {}
    provider_list = configuration.setdefault("provider_list", [])

    if not isinstance(provider_list, list) or not all(isinstance(item, dict) for item in provider_list):
        raise ValueError("provider_list must be an array of objects")

    bin_directory.mkdir(parents = True, exist_ok = True)
    shutil.copy2(runtime_directory / completion["engine"], bin_directory / completion["engine"])
    copy_directory(runtime_directory / "actions", bin_directory / "actions")
    installed_api_directory = destination / "sdk/api/python"
    python_api_source = REPOSITORY_DIRECTORY / "sdk/api/python"
    copy_sdk_directory(python_api_source / "easyvrui", installed_api_directory / "easyvrui", destination)
    shutil.copy2(native_list[0], installed_api_directory / native_list[0].name)
    shutil.copy2(binding_descriptor, installed_api_directory / binding_descriptor.name)
    shutil.copy2(python_api_source / "requirements.txt", installed_api_directory / "requirements.txt")
    copy_sdk_directory(REPOSITORY_DIRECTORY / "sdk/api/cpp/include", destination / "sdk/api/cpp/include", destination)
    copy_directory(REPOSITORY_DIRECTORY / "sdk/api/cpp/third_party/json", destination / "sdk/api/cpp/third_party/json")
    library_directory = destination / "sdk/engine_interface/lib"
    library_directory.mkdir(parents = True, exist_ok = True)

    for name in ("engine_interface.lib", "engine_interface_static.lib"):
        shutil.copy2((build_directory / "lib") / name, library_directory / name)

    sdk_runtime = destination / "sdk/engine_interface/bin"
    sdk_runtime.mkdir(parents = True, exist_ok = True)
    shutil.copy2(runtime_directory / "engine_interface.dll", sdk_runtime / "engine_interface.dll")
    copy_directory(REPOSITORY_DIRECTORY / "sdk/engine_interface/cmake", library_directory / "cmake/EngineInterface")
    copy_sdk_directory(REPOSITORY_DIRECTORY / "sdk/api/cpp/include", destination / "sdk/engine_interface/include", destination,)
    shutil.copy2(REPOSITORY_DIRECTORY / "sdk/api/cpp/third_party/json/json.hpp", destination / "sdk/engine_interface/include/json.hpp",)

    for path in export_file_list:
        if path.name in required_export_name_set:
            shutil.copy2(path, (library_directory / "cmake/EngineInterface") / path.name)

    application_root = destination / "app"
    desktop_configuration_path = (application_root / "desktop") / "config.json"
    record_map = {item["directory"]: item for item in completion["application_list"]}
    registered_provider_set = {(item.get("role"), item.get("name")) for item in provider_list}

    for relative, record in record_map.items():
        part_list = Path(relative).parts
        executable = record["installed_executable"]
        installed_directory = application_root / relative
        installed_directory.mkdir(parents = True, exist_ok = True)
        shutil.copy2(runtime_directory / record["executable"], installed_directory / executable)
        install_application_resource(runtime_directory, installed_directory, record["build_resource_list"])
        install_application_resource((REPOSITORY_DIRECTORY / "app") / relative, installed_directory, record["source_resource_list"])
        configured_executable = (((Path("..") / "app") / relative) / executable).as_posix()

        if part_list[0] == "desktop":
            configuration.setdefault("desktop", {"executable": configured_executable, "argument_list": []})
        elif part_list[0] in {"ime", "layout"}:
            role = part_list[0]
            name = get_provider_name((REPOSITORY_DIRECTORY / "app") / relative)

            if (role, name) not in registered_provider_set:
                provider = {"name": name, "role": role, "executable": configured_executable, "argument_list": [],}

                if role == "ime":
                    provider["language"] = LANGUAGE_MAP.get(part_list[1], part_list[1])

                provider_list.append(provider)
                registered_provider_set.add((role, name))

    manifest_name_set = set()
    application_path_list = []
    desktop_path_list = []
    manifest_list = get_manifest_list()
    described_directory_set = {source.parent.relative_to(REPOSITORY_DIRECTORY / "app").as_posix() for source, manifest in manifest_list}

    for relative, record in record_map.items():
        if (Path(relative).parts[0] in {"desktop", "ime", "layout"}) or (relative in described_directory_set):
            continue

        name = record["target"]
        source = ((REPOSITORY_DIRECTORY / "app") / relative) / (name + MANIFEST_EXTENSION)
        manifest_list.append((source, {"id": name, "name": {"en": Path(relative).name}, "category": "application", "launch": {"runtime": "native", "executable": record["executable"]},},))

    for source, manifest in manifest_list:
        relative = source.parent.relative_to(REPOSITORY_DIRECTORY / "app").as_posix()

        if Path(relative).parts[0] in {"desktop", "ime", "layout"}:
            continue

        launch = manifest["launch"]
        manifest_id = manifest["id"]

        if not isinstance(manifest_id, str) or (re.fullmatch(r"[A-Za-z0-9_-]+", manifest_id) is None):
            raise ValueError(f"Invalid application id: {source}")

        identifier = manifest_id.casefold()

        if identifier in manifest_name_set:
            raise ValueError(f"Duplicate application manifest id: {manifest_id}")

        manifest_name_set.add(identifier)
        installed_directory = application_root / relative

        if launch["runtime"] == "python":
            install_python_application(source.parent, installed_directory, installed_api_directory)
            name = (manifest_id if manifest_id.startswith("easyvrui_") else ("easyvrui_" + manifest_id)) + MANIFEST_EXTENSION
            script = Path(launch["script"])

            if script.is_absolute() or not (source.parent / script).resolve().is_relative_to(source.parent.resolve()):
                raise ValueError(f"Python entry point must be inside its application directory: {source}")

            if not (installed_directory / script).is_file():
                raise FileNotFoundError(installed_directory / script)

            launch["script"] = script.as_posix()
        elif launch["runtime"] == "native":
            record = record_map.get(relative)

            if record is None:
                raise ValueError(f"Application has no compiled main.cpp target: {source}")

            launch["executable"] = record["installed_executable"]
            name = Path(record["installed_executable"]).with_suffix(MANIFEST_EXTENSION).name
        else:
            raise ValueError(f"Unsupported application runtime: {source}")

        icon = manifest.get("icon")

        if isinstance(icon, dict) and ("path" in icon):
            image = (source.parent / icon["path"]).resolve().read_bytes()
            manifest["icon"] = {"base64": base64.b64encode(image).decode("ascii")}

        manifest_path = installed_directory / name
        write_document(manifest_path, manifest)
        application_path_list.append(manifest_path.relative_to(destination).as_posix())
        desktop_path_list.append(Path(os.path.relpath(manifest_path, desktop_configuration_path.parent)).as_posix())

    configuration.setdefault("ipc_service_port", 49537)
    configuration.setdefault("access_credential", secrets.token_hex(32))
    write_document(engine_configuration_path, configuration)
    write_document(desktop_configuration_path, {"application_list": desktop_path_list})
    write_document(destination / "installation.json", {"configuration": completion["configuration"], "application_list": application_path_list, "provider_count": len(provider_list), "python_version": completion["python_version"],},)
    print(f"Installed: {destination}\nStart: {bin_directory / completion['engine']}")

def run_main():
    if sys.version_info < (3, 11):
        raise RuntimeError("Python 3.11 or newer is required")

    parser = argparse.ArgumentParser(description = "Build and install the standalone EasyVRUI repository")
    command_parser = parser.add_subparsers(dest = "command", required = True)
    build_parser = command_parser.add_parser("build")
    build_parser.add_argument("--configuration", choices = ["Release", "Debug", "RelWithDebInfo"], default = "Release")
    build_parser.add_argument("--parallel", type = int, default = min(os.cpu_count() or 1, 8))
    build_parser.add_argument("--build-directory", type = Path, default = DEFAULT_BUILD_DIRECTORY)
    install_parser = command_parser.add_parser("install")
    install_parser.add_argument("destination", nargs = "?")
    install_parser.add_argument("--build-directory", type = Path, default = DEFAULT_BUILD_DIRECTORY)
    argument = parser.parse_args()

    if argument.command == "build":
        if argument.parallel <= 0:
            raise ValueError("--parallel must be positive")

        build_repository(argument)
    else:
        install_repository(argument)

if __name__ == "__main__":
    try:
        run_main()
    except (OSError, ValueError, RuntimeError, subprocess.CalledProcessError) as error:
        print(f"{__file__}:1:1: error: build_or_install_succeeded {error}", file = sys.stderr)
        sys.exit(error.returncode if isinstance(error, subprocess.CalledProcessError) else 1)