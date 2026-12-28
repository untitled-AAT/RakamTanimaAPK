# SPDX-License-Identifier: MIT
# Copyright (c) 2026 A. Akif T.
"""Model .c/.h dosyasını uygulamanın hızlı okuduğu ikili biçime çevirir (yalnız derleme zamanı aracı).
Biçim: "RKM1", uint32 metin boyu, metin (dizi gövdeleri {@ofset}), 4'e hizalı ham diziler (little-endian).
Kullanım: python3 -I paketle.py CIKTI_KLASORU model.c..."""
import re, struct, sys
from pathlib import Path

TIP = {"int8_t": "b", "uint8_t": "B", "int16_t": "h", "uint16_t": "H", "int32_t": "i", "uint32_t": "I", "float": "f"}
KACIS = {"n": 10, "t": 9, "r": 13, "a": 7, "b": 8, "f": 12, "v": 11, "\\": 92, '"': 34, "'": 39, "?": 63}


def c_dize(metin):
    """Ardışık C dize sabitlerinin baytları."""
    cik = bytearray()
    for parca in re.finditer(r'"((?:[^"\\\n]|\\.)*)"', metin):
        for m in re.finditer(r"\\([0-7]{1,3})|\\x([0-9a-fA-F]+)|\\(.)|([^\\]+)", parca[1]):
            if m[1]:
                cik.append(int(m[1], 8))
            elif m[2]:
                cik.append(int(m[2], 16))
            elif m[3]:
                cik.append(KACIS[m[3]])
            else:
                cik += m[4].encode("latin-1")
    return bytes(cik)


def paketle(kaynak):
    s = Path(kaynak).read_text(encoding="latin-1")
    veri = bytearray()

    def ekle(ham):
        veri.extend(b"\0" * (-len(veri) % 4))
        o = len(veri)
        veri.extend(ham)
        return o

    cik = []
    # orman: düğümler dize sabitli bir union içinde
    u = re.search(r"static const union \{\s*char yazi\[\d+\];\s*uint32_t sayi\[(\d+)\];\s*\} \w+ = \{(.*?)\n\};", s, re.S)
    if u:
        n = int(u[1])
        ham = c_dize(u[2])
        assert len(ham) <= 4 * n + 1
        cik.append("static const uint32_t orman_dugum[%d] = {@%d};" % (n, ekle(ham[:4 * n].ljust(4 * n, b"\0"))))
        s = s[:u.start()] + s[u.end():]
    s = re.sub(r"/\*.*?\*/", " ", s, flags=re.S)
    cik += re.findall(r"^#define (?:MODEL|ORMAN)_\w+ +[^\n]+$", s, re.M)
    for m in re.finditer(r"static const (\w+) (\w+)(?:\[(\d+)\])? = \{(.*?)\};", s, re.S):
        tip, ad, n, govde = m.groups()
        if tip in TIP:
            d = [x for x in govde.replace("\n", " ").split(",") if x.strip()]
            assert len(d) == int(n), (kaynak, ad)
            d = [float(x.strip().rstrip("f")) if tip == "float" else int(x) for x in d]
            cik.append("static const %s %s[%s] = {@%d};" % (tip, ad, n, ekle(struct.pack("<%d%s" % (len(d), TIP[tip]), *d))))
        else:
            cik.append(m[0])
    metin = "\n".join(cik).encode("latin-1")
    metin += b" " * (-len(metin) % 4)
    return b"RKM1" + struct.pack("<I", len(metin)) + metin + bytes(veri)


if __name__ == "__main__":
    hedef = Path(sys.argv[1])
    hedef.mkdir(parents=True, exist_ok=True)
    for y in sys.argv[2:]:
        (hedef / Path(y).stem).write_bytes(paketle(y))
