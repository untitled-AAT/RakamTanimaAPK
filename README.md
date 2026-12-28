# Rakam Sunucu

© 2026 A. Akif T. MIT lisansı: `LICENSE`. MNIST atfı: `MNIST`; üçüncü taraflar: `NOTICE`.

Android 4.0.3 (API 15) – 17 (API 37) için, yerel ağda 28×28 el yazısı rakam sınıflandırma sunucusu.
Google Play hizmeti kullanmaz. Sunucu ve çıkarım C, Android kabuğu Java'dır.

## Kurulum
1. `RakamSunucu.apk` dosyasını kurun ("bilinmeyen kaynak" izni gerekir).
2. MNIST_MINI (`c_yaz.py`) çıktısı 19 model uygulamanın içindedir (CNN, MLP, softmax, SVM, rastgele orman).
   Yeniden üretmek için: `python3 -I tools/donustur.py MNIST_MINI/c MODEL_C_KLASORU models`.
   Uygulama kaynağı ve MNIST_MINI arşivi “Hakkında” sekmesinden kaydedilir.
3. **Sunucuyu başlat**; ekrandaki adresi aynı ağdaki tarayıcıda açın.

### Kendi modelinizi ekleme
**Model dosyası ekle** ile `.rkm` ya da eski proje biçimindeki `.h`/`.c` dosyalarını seçin. MNIST_MINI `c_yaz.py`
çıktısı `.c` dosyaları doğrudan yüklenmez: bilgisayarda `tools/donustur.py` ile çevirip çıktıya `.rkm` uzantısı verin.
Dosya adı istemcideki model kimliğidir. En büyük dosya 32 MB. Henüz test edilmedi.

## Ağlar
Wi-Fi, Ethernet, erişim noktası, USB/Bluetooth ağ paylaşımı ve 127.0.0.1 adreslerine bağlanır.
Mobil veri ve VPN arayüzlerine bağlanmaz. Android 17'de "yerel ağ" izni istenir.
Bağlantı şifresiz HTTP'dir: güvenmediğiniz ağda koda TLS ekleyin, TLS özel anahtarını istemcide doğrulayın ve API anahtarı belirleyin (API anahtarı MITM engellenemiyorsa anlamsızdır).

## Yük devretme
"Çiz" sekmesinde rakam bu cihazda, uzak bir sunucuda ya da otomatik (sunucu yoksa cihazda) sınıflandırılır. Uzak
kiplerde model listesi sunucudan alınır: **istemcide kurulu olmayan modeller de seçilebilir** (“yalnız sunucuda”).
Otomatik kipte sunucu yoksa ve seçilen model cihazda değilse varsayılan CNN kullanılır ve bu ekrana yazılır.
"Süre ölç" 20 tekrarın ortanca süresini gösterir. Model kartı: `MODEL_KARTI`.

## HTTP API
Bu kılavuz sunucunun sayfasında da vardır: `http://TELEFON:8080/#api` ya da uygulamada **Sunucu → API kılavuzu**.

Anahtar ayarlıysa her `/api` isteğine `X-API-Key: ...` başlığı eklenir.

| İstek | Açıklama |
|---|---|
| `GET /api/v1/models` | açık modeller ve `vulkan` (sunuluyor mu) |
| `POST /api/v1/classify?model=ID` | gövde: 784 ham bayt (0 zemin, 255 mürekkep, satır satır) ya da JSON `{"pixels":[...]}` |

Sorgu seçenekleri: `backend=cpu|vulkan`, `preprocess=1` (rakam_on.c ile ortala/ölçekle), `w=`,`h=` (12–160,
`preprocess=1` ile), `format=text` (yanıt yalnız rakam; mikrodenetleyici için).

`digit`: 0–9; -1 emin değil (yalnız ağ modelleri), -2 boş görüntü, -3 çok karmaşık.
`scores`: ağlarda tamsayı logit, SVM'de oy sayısı, ormanda ağaç oyları, softmax'ta binde birlik logit. `inference_us`: model süresi; `total_us`: istek işleme süresi.
Hatalar: 400, 401, 403 (model ya da Vulkan kapalı), 404, 413, 503.

    curl -s http://TELEFON:8080/api/v1/models
    head -c 784 /dev/zero | curl -s --data-binary @- "http://TELEFON:8080/api/v1/classify?model=cnn_16_32_64&format=text"

ESP32 (Arduino):

    HTTPClient http;
    http.begin("http://192.168.1.20:8080/api/v1/classify?model=cnn_16_32_64&preprocess=1&format=text");
    http.addHeader("Content-Type", "application/octet-stream");
    if (http.POST(goruntu, 784) == 200) int rakam = http.getString().toInt();

## Vulkan
İsteğe bağlıdır, uygulama ayarından açılır. Ağlar ile RBF ve polinom3 SVM'lerde CPU ile aynı tamsayı sonucu hesaplar.
Doğrusal, polinom2, sigmoid SVM, orman ve softmax yalnız CPU'da çalışır (`/api/v1/models` içindeki `vulkan` alanı). Henüz test edilmedi.

## Derleme
`build.sh` başındaki paketleri kurup `./build.sh`. İmza anahtarı ilk derlemede `imza.keystore` olarak üretilir.
**Yayın için kendi anahtarınızı ve parolanızı kullanın:** `KEYSTORE=... KS_PASS=... ./build.sh` (betikteki varsayılan
parola herkese açıktır). `ek/MNIST_MINI_MIT.tar.gz` varsa APK'ya gömülür. Modelsiz derleme: `MODELS=0 ./build.sh`.
`UYUM=1 ./build.sh`: 32 bit ARM, yalnız v1 imzalı APK (Android 4.0.3–10).

## Lisans
Kod: MIT (`LICENSE`), © 2026 A. Akif T. SVM model tabloları CC BY-SA 3.0; MNIST atfı ve ayrıntı `MNIST` dosyasında;
üçüncü taraf bildirimleri `NOTICE` dosyasında. `rakam.c`, `rakam.h`, `rakam_on.c` yazarın MNIST_KART projesindendir.

## Kurulum başarısız olursa
`adb install -r RakamSunucu.apk` gerçek nedeni yazar:
- `INSTALL_FAILED_UPDATE_INCOMPATIBLE`: telefonda başka anahtarla imzalanmış kopya var. Kaldırıp kurun.
- `INSTALL_FAILED_INSUFFICIENT_STORAGE`: yer açın; APK ~57 MB'tır, modeller ayrıca ~23 MB kopyalanır.
