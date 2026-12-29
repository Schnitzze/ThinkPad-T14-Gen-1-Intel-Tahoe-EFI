#!/bin/bash
# Keeps the internal microphone selected when a Bluetooth headset connects, so the headset keeps full sound quality.
# "keep-internal-mic.sh on" builds and starts the small helper for your user, "off" removes it. No sudo.
set -e
H="$(cd "$(dirname "$0")/.." && pwd)"; D="$HOME/Library/Application Support/KeepInternalMic"; P="$HOME/Library/LaunchAgents/local.keep-internal-mic.plist"
case "$1" in
on) mkdir -p "$D" "$HOME/Library/LaunchAgents"; xcrun swiftc -O "$H/src/KeepInternalMic/main.swift" -o "$D/keep-internal-mic"
    plutil -create xml1 "$P"; plutil -insert Label -string local.keep-internal-mic "$P"; plutil -insert ProgramArguments -array "$P"
    plutil -insert ProgramArguments.0 -string "$D/keep-internal-mic" "$P"; plutil -insert RunAtLoad -bool true "$P"; plutil -insert KeepAlive -bool true "$P"
    launchctl bootout "gui/$(id -u)" "$P" 2>/dev/null || true; launchctl bootstrap "gui/$(id -u)" "$P"; echo "MIC-HELPER-ON";;
off) launchctl bootout "gui/$(id -u)" "$P" 2>/dev/null || true; rm -f "$P" "$D/keep-internal-mic"; echo "MIC-HELPER-OFF";;
*) echo "use: keep-internal-mic.sh on | off";;
esac
