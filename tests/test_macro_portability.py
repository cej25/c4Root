"""Fail when a macro depends on its own folder or uses a removed FRS class.

Macros include config/ and unpack/ files relative to VMCWORKDIR, so they can
be moved between folders. See 'c4Root path in macros' in README.md.
"""

import re
import subprocess
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]

# LISA is maintained separately and is not checked.
SKIPPED_NAMES = re.compile(r"lisa|jikken|pareeksha|shiyan", re.IGNORECASE)
INCLUDE = re.compile(r'^\s*#include\s+"((?:\.\./|config/|unpack/)[^"]+)"')
INCLUDE_PATH = re.compile(r"^\s*R__ADD_INCLUDE_PATH\(\$VMCWORKDIR\)")
REMOVED_FRS = re.compile(r"\bFrs(?:Main|TPC|User|Tpat|VFTX|TravMus)(?:Reader|Raw2Cal|Spectra)\b"
                         r"|\bEXT_STR_h101_(?:frs(?:main|tpc|user|tpat|vftx)|travmus)_onion")


def macros():
    names = subprocess.check_output(["git", "ls-files", "macros"], cwd=ROOT, text=True).splitlines()
    for name in names:
        path = ROOT / name
        if path.suffix == ".C" and not SKIPPED_NAMES.search(name) and path.is_file():
            yield name, path.read_text(errors="replace").splitlines()


class MacroPortabilityTest(unittest.TestCase):
    def test_includes_work_from_any_folder(self):
        problems = []
        for name, lines in macros():
            path_added = False
            for number, line in enumerate(lines, 1):
                path_added = path_added or bool(INCLUDE_PATH.match(line))
                match = INCLUDE.match(line)
                if not match:
                    continue
                target = match.group(1)
                if target.startswith("../"):
                    problems.append(f"{name}:{number}: path depends on the macro's folder: {target}")
                elif not path_added:
                    problems.append(f"{name}:{number}: R__ADD_INCLUDE_PATH($VMCWORKDIR) must come first")
                elif ".gen." not in target and not (ROOT / target).is_file():
                    problems.append(f"{name}:{number}: no such file: {target}")
        self.assertFalse(problems, "\n" + "\n".join(problems))

    def test_no_removed_frs_classes(self):
        found = [f"{name}:{number}: {line.strip()}" for name, lines in macros()
                 for number, line in enumerate(lines, 1) if REMOVED_FRS.search(line)]
        self.assertFalse(found, "\n" + "\n".join(found))


if __name__ == "__main__":
    unittest.main()
