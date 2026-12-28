# SPDX-License-Identifier: MIT
# Copyright (c) 2026 A. Akif T.
"""Softmax ya da tek gizli katmanlı MLP ağırlıklarını uygulamanın okuduğu .h biçimine çevirir (çıkarımda Python yok).

python3 disa_aktar_ag.py PROJE_KLASORU AGIRLIK.npy CIKTI.h
  AGIRLIK.npy: rakam/rakipler.py düzeni: Softmax.W [785, 10]  ya da  Mlp.P [795*H + 10]
  (eğitimden sonra: np.save("agirlik.npy", model.W)  ya da  np.save("agirlik.npy", model.P))
Niceleme projenin kendi rakam/nicele.py koduyla yapılır; ölçek görüntüleri veri/nist-hsf6.xz'den alınır."""
import lzma, sys
from collections import namedtuple
from pathlib import Path
from types import SimpleNamespace as NS
import numpy as np

proje, girdi, cikti = Path(sys.argv[1]), np.load(sys.argv[2]).astype("f4"), Path(sys.argv[3])
sys.path.append(str(proje))
from rakam import nicele  # noqa: E402

K = namedtuple("K", "tur giris cikis H")
if girdi.shape == (785, 10):
    ad, parcalar = "softmax", [(K("T", 784, 10, 0), girdi[:784].T, girdi[784])]
else:
    H = (girdi.size - 10) // 795
    assert girdi.ndim == 1 and H > 0 and girdi.size == 795 * H + 10, "ağırlık boyu tanınmadı"
    W1, b1 = girdi[: 784 * H].reshape(784, H).T, girdi[784 * H : 785 * H]
    W2, b2 = girdi[785 * H : 795 * H].reshape(H, 10).T, girdi[795 * H :]
    ad, parcalar = f"mlp{H}", [(K("T", 784, H, 0), W1, b1), (K("T", H, 10, 0), W2, b2)]
n = 61094
ham = lzma.decompress((proje / "veri" / "nist-hsf6.xz").read_bytes())
X = np.frombuffer(ham, np.uint8, offset=8 * n).reshape(n, 784)[::120]
q = nicele.nicele(NS(parcala=lambda: parcalar, ad=ad, anlam=None), X)
cikti.write_text(q.c_basligi("rakam_" + ad), encoding="utf-8")
print(cikti, ad, q.flash, "bayt")
