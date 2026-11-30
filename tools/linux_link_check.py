#!/usr/bin/env python3
"""Reject a Linux link in which a weak reference has no definition.

The Linux build marks every MSVC inline function `#pragma weak` (see
tools/linux_msvc_semantics.py). A reference to such a name that no object
defines stays a weak undefined symbol, which the linker silently resolves to
address 0 - and then drops from a non-PIE executable's symbol table, so the
check has to look at the input objects rather than the output.

It also rejects an executable that imports glibc's wide character
functions: the game uses a 16-bit wchar_t, so they would misread its strings.

It also rejects any weak fallback in halo_linker_common.o that another object
already defines: on Windows COFF a weak fallback can override a tentative
COMMON definition in the owning unit.

Usage: linux_link_check.py <response file listing the objects> [executable]
"""

import os
import re
import shlex
import shutil
import subprocess
import sys
from typing import Dict, List, Set, Tuple

# Weak references the C runtime and libgcc make themselves.
RUNTIME_WEAK_REFERENCES = {
    "__gmon_start__",
    "_ITM_deregisterTMCloneTable",
    "_ITM_registerTMCloneTable",
    "__cxa_finalize",
    "_Jv_RegisterClasses",
    "__pthread_key_create",
    "pthread_cancel",
}


# llvm-nm also reads the LLVM bitcode objects of link-time optimised builds
NM = shutil.which("llvm-nm") or "nm"


# global definitions only: a file-local static copy (t, d, ...) cannot
# satisfy a reference from another object
DEFINED_TYPES = set("TDBRCVW")


def symbol_table(objects: List[str]) -> Tuple[Dict[str, Set[str]], List[str]]:
    """Map each object symbol name to its nm type letters, and list redundant halo_linker_common.o fallbacks."""
    output = subprocess.run(
        [NM, "--format=posix", "-A", *objects],
        check=True, capture_output=True, text=True,
    ).stdout
    symbols: Dict[str, Set[str]] = {}
    common_defined: Set[str] = set()
    other_defined: Set[str] = set()
    for line in output.splitlines():
        if ": " not in line:
            continue
        obj_path, rest = line.split(": ", 1)
        fields = rest.split()
        # "<path>: name type [value size]"
        if len(fields) >= 2 and len(fields[1]) == 1:
            name, sym_type = fields[0], fields[1]
            symbols.setdefault(name, set()).add(sym_type)
            if os.path.basename(obj_path) == "halo_linker_common.o":
                # only halo_linker_common.c's own weak fallbacks, not compiler/PGO metadata
                if sym_type in {"W", "V"} and not name.startswith("__"):
                    common_defined.add(name)
            elif sym_type in DEFINED_TYPES:
                other_defined.add(name)
    return symbols, sorted(common_defined & other_defined)


def main() -> None:
    with open(sys.argv[1], "r", encoding="utf-8") as response:
        objects = [path for line in response for path in shlex.split(line)]
    symbols, redundant_common = symbol_table(objects)
    missing = sorted(
        name
        for name, types in symbols.items()
        if types & {"w", "v"}
        and not types & DEFINED_TYPES
        and name not in RUNTIME_WEAK_REFERENCES
    )
    if len(sys.argv) > 2:
        imports = subprocess.run(
            [NM, "--undefined-only", sys.argv[2]],
            check=True, capture_output=True, text=True,
        ).stdout.split()
        wide = sorted(
            name for name in imports
            if re.match(r"(wcs|wmem|[a-z]*wprintf|towlower|towupper|isw)", name.split("@")[0])
        )
        if wide:
            print("the executable imports glibc wide character functions, which assume "
                  "a 32-bit wchar_t: " + ", ".join(wide))
            sys.exit(1)
    if redundant_common:
        print(f"{len(redundant_common)} weak fallback(s) in halo_linker_common.c already defined "
              "by another object (remove them; on Windows COFF they can override tentative COMMON storage):")
        for name in redundant_common:
            print(f"  {name}")
        sys.exit(1)
    if missing:
        print(f"{len(missing)} weak reference(s) that no object defines "
              "(they would silently resolve to address 0):")
        for name in missing:
            print(f"  {name}")
        sys.exit(1)


if __name__ == "__main__":
    main()
