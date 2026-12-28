#!/bin/bash
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 A. Akif T.
# Özgür araçlarla APK derler (Ubuntu 24.04). Google SDK/NDK indirmesi ve Gradle gerekmez.
#   sudo apt install openjdk-21-jdk-headless aapt apksigner zipalign dalvik-exchange glslang-tools clang lld llvm \
#       gcc-arm-linux-gnueabi gcc-aarch64-linux-gnu gcc-i686-linux-gnu git curl zip python3
#   ./build.sh            -> build/<tarih>/RakamSunucu.apk  (her derleme yeni bir klasöre; eskisi silinmez)
# models/ içindeki model dosyaları APK'ya gömülür. MODELS=0: modelsiz.
set -euo pipefail
cd "$(dirname "$0")"
KOK=$PWD
D=${DEPS:-$KOK/deps}
B=$KOK/build/$(date +%Y%m%d-%H%M%S)
mkdir -p "$D" "$B"/{gen,classes,obj,apk,stub,assets/models}
# derleme zamanı bağımlılıkları
[ -d "$D/bionic" ] || git clone --depth 1 https://github.com/aosp-mirror/platform_bionic.git "$D/bionic"
[ -d "$D/vkh" ] || git clone --depth 1 https://github.com/KhronosGroup/Vulkan-Headers.git "$D/vkh"
JAR=${ANDROID_JAR:-$D/android-34.jar}
[ -f "$JAR" ] || curl -fL -o "$JAR" https://raw.githubusercontent.com/Reginer/aosp-android-jar/main/android-34/android.jar

sh tools/spv.sh "$B/gen"
RES=$(clang -print-resource-dir)
JNIH=$(dirname "$(readlink -f "$(command -v javac)")")/../include   # JNI ABI başlığı (OpenJDK)
BI=$D/bionic/libc
SRC="model motor son vk sunucu jni rakam rakam_on"

derle() { # abi hedef api uapi-asm libgcc-üçlüsü ek-bayraklar
    local abi=$1 t=$2 api=$3 asm=$4 gcc=$5; shift 5
    local o=$B/obj/$abi s=$B/stub/$abi
    mkdir -p "$o" "$s" "$B/apk/lib/$abi"
    for f in $SRC; do
        clang --target=$t$api -c -O2 -fPIC -ffp-contract=off -fvisibility=hidden -fstack-protector-strong \
            -Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers \
            -nostdinc -isystem "$RES/include" -isystem "$BI/include" -isystem "$BI/kernel/uapi" \
            -isystem "$BI/kernel/uapi/$asm" -isystem "$BI/kernel/android/uapi" \
            -I"$JNIH" -I"$JNIH/linux" -I"$D/vkh/include" -I"$B/gen" -Ijni "$@" jni/$f.c -o "$o/$f.o"
    done
    # NDK yerine: kullanılan simgelerden bağlama koçanları üretilir; AOSP simge haritasıyla API düzeyi denetlenir
    local lg
    lg=$($gcc-gcc -print-libgcc-file-name)
    ld.lld -r "$o"/*.o "$lg" -o "$o.tum.o"
    llvm-nm -u "$o.tum.o" | awk '{print $NF}' | python3 -I tools/kocan.py "$BI" "$api" "$abi" "$s"
    local bagla=()
    for k in c m dl; do
        [ -f "$s/lib$k.c" ] || continue
        clang --target=$t$api -shared -fPIC -nostdlib -fno-builtin -w -fuse-ld=lld -Wl,-soname,lib$k.so \
            "$s/lib$k.c" -o "$s/lib$k.so"
        bagla+=("-l$k")
    done
    clang --target=$t$api -shared -nostdlib -fuse-ld=lld "$o"/*.o -o "$B/apk/lib/$abi/librakam.so" \
        -L"$s" "${bagla[@]}" "$lg" \
        $([ "$abi" = arm64-v8a ] && echo -Wl,--fix-cortex-a53-843419) \
        -Wl,-soname,librakam.so -Wl,--no-undefined -Wl,--hash-style=both -Wl,-z,max-page-size=16384 \
        -Wl,-z,relro,-z,now -Wl,--exclude-libs,ALL -Wl,--build-id=sha1 -Wl,-s
}
derle armeabi-v7a armv7a-linux-androideabi 15 asm-arm   arm-linux-gnueabi -march=armv7-a -mfloat-abi=softfp -mfpu=vfpv3-d16
if [ "${UYUM:-0}" != 1 ]; then # UYUM=1: yalnız 32 bit ARM ve yalnız v1 imza (Android 4.0.3-10; 11+ kabul etmez)
derle arm64-v8a   aarch64-linux-android    21 asm-arm64 aarch64-linux-gnu
derle x86         i686-linux-android       15 asm-x86   i686-linux-gnu -mstackrealign
derle x86_64      x86_64-linux-android     21 asm-x86   x86_64-linux-gnu
fi

aapt2 compile --dir res -o "$B/obj/res.zip"
cp assets/index.html "$B/assets/"
cp LICENSE "$B/assets/LICENSE.txt"
cp NOTICE "$B/assets/NOTICE.txt"
cp MNIST "$B/assets/MNIST.txt"
cp MODEL_KARTI "$B/assets/MODEL_KARTI.txt"
# Hakkında bölümünden kaydedilen kaynaklar. İmza anahtarı ve derleme çıktıları listede yoktur.
mkdir -p "$B/assets/kaynak"
zip -q -r -X "$B/assets/kaynak/uygulama_kaynak.zip" AndroidManifest.xml build.sh README.md LICENSE NOTICE MNIST .gitignore \
    MODEL_KARTI jni shaders java assets res tools tests models -x '*__pycache__*'
if [ -f ek/MNIST_MINI_MIT.tar.gz ]; then cp ek/MNIST_MINI_MIT.tar.gz "$B/assets/kaynak/"
else echo "uyarı: ek/MNIST_MINI_MIT.tar.gz yok; APK'ya MNIST_MINI arşivi gömülmeyecek" >&2; fi
case ${MODELS:-1} in
    0) ;;
    *) find models -type f ! -name NOTICE -exec cp {} "$B/assets/models/" \; ;;
esac
aapt2 link -0 gz -0 zip -o "$B/obj/temel.apk" -I "$JAR" --manifest AndroidManifest.xml --java "$B/gen" -A "$B/assets" "$B/obj/res.zip"
javac -source 8 -target 8 -Xlint:-options -encoding UTF-8 -bootclasspath "$JAR" -d "$B/classes" \
    java/org/rakamsunucu/*.java "$B/gen/org/rakamsunucu/R.java"
dalvik-exchange --dex --output="$B/apk/classes.dex" "$B/classes"
cp "$B/obj/temel.apk" "$B/obj/imzasiz.apk"
(cd "$B/apk" && zip -q -r "$B/obj/imzasiz.apk" classes.dex lib)
zipalign -f -p 4 "$B/obj/imzasiz.apk" "$B/obj/hizali.apk"
KS=${KEYSTORE:-$KOK/imza.keystore}
[ -f "$KS" ] || keytool -genkeypair -keystore "$KS" -storepass "${KS_PASS:-rakamsunucu}" -alias rakam -keyalg RSA \
    -keysize 3072 -validity 10000 -dname "CN=RakamSunucu"
IMZA=() ENCOK=()
[ "${UYUM:-0}" != 1 ] || { IMZA=(--v2-signing-enabled false --v3-signing-enabled false); ENCOK=(--max-sdk-version 29); }
apksigner sign "${IMZA[@]}" --ks "$KS" --ks-pass "pass:${KS_PASS:-rakamsunucu}" --v4-signing-enabled false \
    --out "$B/RakamSunucu.apk" "$B/obj/hizali.apk"
apksigner verify --min-sdk-version 15 "${ENCOK[@]}" "$B/RakamSunucu.apk"
echo "tamam: $B/RakamSunucu.apk"
