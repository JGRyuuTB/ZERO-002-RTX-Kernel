#!/usr/bin/env python3
"""Idempotently hook uname_spoof into kernel/sys.c and kernel/Makefile."""
import re, sys, pathlib

root = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else ".")
sys_c = root / "kernel/sys.c"
mk = root / "kernel/Makefile"

if not (root / "kernel/uname_spoof.c").exists():
    sys.exit("kernel/uname_spoof.c missing")

src = sys_c.read_text()
if "uname_spoof_apply" not in src:
    m = re.search(r"SYSCALL_DEFINE1\(\s*newuname\b.*?\n\{.*?up_read\(&uts_sem\);\n", src, re.S)
    if not m:
        sys.exit("newuname() not found in kernel/sys.c")
    block = m.group(0)
    src = src.replace(block, block + "\tuname_spoof_apply(&tmp);\n", 1)
    decl = "struct new_utsname;\nextern void uname_spoof_apply(struct new_utsname *u);\n\n"
    idx = src.index("SYSCALL_DEFINE1(newuname")
    src = src[:idx] + decl + src[idx:]
    sys_c.write_text(src)
    print("patched kernel/sys.c")

m = mk.read_text()
if "uname_spoof.o" not in m:
    mk.write_text(m.rstrip("\n") + "\nobj-y += uname_spoof.o\n")
    print("patched kernel/Makefile")
print("uname spoof hooks OK")
