#!/usr/bin/env python3
# Copyright (c) 2026 Texas Instruments Incorporated
# SPDX-License-Identifier: LicenseRef-TI-TFL

"""Check license headers of files added in a git range.

Every added file that needs a license must carry, within its first lines, a
copyright line and an SPDX license identifier:

    Copyright (c) <year> <holder>
    SPDX-License-Identifier: <SPDX expression>
"""

import argparse
import fnmatch
import os
import re
import subprocess
import sys

HEADER_LINES = 15

# Files that carry a license: source, build, devicetree, config and doc text.
LICENSED = [
    "*.c",
    "*.h",
    "*.S",
    "*.py",
    "*.sh",
    "*.cmake",
    "CMakeLists.txt",
    "Kconfig",
    "Kconfig.*",
    "*.dts",
    "*.dtsi",
    "*.overlay",
    "*.conf",
    "*.yaml",
    "*.yml",
    "*.rst",
    "*.ld",
    "*.js",
    "*.ts",
]

# License ids accepted in added files. Third party code keeps its own license.
ALLOWED_SPDX = {"LicenseRef-TI-TFL", "Apache-2.0", "BSD-3-Clause", "MIT"}
TI_SPDX = "LicenseRef-TI-TFL"
TI_HOLDER = "Texas Instruments Incorporated"

COPYRIGHT = re.compile(
    r"(Copyright\s+(\(c\)|©)|SPDX-FileCopyrightText:)\s+(\d{4})(-\d{4})?\s+(\S.*?)\s*(\*/|-->|$)",
    re.I | re.M,
)
SPDX = re.compile(r"SPDX-License-Identifier:\s*([A-Za-z0-9.+\-() ]+?)\s*(\*/|-->|$)", re.M)


def matches(path, patterns):
    name = os.path.basename(path)
    return any(fnmatch.fnmatch(name, p) or fnmatch.fnmatch(path, p) for p in patterns)


def escape(value):
    return (
        value.replace("%", "%25")
        .replace("\r", "%0D")
        .replace("\n", "%0A")
        .replace(":", "%3A")
        .replace(",", "%2C")
    )


def added_files(rng):
    out = subprocess.run(
        ["git", "diff", "--diff-filter=A", "--name-only", "-z", "--no-renames", rng],
        check=True,
        capture_output=True,
    ).stdout
    return [os.fsdecode(f) for f in out.split(b"\0") if f]


def check(path):
    try:
        with open(path, encoding="utf-8") as f:
            head = [next(f, "") for _ in range(HEADER_LINES)]
    except (OSError, UnicodeDecodeError):
        return ["file content must be UTF-8 text"]
    text = "".join(head)
    errors = []
    copyright_match = COPYRIGHT.search(text)
    spdx_match = SPDX.search(text)
    if not copyright_match:
        errors.append("add a 'Copyright (c) <year> <holder>' line")
    if not spdx_match:
        errors.append("add a 'SPDX-License-Identifier: <id>' line")
    elif spdx_match.group(1) not in ALLOWED_SPDX:
        errors.append(f"SPDX id must be one of: {', '.join(sorted(ALLOWED_SPDX))}")
    elif (
        spdx_match.group(1) == TI_SPDX and copyright_match and copyright_match.group(5) != TI_HOLDER
    ):
        errors.append(f"copyright holder must be '{TI_HOLDER}' for {TI_SPDX}")
    return errors


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0], allow_abbrev=False)
    parser.add_argument("-c", "--commits", default="HEAD~1..", help="git range")
    args = parser.parse_args()

    failed = 0
    for path in added_files(args.commits):
        if not matches(path, LICENSED):
            continue
        if os.path.islink(path) or not os.path.isfile(path):
            continue
        for err in check(path):
            print(f"::error file={escape(path)}::{err}")
            failed += 1
    if failed:
        print(f"{failed} license header problem(s)")
        return 1
    print("license headers ok")
    return 0


if __name__ == "__main__":
    sys.exit(main())
