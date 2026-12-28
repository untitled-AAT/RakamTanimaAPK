# SPDX-License-Identifier: MIT
# Copyright (c) 2026 A. Akif T.
"""Uygulama çekirdeği ile projenin özgün C kodu aynı sonucu veriyor mu?
python3 -I eslik.py PROJE MODELLER ESLIK_PROGRAMI [--vk]"""
import os, subprocess, sys, tempfile
from pathlib import Path
import numpy as np
proje, md, prog = Path(sys.argv[1]), Path(sys.argv[2]), sys.argv[3]
d = np.load(md / "sinama.npz")
X, y = d["X"], d["y"]
t = Path(tempfile.mkdtemp())
(t / "x.bin").write_bytes(X.tobytes())
kotu = 0
for h in sorted(md.glob("*.h")):
    if h.name.startswith("rakam_model"):
        ad = "rakam_" + h.stem[len("rakam_model_"):]
        src = f'#include <stdio.h>\n#include "{h}"\n#include "rakam.c"\nint main(){{static int32_t ram[1<<20];uint8_t g[784];RakamSonuc s;while(fread(g,1,784,stdin)==784){{int k=rakam_sinifla(&{ad},g,ram,&s);printf("%d %d",k,s.pay);for(int c=0;c<10;c++)printf(" %d",s.skor[c]);puts("");}}}}'
        ek = []
    else:
        src = '#include <stdio.h>\n#include "svm_cikarim.c"\nint main(){uint8_t g[784];while(fread(g,1,784,stdin)==784)printf("%d\\n",svm_siniflandir(g,0));}'
        ek = [f'-DMODEL_BASLIK="{h}"']
    (t / "o.c").write_text(src)
    subprocess.run(["gcc", "-O2", "-ffp-contract=off", *ek, f"-I{proje/'c'}", str(t / "o.c"), "-o", str(t / "o")], check=True)
    asil = subprocess.run([str(t / "o")], input=X.tobytes(), capture_output=True, check=True).stdout.decode().split("\n")
    for vk in [False, True] if "--vk" in sys.argv else [False]:
        cik = subprocess.run([prog, str(h), str(t / "x.bin"), *(["vk"] if vk else [])], capture_output=True, check=True).stdout.decode().split("\n")
        fark = sum(a != b for a, b in zip(asil, cik)) + abs(len(asil) - len(cik))
        dog = np.mean([int(s.split()[0]) == v for s, v in zip(cik, y) if s])
        print(f"{h.name:28s} {'vulkan' if vk else 'cpu   '} görüntü={len(X)} fark={fark} doğruluk={dog:.4f}")
        kotu += fark
sys.exit(bool(kotu))
