#!/bin/bash
# finish-on-mac.sh /Volumes/T14USB
# Run once on the freshly installed macOS. Builds the small patched SharedCacheWire (its author gives no permission to
# re-upload it, so it is built from the author's own source), adds it to the stick and switches the stick to the daily
# settings. Needs the Command Line Tools and internet. No sudo, and it only changes the stick.
set -euo pipefail
R="$(cd "$(dirname "$0")/.." && pwd)"; U="${1:-}"; O="$U/EFI/OC"; T="$(mktemp -d)"; trap 'rm -rf "$T"' EXIT
fail(){ echo "STOPPED: $1"; exit 1; }
[ -n "$U" ] && [ -f "$O/config.plist" ] || fail "use: finish-on-mac.sh /Volumes/NAME-OF-YOUR-STICK"
xcrun --find clang >/dev/null 2>&1 || fail "please run: xcode-select --install"
get(){ # folder url sha256
  echo "Downloading $1"; curl -fsSL --retry 2 -m 180 -o "$T/$1.tgz" "$2" || fail "download of $1 failed"
  [ "$(shasum -a 256 "$T/$1.tgz" | cut -d' ' -f1)" = "$3" ] || fail "$1 is not the file this guide was tested with"
  mkdir "$T/$1"; tar xzf "$T/$1.tgz" -C "$T/$1" --strip-components 1
}
C=https://codeload.github.com
get scw $C/trungkiengrxer/SharedCacheWire/tar.gz/refs/tags/v0.1.1 ba4f9a7064ad4c660ebb79d314229080408bdb331c54b84e091c012c5a8b116b
get lilu $C/acidanthera/Lilu/tar.gz/0249c3a 4e4f10bc0c6f5e75df70c47ad6966f984b9243d620353fd1d868b707ef912381
get sdk $C/acidanthera/MacKernelSDK/tar.gz/3f750085caa17ec3a7880f11c11bf4f48cd6a164 8931e622b6d16a7052cb2c2dabe16be06963a34b747f19e6cda2bbe8bc7e2557
S="$T/scw/SharedCacheWire/kern_start.cpp"; patch -s "$S" "$R/src/SharedCacheWire/shared-cache-only.patch" || fail "the patch does not fit"
bash "$R/scripts/build-kext.sh" SharedCacheWire 0.1.2 com.trungkien.SharedCacheWire "$S" "$T/lilu/Lilu" "$T/sdk" "$T/out" 2>"$T/log" || { cat "$T/log"; fail "SharedCacheWire did not build"; }
rm -rf "$O/Kexts/SharedCacheWire.kext"; cp -RX "$T/out/SharedCacheWire.kext" "$O/Kexts/"
if [ -f "$O/config-daily.plist" ]; then mv "$O/config.plist" "$O/config-first-boot.plist"; mv "$O/config-daily.plist" "$O/config.plist"; fi
cmp "$T/out/SharedCacheWire.kext/Contents/MacOS/SharedCacheWire" "$O/Kexts/SharedCacheWire.kext/Contents/MacOS/SharedCacheWire" || fail "the copy is damaged"
echo "STICK-READY. Restart from the stick to test the daily settings."
