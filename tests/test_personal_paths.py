"""Fail when a macro or source file contains a personal path (/u/<name>/, /home/<name>/)."""

import re
import subprocess
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SUFFIXES = {".C", ".c", ".cc", ".cpp", ".cxx", ".h", ".hh", ".sh", ".py"}
PERSONAL_PATH = re.compile(r"""["'\s=,(]/(?:u|home)/\w+/""")

# LISA is maintained separately and is not checked.
SKIPPED_NAMES = re.compile(r"lisa|jikken|pareeksha|shiyan", re.IGNORECASE)
# Files that had personal paths before this check. Remove entries as they are fixed.
KNOWN = {
    "analysis/online/germanium/GermaniumLabTest.h",
    "macros/tests/maketrees.sh",
    "macros/tests/run_frs_online.C",
    "macros/util/mcp_stitch.sh",
    "unpack/exps/s450/run_online.C",
    "unpack/exps/s452/unpack_germanium_febex.cc",
}


class PersonalPathTest(unittest.TestCase):
    def test_no_new_personal_paths(self):
        files = subprocess.check_output(["git", "ls-files"], cwd=ROOT, text=True).splitlines()
        found = []
        for name in files:
            path = ROOT / name
            if (path.suffix not in SUFFIXES or name in KNOWN or "/old/" in name
                    or SKIPPED_NAMES.search(name) or not path.is_file()):
                continue
            for number, line in enumerate(path.read_text(errors="replace").splitlines(), 1):
                if PERSONAL_PATH.search(line):
                    found.append(f"{name}:{number}: {line.strip()}")
        self.assertFalse(found, "Personal paths found, see 'Paths in macros' in README.md:\n"
                         + "\n".join(found))


if __name__ == "__main__":
    unittest.main()
