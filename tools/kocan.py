# SPDX-License-Identifier: MIT
# Copyright (c) 2026 A. Akif T.
"""Tanımsız simgeleri AOSP libc/libm/libdl haritalarında arar, API düzeyini denetler ve boş koçan kaynakları yazar.
Kullanım: llvm-nm -u ... | python3 -I kocan.py BIONIC_LIBC API ABI CIKTI"""
import re, sys
from pathlib import Path
libc, api, abi, out = Path(sys.argv[1]), int(sys.argv[2]), sys.argv[3], Path(sys.argv[4])
arch = {"armeabi-v7a": "arm", "arm64-v8a": "arm64", "x86": "x86", "x86_64": "x86_64"}[abi]
haritalar = {"c": libc / "libc.map.txt", "m": libc.parent / "libm/libm.map.txt", "dl": libc.parent / "libdl/libdl.map.txt"}
tablo = {}
for kit, yol in haritalar.items():
    for satir in yol.read_text().splitlines():
        m = re.match(r"\s+(\w+);\s*(#.*)?$", satir)
        if not m:
            continue
        etiket = (m[2] or "").lstrip("# ").split()
        mimari = [e for e in etiket if e in ("arm", "arm64", "x86", "x86_64", "riscv64")]
        if mimari and arch not in mimari:
            continue
        genel = [int(e[11:]) for e in etiket if re.fullmatch(r"introduced=\d+", e)]
        ozel = [int(e.split("=")[1]) for e in etiket if re.fullmatch(rf"introduced-{arch}=\d+", e)]
        tablo.setdefault(m[1], (kit, (ozel or genel or [0])[0], "var" in etiket))
# Güncel haritalar 21 altını ayırt etmez; eski sürümler için 4.0.3 kaynağından doğrulanmış liste kullanılır.
eski = None
if api < 21:
    eski = {x.strip() for x in Path(__file__).with_name("simgeler-api15.txt").read_text().splitlines() if x[:1] != "#"}
kullan, sorun = {}, []
for s in sorted(set(sys.stdin.read().split())):
    if s in ("_GLOBAL_OFFSET_TABLE_",) or s.startswith("__dso"):
        continue
    if s not in tablo or tablo[s][1] > api:
        sorun.append(f"{s} ({'haritada yok' if s not in tablo else 'API %d' % tablo[s][1]})")
        continue
    if eski is not None and s not in eski:
        sorun.append(f"{s} (4.0.3 libc'sinde doğrulanmadı)")
        continue
    kit, _, degisken = tablo[s]
    kullan.setdefault(kit, []).append(f"long {s};" if degisken or s == "__stack_chk_guard" else f"void {s}(void){{}}")
if sorun:
    sys.exit(f"{abi} API {api}: kullanılamayan simgeler: " + ", ".join(sorun))
for kit, satirlar in kullan.items():
    (out / f"lib{kit}.c").write_text("\n".join(satirlar) + "\n")
