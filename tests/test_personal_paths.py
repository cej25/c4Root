"""Fail when a macro or source file points at one person's c4Root checkout.

Data file paths are not checked: test files may live in someone's own space.
"""

import re
import subprocess
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SUFFIXES = {".C", ".c", ".cc", ".cpp", ".cxx", ".h", ".hh", ".sh", ".py"}
CHECKOUT_PATH = re.compile(r"""["'\s=,(]/(?:u|home)/[^"'\s]*c4Root(?:["']|/(?:config|unpack)/)""")

# LISA is maintained separately and is not checked.
SKIPPED_NAMES = re.compile(r"lisa|jikken|pareeksha|shiyan", re.IGNORECASE)
# Files that had such paths before this check. Remove entries as they are fixed.
KNOWN = {
    "macros/tests/run_frs_online.C",
    "unpack/exps/s450/run_online.C",
}


class CheckoutPathTest(unittest.TestCase):
    def test_no_personal_checkout_paths(self):
        files = subprocess.check_output(["git", "ls-files"], cwd=ROOT, text=True).splitlines()
        found = []
        for name in files:
            path = ROOT / name
            if (path.suffix not in SUFFIXES or name in KNOWN or "/old/" in name
                    or SKIPPED_NAMES.search(name) or not path.is_file()):
                continue
            for number, line in enumerate(path.read_text(errors="replace").splitlines(), 1):
                if CHECKOUT_PATH.search(line):
                    found.append(f"{name}:{number}: {line.strip()}")
        self.assertFalse(found, "Personal c4Root paths found, see 'c4Root path in macros' in README.md:\n"
                         + "\n".join(found))


if __name__ == "__main__":
    unittest.main()
