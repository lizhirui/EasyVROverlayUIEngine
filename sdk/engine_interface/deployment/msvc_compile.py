import os
import subprocess
import sys
CHINESE_INCLUDE_PREFIX = "\u6ce8\u610f: \u5305\u542b\u6587\u4ef6: "
NORMALIZED_PREFIX = b"Note: including file: "
ENCODED_PREFIX_LIST = ((CHINESE_INCLUDE_PREFIX.encode("gbk"), "gbk"), (CHINESE_INCLUDE_PREFIX.encode("utf-8"), "utf-8"),)

def normalize_include_line(line):
    for prefix, encoding in ENCODED_PREFIX_LIST:
        if line.startswith(prefix):
            return NORMALIZED_PREFIX + line[len(prefix): ].decode(encoding).encode("utf-8")

    if line.startswith(NORMALIZED_PREFIX):
        payload = line[len(NORMALIZED_PREFIX): ]

        try:
            path = payload.decode("utf-8")
        except UnicodeDecodeError:
            path = payload.decode("mbcs")

        return NORMALIZED_PREFIX + path.encode("utf-8")

    return line

def run_compiler():
    environment = os.environ.copy()
    environment["VSLANG"] = "1033"
    process = subprocess.Popen(sys.argv[1: ], env = environment, stdout = subprocess.PIPE, stderr = subprocess.STDOUT)

    try:
        for line in process.stdout:
            sys.stdout.buffer.write(normalize_include_line(line))

        sys.stdout.buffer.flush()
        return process.wait()
    finally:
        process.stdout.close()

        if process.poll() is None:
            process.terminate()
            process.wait()

if __name__ == "__main__":
    sys.exit(run_compiler())