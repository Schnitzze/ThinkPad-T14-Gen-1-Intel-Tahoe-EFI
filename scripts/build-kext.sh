#!/bin/bash
# build-kext.sh NAME VERSION BUNDLE-ID SOURCE.cpp LILU-DIR MACKERNELSDK-DIR OUT-DIR
# Builds one small Lilu plugin with the Command Line Tools. Used for LiveTextFix and SharedCacheWire.
set -euo pipefail
N=$1 V=$2 I=$3 SRC=$4 LILU=$5 KSDK=$6 OUT=$7; H="$(cd "$(dirname "$0")/.." && pwd)/src/MusicGVA"
CCK=$(ls /Library/Developer/CommandLineTools/usr/lib/clang/*/lib/darwin/libclang_rt.cc_kext.a | head -1)
O="$OUT/obj-$N"; K="$OUT/$N.kext/Contents"; mkdir -p "$O" "$K/MacOS"
C=(-arch x86_64 -mmacosx-version-min=10.15 -O2 -mkernel -fno-builtin -fno-common -fstack-protector-strong -nostdlibinc -isystem "$KSDK/Headers" -I "$LILU" -DKERNEL -DKERNEL_PRIVATE -DDRIVER_PRIVATE -DAPPLE -DNeXT -DPRODUCT_NAME="$N" -DMODULE_VERSION="$V" -w)
sed -e "s/org\.yoga920\.MusicGVA, \"1\.0\.1\"/$I, \"$V\"/" -e "s/MusicGVA/$N/g" "$H/kmod_info.c" > "$O/kmod_info.c"
clang "${C[@]}" -std=gnu11 -c "$O/kmod_info.c" -o "$O/kmod_info.o"
for f in "$SRC" "$LILU/Library/plugin_start.cpp"; do clang++ "${C[@]}" -std=gnu++17 -fapple-kext -fno-rtti -fno-exceptions -c "$f" -o "$O/$(basename "${f%.cpp}").o"; done
clang++ -arch x86_64 -mmacosx-version-min=10.15 -nostdlib -Xlinker -kext -Xlinker -no_data_const -Xlinker -S "$O"/*.o -L"$(xcrun --show-sdk-path)/usr/lib" -lkmodc++ -lkmod "$CCK" -o "$K/MacOS/$N"
sed -e "s/org\.yoga920\.MusicGVA/$I/g" -e "s/MusicGVA/$N/g" -e "s/1\.0\.1/$V/g" -e '/NSHumanReadableCopyright/d' "$H/Info.plist" > "$K/Info.plist"
# macOS refuses a kext whose compatible version is higher than its own version
plutil -replace OSBundleCompatibleVersion -string "$V" "$K/Info.plist"; plutil -lint -s "$K/Info.plist"
