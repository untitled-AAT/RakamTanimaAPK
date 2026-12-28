# SPDX-License-Identifier: MIT
# Copyright (c) 2026 A. Akif T.
"""Sınama için küçük modeller (NIST hsf_6 ile eğitilir), projenin kendi dışa aktarma koduyla yazılır.
Kullanım: python3 -I deneme_modelleri.py PROJE_KLASORU CIKTI_KLASORU   (gerçek modellerinizin yerini tutmaz)"""
import lzma, sys, time
from collections import namedtuple
from pathlib import Path
from types import SimpleNamespace as NS
import numpy as np
from sklearn.decomposition import PCA
from sklearn.svm import SVC

proje, cikti = Path(sys.argv[1]), Path(sys.argv[2])
sys.path.append(str(proje))
from rakam import gomulu_svm, nicele  # noqa: E402

n = 61094
b = lzma.decompress((proje / "veri" / "nist-hsf6.xz").read_bytes())
y = np.frombuffer(b, "<i4", count=2 * n).reshape(n, 2)[:, 0].astype(np.int64)
X = np.frombuffer(b, np.uint8, offset=8 * n).reshape(n, 784)
r = np.random.default_rng(0)
s = r.permutation(n)
tr, te = s[:30000], s[30000:32000]
F = X.astype("f4") / 255
np.savez(cikti / "sinama.npz", X=X[te], y=y[te])

def svm(ad, k, m):
    i = tr[:m]
    p = PCA(k, random_state=0).fit(F[i])
    Z = (F[i] - p.mean_) @ p.components_.T
    c = SVC(C=3, gamma=0.04, decision_function_shape="ovo").fit(Z, y[i])
    model = NS(pca=(p.mean_.astype("f4"), p.components_.T.astype("f4")),
               svm=NS(SV=c.support_vectors_.astype("f4"), bas=np.r_[0, np.cumsum(c.n_support_)].astype("i4"),
                      W=c.dual_coef_.T.astype("f4"), rho=(-c.intercept_).astype("f4"), k=k, C=3, gamma=0.04,
                      nsv=len(c.support_vectors_)))
    gomulu_svm.c_basligi(model, cikti / f"{ad}.h", "deneme")

svm("model", 50, 12000)
svm("model_mini", 20, 3000)

K = namedtuple("K", "tur giris cikis H")

def havuz(a):
    N, H, _, C = a.shape
    h = H // 2
    v = a[:, : 2 * h, : 2 * h].reshape(N, h, 2, h, 2, C).transpose(0, 1, 3, 5, 2, 4).reshape(N, h, h, C, 4)
    j = v.argmax(-1)
    return np.take_along_axis(v, j[..., None], -1)[..., 0], j

def havuz_geri(g, j, H):
    N, h, _, C = g.shape
    v = np.zeros((N, h, h, C, 4), "f4")
    np.put_along_axis(v, j[..., None], g[..., None], -1)
    a = np.zeros((N, H, H, C), "f4")
    a[:, : 2 * h, : 2 * h] = v.reshape(N, h, h, C, 2, 2).transpose(0, 1, 4, 2, 5, 3).reshape(N, 2 * h, 2 * h, C)
    return a

def egit(katmanlar, tur, m):
    P = []
    for k in katmanlar:
        gir = (9 if k.tur == "K" else 1) * k.giris
        P += [r.normal(0, np.sqrt(2 / gir), (k.cikis, gir)).astype("f4"), np.zeros(k.cikis, "f4")]
    M, V = [0 * p for p in P], [0 * p for p in P]
    t = 0
    for e in range(tur):
        sira = r.permutation(tr[:m])
        for bas in range(0, m, 64):
            i = sira[bas : bas + 64]
            a = F[i].reshape(-1, 28, 28, 1)
            iz = []
            for L, k in enumerate(katmanlar):
                W, bb = P[2 * L], P[2 * L + 1]
                if k.tur == "K":
                    pad = np.pad(a, ((0, 0), (1, 1), (1, 1), (0, 0)))
                    col = np.concatenate([pad[:, u // 3 : u // 3 + k.H, u % 3 : u % 3 + k.H] for u in range(9)], -1)
                    z = col @ W.T + bb
                    cik, j = havuz(np.maximum(z, 0))
                    iz.append((col, z, j, a.shape))
                    a = cik
                else:
                    x = a.reshape(len(i), -1)
                    z = x @ W.T + bb
                    iz.append((x, z, None, a.shape))
                    a = z if L == len(katmanlar) - 1 else np.maximum(z, 0)
            q = np.exp(a - a.max(1, keepdims=True))
            q /= q.sum(1, keepdims=True)
            q[np.arange(len(i)), y[i]] -= 1
            g = q / len(i)
            G = [None] * len(P)
            for L in range(len(katmanlar) - 1, -1, -1):
                k, W = katmanlar[L], P[2 * L]
                x, z, j, sekil = iz[L]
                if k.tur == "T":
                    if L != len(katmanlar) - 1:
                        g = g * (z > 0)
                    G[2 * L], G[2 * L + 1] = g.T @ x, g.sum(0)
                    g = (g @ W).reshape(sekil)
                else:
                    g = havuz_geri(g.reshape(len(i), k.H // 2, k.H // 2, k.cikis), j, k.H) * (z > 0)
                    G[2 * L] = g.reshape(-1, k.cikis).T @ x.reshape(-1, x.shape[-1])
                    G[2 * L + 1] = g.sum((0, 1, 2))
                    if L:
                        gc = g @ W
                        gp = np.zeros((len(i), k.H + 2, k.H + 2, k.giris), "f4")
                        for u in range(9):
                            gp[:, u // 3 : u // 3 + k.H, u % 3 : u % 3 + k.H] += gc[..., u * k.giris : (u + 1) * k.giris]
                        g = gp[:, 1:-1, 1:-1]
            t += 1
            for n_, p in enumerate(P):
                M[n_] = 0.9 * M[n_] + 0.1 * G[n_]
                V[n_] = 0.999 * V[n_] + 0.001 * G[n_] ** 2
                p -= 0.003 * (M[n_] / (1 - 0.9**t)) / (np.sqrt(V[n_] / (1 - 0.999**t)) + 1e-8)
    return [(k, P[2 * L], P[2 * L + 1]) for L, k in enumerate(katmanlar)]

def yaz(ad, parcalar, anlam=None):
    q = nicele.nicele(NS(parcala=lambda: parcalar, ad=ad, anlam=anlam), X[tr[:500]])
    (cikti / f"rakam_model_{ad}.h").write_text(q.c_basligi("rakam_" + ad), encoding="utf-8")
    print(ad, time.strftime("%T"), flush=True)

yaz("softmax", egit([K("T", 784, 10, 0)], 4, 30000))
yaz("mlp", egit([K("T", 784, 128, 0), K("T", 128, 10, 0)], 6, 30000))
p = egit([K("K", 1, 8, 28), K("K", 8, 16, 14), K("K", 16, 32, 7), K("T", 288, 10, 0)], 4, 16000)
yaz("cnn", p)
# alt sınıf + anlam tablosu yolunu da sınamak için 11 çıkışlı sürüm
k4, W, bb = p[3]
yaz("cnn11", p[:3] + [(K("T", 288, 11, 0), np.vstack([W, W[0] * 0.98]), np.r_[bb, bb[0]].astype("f4"))],
    np.r_[np.arange(10), 0])
