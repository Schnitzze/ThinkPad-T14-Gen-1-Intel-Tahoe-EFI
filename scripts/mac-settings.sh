#!/bin/bash
# The sleep settings used on the tested laptop. Full speed stays on (no Low Power Mode). Asks for your password.
set -e
sudo pmset -a hibernatemode 0 standby 0
sudo pmset -b lowpowermode 0 powernap 0 proximitywake 0 tcpkeepalive 0 displaysleep 2 sleep 1
sudo pmset -c lowpowermode 0 displaysleep 10 sleep 1
pmset -g custom
echo "SETTINGS-OK"
