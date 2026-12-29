#!/bin/bash
# "spatial.sh on" lets macOS offer Spatial Audio for AirPods on this Intel laptop: one flag that bluetoothd reads at start-up.
# "spatial.sh off" removes the file again. Both take effect after a restart. sudo: that one settings file only.
D=/Library/Preferences/FeatureFlags/Domain; F=$D/BluetoothFeatures.plist; T="$(mktemp)"
plutil -create xml1 "$T" && plutil -insert ForceSpatialAudioMacOSSupport -dictionary "$T" && plutil -insert ForceSpatialAudioMacOSSupport.Enabled -bool true "$T" && plutil -lint -s "$T" || { echo "STOPPED: could not make the file"; exit 1; }
case "$1" in
on) [ ! -e "$F" ] || { echo "STOPPED: $F already exists, nothing changed"; exit 1; }
    sudo mkdir -p "$D" && sudo install -o root -g wheel -m 644 "$T" "$F" && cmp "$T" "$F" && echo "SPATIAL-ON, restart to use it";;
off) cmp -s "$T" "$F" || { echo "STOPPED: the file is missing or not the one I made"; exit 1; }
    sudo rm "$F" && echo "SPATIAL-OFF, restart to finish";;
*) echo "use: spatial.sh on | off"; plutil -p "$T";;
esac
rm -f "$T"
