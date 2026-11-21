import argparse
import os
from pathlib import Path
import shutil
import stat
import tempfile
import time

class synchronize_sdk_tree:
    EXCLUDED_NAME_SET = frozenset(("__pycache__", ".git"))
    EXCLUDED_SUFFIX_SET = frozenset((".pyc", ".pdb", ".ilk", ".obj", ".tmp"))
    RENAME_TIMEOUT_SECOND = 2.0
    RENAME_RETRY_INTERVAL_SECOND = 0.05
    TRANSIENT_RENAME_ERROR_SET = frozenset((5, 32))

    @staticmethod
    def is_reparse_point(path):
        return (bool(path.lstat().st_file_attributes & stat.FILE_ATTRIBUTE_REPARSE_POINT) if hasattr(stat, "FILE_ATTRIBUTE_REPARSE_POINT") else path.is_symlink())

    @staticmethod
    def get_protected_sdk_directory(source):
        for parent in (source, *source.parents):
            if (parent.name.casefold() == "sdk") and (parent.parent.name.casefold() == "repo"):
                return parent

        return None

    @staticmethod
    def check_target(source, target, managed_root):
        source = source.resolve(strict = True)
        raw_root = Path(os.path.abspath(managed_root))
        raw_target = Path(os.path.abspath(target))

        if (raw_target == raw_root) or (not raw_target.is_relative_to(raw_root)):
            raise ValueError("SDK lexical target must be below the explicit managed root")

        current = raw_target

        while current != raw_root:
            if current.exists() and synchronize_sdk_tree.is_reparse_point(current):
                raise ValueError("SDK replacement path contains a reparse point")

            current = current.parent

        managed_root = raw_root.resolve()
        target = raw_target.resolve()
        protected = synchronize_sdk_tree.get_protected_sdk_directory(source)
        profile = os.environ.get("USERPROFILE")

        if profile and target.is_relative_to(Path(profile).resolve() / "easyvrui"):
            raise ValueError("User profile application data cannot be a packaging target")

        if not source.is_dir():
            raise ValueError("SDK replacement source must be a directory")

        if target.exists() and not target.is_dir():
            raise ValueError("SDK replacement target must be a directory")

        if (target == managed_root) or (not target.is_relative_to(managed_root)):
            raise ValueError("SDK target must be a strict child of the explicit managed root")

        if (target == source) or target.is_relative_to(source) or source.is_relative_to(target):
            raise ValueError("SDK target must be separate from the source tree")

        if ((protected is not None) and target.is_relative_to(protected) and (not target.is_relative_to(protected / "api/python/build"))):
            raise ValueError("SDK source repository cannot be a replacement target")

        if target.name not in {"easyvrui", "include", "public_include"}:
            raise ValueError("Replacement is limited to the SDK Python package or public include directory")

        if target.exists():
            for directory, directory_list, file_list in os.walk(target, followlinks = False):
                for name in (None, *directory_list, *file_list):
                    candidate = Path(directory) if (name is None) else (Path(directory) / name)

                    if synchronize_sdk_tree.is_reparse_point(candidate):
                        raise ValueError("SDK replacement target contains a reparse point")

                    if not candidate.resolve().is_relative_to(managed_root):
                        raise ValueError("SDK replacement target escapes the managed root")

        return source, target, managed_root

    @staticmethod
    def ignore_item(directory, name_list):
        return [name for name in name_list if (name in synchronize_sdk_tree.EXCLUDED_NAME_SET) or (Path(name).suffix in synchronize_sdk_tree.EXCLUDED_SUFFIX_SET)]

    @staticmethod
    def rename_directory(source, target):
        deadline = time.monotonic() + synchronize_sdk_tree.RENAME_TIMEOUT_SECOND

        while True:
            try:
                source.rename(target)
                return
            except PermissionError as error:
                if (getattr(error, "winerror", None) not in synchronize_sdk_tree.TRANSIENT_RENAME_ERROR_SET) or (time.monotonic() >= deadline):
                    raise

                time.sleep(synchronize_sdk_tree.RENAME_RETRY_INTERVAL_SECOND)

    @staticmethod
    def replace_directory(source, target, managed_root):
        source, target, managed_root = synchronize_sdk_tree.check_target(source, target, managed_root)
        target.parent.mkdir(parents = True, exist_ok = True)
        incoming = Path(tempfile.mkdtemp(prefix = ("." + target.name) + "_incoming_", dir = target.parent))
        backup = None

        try:
            shutil.copytree(source, incoming, dirs_exist_ok = True, ignore = synchronize_sdk_tree.ignore_item)
            synchronize_sdk_tree.check_target(source, target, managed_root)

            if target.exists():
                backup = Path(tempfile.mkdtemp(prefix = ("." + target.name) + "_previous_", dir = target.parent))
                backup.rmdir()
                synchronize_sdk_tree.rename_directory(target, backup)

            try:
                synchronize_sdk_tree.rename_directory(incoming, target)
            except BaseException:
                if backup is not None:
                    synchronize_sdk_tree.rename_directory(backup, target)
                    backup = None

                raise

            if backup is not None:
                resolved = backup.resolve()

                if (resolved == managed_root) or (not resolved.is_relative_to(managed_root)):
                    raise ValueError("SDK backup cleanup escaped its managed root")

                shutil.rmtree(backup)
                backup = None
        finally:
            if incoming.exists():
                resolved = incoming.resolve()

                if (resolved != managed_root) and resolved.is_relative_to(managed_root):
                    shutil.rmtree(incoming)

    @staticmethod
    def run():
        parser = argparse.ArgumentParser(description = "Replace only an explicitly managed SDK package/include subtree")
        parser.add_argument("--source", required = True, type = Path)
        parser.add_argument("--target", required = True, type = Path)
        parser.add_argument("--managed-root", required = True, type = Path)
        option = parser.parse_args()
        synchronize_sdk_tree.replace_directory(option.source, option.target, option.managed_root)

if __name__ == "__main__":
    synchronize_sdk_tree.run()