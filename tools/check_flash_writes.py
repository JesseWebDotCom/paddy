#!/usr/bin/env python3
"""Flash writes (NVS set/erase/commit, OTA, partition writes) abort on a task whose stack is in PSRAM.
This check keeps the writers in a known list of files, each of which calls paddy_flash_stack_check() first, and
keeps them out of the files whose tasks have PSRAM stacks (net.c, api.c, camera.c, and the UI). Run by make test."""
import re, sys, pathlib
root = pathlib.Path(__file__).resolve().parent.parent / "tab5"
WRITE = re.compile(r"\b(nvs_set_\w+|nvs_erase_\w+|nvs_commit|esp_ota_(begin|write|end|set_boot_partition|mark_app_valid_cancel_rollback)|esp_partition_(write|erase_range)|esp_flash_(write|erase_region))\b")
ALLOWED = {"main/main.c", "main/ota.c", "main/boot.c", "main/presence.c"}
bad = []
for p in sorted(list((root / "main").glob("*.c")) + list((root / "components").rglob("*.c")) + list((root / "components").rglob("*.inc"))):
    rel = p.relative_to(root).as_posix()
    text = p.read_text(errors="replace")
    hits = [i + 1 for i, l in enumerate(text.splitlines()) if WRITE.search(l.split("//")[0])]
    if not hits:
        continue
    if rel not in ALLOWED:
        bad.append(f"{rel}:{hits[0]}: a flash write outside the allowed files {sorted(ALLOWED)} (route it through cfg_save_str / the writer task)")
    elif "paddy_flash_stack_check(" not in text:
        bad.append(f"{rel}: writes flash but never calls paddy_flash_stack_check()")
for f in ("main/net.c", "main/api.c", "main/camera.c"):
    t = (root / f).read_text()
    if re.search(r"nvs_open\([^;]*NVS_READWRITE", t):
        bad.append(f"{f}: opens NVS read-write on a PSRAM-stack task; use NVS_READONLY or cfg_save_str")
if bad:
    print("\n".join(bad)); sys.exit(1)
print("flash writes: only in", sorted(ALLOWED), "- all guarded")
