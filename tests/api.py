# SPDX-License-Identifier: MIT
# Copyright (c) 2026 A. Akif T.
"""Çalışan sunucuya karşı API sınaması: python3 -I api.py PORT sinama.npz [ANAHTAR]"""
import json, socket, sys, concurrent.futures as cf, urllib.request as u
import numpy as np
P = int(sys.argv[1]); d = np.load(sys.argv[2]); X, y = d["X"], d["y"]; K = sys.argv[3] if len(sys.argv) > 3 else ""
def ist(yol, govde=None, tur="application/octet-stream", anahtar=K):
    r = u.Request(f"http://127.0.0.1:{P}{yol}", data=govde, headers={"Content-Type": tur, "X-API-Key": anahtar})
    try:
        with u.urlopen(r, timeout=20) as c: return c.status, c.read()
    except u.HTTPError as e: return e.code, e.read()
hata = 0
def bekle(ad, sonuc, kod):
    global hata
    ok = sonuc[0] == kod; hata += not ok
    print(("tamam " if ok else "HATA  ") + ad, sonuc[0], sonuc[1][:110].decode("utf-8", "replace").strip())
C = "/api/v1/classify?model=rakam_model_cnn.h"
bekle("sayfa", ist("/"), 200)
bekle("modeller", ist("/api/v1/models"), 200)
bekle("ham bayt", ist(C, X[0].tobytes()), 200)
bekle("json", ist(C, json.dumps({"pixels": X[0].tolist()}).encode(), "application/json"), 200)
bekle("metin", ist(C + "&format=text", X[0].tobytes()), 200)
bekle("vulkan", ist(C + "&backend=vulkan", X[0].tobytes()), 200)
bekle("ön işleme", ist(C + "&preprocess=1", X[0].tobytes()), 200)
bekle("boş çizim", ist(C + "&preprocess=1", bytes(784)), 200)
bekle("56x56", ist(C + "&preprocess=1&w=56&h=56", np.kron(X[0].reshape(28, 28), np.ones((2, 2), np.uint8)).tobytes()), 200)
bekle("eksik bayt", ist(C, bytes(783)), 400)
bekle("bozuk json", ist(C, b'{"pixels":[1,2]}', "application/json"), 400)
bekle("bilinmeyen model", ist("/api/v1/classify?model=yok", bytes(784)), 404)
bekle("w sınırı", ist(C + "&w=100000&h=100000&preprocess=1", bytes(784)), 400)
bekle("büyük gövde", ist(C, bytes(200000)), 413)
bekle("yanlış yöntem", ist(C), 405)
bekle("yok", ist("/x"), 404)
if K: bekle("anahtarsız", ist("/api/v1/models", anahtar=""), 401)
for ham in [b"\r\n\r\n", b"GET " + b"A" * 9000, b"POST " + C.encode() + b" HTTP/1.1\r\nContent-Length: -5\r\n\r\n", bytes(range(256)) * 20]:
    s = socket.create_connection(("127.0.0.1", P)); 
    try: s.sendall(ham); s.shutdown(socket.SHUT_WR); s.settimeout(8); s.recv(100)
    except OSError: pass
    s.close()
with cf.ThreadPoolExecutor(12) as h:
    for ad in ("model.h", "rakam_model_cnn.h"):
        for arka in ("cpu", "vulkan"):
            r = list(h.map(lambda i: ist(f"/api/v1/classify?model={ad}&backend={arka}&format=text", X[i].tobytes()), range(200)))
            print("eşzamanlı", ad, arka, "200:", sum(a == 200 for a, _ in r), {(a, b[:60]) for a, b in r if a != 200}, "doğruluk:", np.mean([a == 200 and int(b) == y[i] for i, (a, b) in enumerate(r)]))
bekle("son durum", ist("/api/v1/models"), 200)
print("BAŞARISIZ" if hata else "API TAMAM")
