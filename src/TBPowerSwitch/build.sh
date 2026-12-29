#!/bin/bash
# build.sh [test]   test = switches usable without a password
set -euo pipefail
cd "$(dirname "$0")"; KSDK="${KSDK:?set KSDK to a copy of https://github.com/acidanthera/MacKernelSDK}"; N=TBPowerSwitch; ID=com.schnitzze.TBPowerSwitch; V=1.0.7
T=0; [ "${1:-}" = test ] && T=1
O=out/obj; K="out/$N.kext/Contents"; rm -rf out; mkdir -p "$O" "$K/MacOS"
CCK=$(ls /Library/Developer/CommandLineTools/usr/lib/clang/*/lib/darwin/libclang_rt.cc_kext.a | head -1)
C=(-arch x86_64 -mmacosx-version-min=11.0 -O2 -mkernel -fno-builtin -fno-common -fstack-protector-strong -nostdlibinc -isystem "$KSDK/Headers" -DKERNEL -DKERNEL_PRIVATE -DDRIVER_PRIVATE -DAPPLE -DNeXT -DTBPS_TEST=$T -Wall -Wextra -Wno-unused-parameter)
cat > "$O/kmod.c" <<X
#include <mach/mach_types.h>
#include <mach/kmod.h>
extern kern_return_t _start(kmod_info_t *ki, void *data);
extern kern_return_t _stop(kmod_info_t *ki, void *data);
__attribute__((visibility("default"))) KMOD_EXPLICIT_DECL($ID, "$V", _start, _stop)
__private_extern__ kmod_start_func_t *_realmain = 0;
__private_extern__ kmod_stop_func_t *_antimain = 0;
__private_extern__ int _kext_apple_cc = __APPLE_CC__;
X
clang "${C[@]}" -std=gnu11 -c "$O/kmod.c" -o "$O/kmod.o"
clang++ "${C[@]}" -std=gnu++17 -fapple-kext -fno-rtti -fno-exceptions -c $N.cpp -o "$O/$N.o"
clang++ -arch x86_64 -mmacosx-version-min=11.0 -nostdlib -Xlinker -kext -Xlinker -no_data_const -Xlinker -S "$O"/*.o -L"$(xcrun --show-sdk-path)/usr/lib" -lkmodc++ -lkmod "$CCK" -o "$K/MacOS/$N"
cat > "$K/Info.plist" <<X
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
<key>CFBundleDevelopmentRegion</key><string>en</string>
<key>CFBundleExecutable</key><string>$N</string>
<key>CFBundleIdentifier</key><string>$ID</string>
<key>CFBundleInfoDictionaryVersion</key><string>6.0</string>
<key>CFBundleName</key><string>$N</string>
<key>CFBundlePackageType</key><string>KEXT</string>
<key>CFBundleShortVersionString</key><string>$V</string>
<key>CFBundleVersion</key><string>$V</string>
<key>OSBundleCompatibleVersion</key><string>$V</string>
<key>OSBundleRequired</key><string>Root</string>
<key>IOKitPersonalities</key><dict><key>$N</key><dict>
<key>CFBundleIdentifier</key><string>$ID</string>
<key>IOClass</key><string>$N</string>
<key>IOProviderClass</key><string>IOACPIPlatformDevice</string>
<key>IONameMatch</key><string>USBC000</string>
<key>IOMatchCategory</key><string>$N</string>
</dict><key>TBPowerHold</key><dict>
<key>CFBundleIdentifier</key><string>$ID</string>
<key>IOClass</key><string>TBPowerHold</string>
<key>IOProviderClass</key><string>IOPCIDevice</string>
<key>IOPCIMatch</key><string>0x15bf8086</string>
<key>IOProbeScore</key><integer>100000</integer>
<key>IOMatchCategory</key><string>IODefaultMatchCategory</string>
</dict></dict>
<key>OSBundleLibraries</key><dict>
<key>com.apple.iokit.IOACPIFamily</key><string>1.0.0d1</string>
<key>com.apple.iokit.IOPCIFamily</key><string>1.0.0b1</string>
<key>com.apple.kpi.bsd</key><string>8.0.0</string>
<key>com.apple.kpi.iokit</key><string>8.0.0</string>
<key>com.apple.kpi.libkern</key><string>8.0.0</string>
<key>com.apple.kpi.mach</key><string>8.0.0</string>
<key>com.apple.kpi.unsupported</key><string>8.0.0</string>
</dict></dict></plist>
X
plutil -lint "$K/Info.plist"; file "$K/MacOS/$N"; nm -u "$K/MacOS/$N" | grep -v cxx_ | c++filt
