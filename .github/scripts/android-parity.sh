#!/usr/bin/env bash
set -euo pipefail

remote=/data/local/tmp/vedh-parity
adb shell mkdir -p "$remote"
adb push build/android-parity/parity.jar build/android-parity/libvishwamitra_vedh_jni.so \
    build/vishwamitra-vedh-de440.vvd tests/binding_parity.tsv "$remote/"
adb shell chmod 444 "$remote/parity.jar"
adb shell "CLASSPATH=$remote/parity.jar LD_LIBRARY_PATH=$remote \
    app_process -Djava.library.path=$remote /system/bin Example \
    $remote/vishwamitra-vedh-de440.vvd $remote/binding_parity.tsv"
