#!/bin/sh
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 A. Akif T.
# gölgelendiricileri SPIR-V'ye derleyip C başlığına çevirir: spv.sh ÇIKTI_KLASÖRÜ
set -e
for a in ag svm; do glslangValidator -V --target-env vulkan1.0 --vn spv_$a -o "$1/spv_$a.h" "$(dirname "$0")/../shaders/$a.comp" >/dev/null; done
