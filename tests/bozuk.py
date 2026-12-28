# SPDX-License-Identifier: MIT
# Copyright (c) 2026 A. Akif T.
"""Model yükleyiciye bozulmuş dosyalar verir; çökme (sinyal ya da sanitizer) olmamalı."""
import random, re, subprocess, sys
from pathlib import Path
prog, md, out = sys.argv[1], Path(sys.argv[2]), Path(sys.argv[3])
random.seed(1); cokme = 0
(out / "g").write_bytes(bytes([200]) * 784)
for ad in ["rakam_model_cnn.h", "rakam_model_mlp.h", "model_mini.h", "rakam_model_cnn11.h"]:
    s = (md / ad).read_text()
    for i in range(350):
        t = s
        if i % 4 == 0: t = s[: random.randrange(len(s))]
        elif i % 4 == 1:
            for _ in range(random.randint(1, 4)):
                p = random.randrange(len(s)); t = t[:p] + random.choice("0123456789{},;[]-RK_ ") + t[p + 1:]
        else:
            m = list(re.finditer(r"(?<![A-Za-z_])\d+", s))
            x = random.choice(m[:40] if i % 4 == 2 else m[-40:])
            t = s[: x.start()] + random.choice(["0", "1", "255", "65535", "2147483647", "-1", "99999999999", str(int(x[0]) + 1)]) + s[x.end():]
        (out / "m.h").write_text(t)
        r = subprocess.run([prog, str(out / "m.h"), str(out / "g")], capture_output=True, timeout=60)
        if r.returncode not in (0, 1) or b"Sanitizer" in r.stderr or b"runtime error" in r.stderr:
            cokme += 1
            if cokme < 4: (out / f"cokme{cokme}.h").write_text(t); print(ad, i, r.stderr[:600].decode(errors="replace"))
print("çökme:", cokme, "/ 1400")
