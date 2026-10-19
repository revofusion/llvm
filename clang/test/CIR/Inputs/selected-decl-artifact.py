#!/usr/bin/env python3
"""Publish selected-root test inputs by exact SHA-256 before invoking clang."""
import hashlib
from pathlib import Path
import subprocess
import sys

prefix = "-fclangir-emit-selected-decls="
arguments = []
for argument in sys.argv[1:]:
    if argument.startswith(prefix):
        path = Path(argument[len(prefix):]).resolve()
        digest = hashlib.sha256(path.read_bytes()).hexdigest()
        argument = f"{prefix}sha256:{digest}:{path}"
    arguments.append(argument)
raise SystemExit(subprocess.run(arguments).returncode)
