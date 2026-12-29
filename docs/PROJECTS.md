# What was tried and left out

All results are from one ThinkPad T14 Gen 1 in December 2026.

| Idea | Result |
|---|---|
| Wider timer coalescing | No reliable gain in six test pairs |
| SSD power saving with `pci-aspm-default` | Kernel panic after wake. Do not use it here |
| CPUFriend with a power-saving profile | Slows the laptop down |
| `igfxfw=2` | Not needed, graphics already reach about 91% of their peak |
| Instant Hotspot flags `-btleadvlocalkeys -btleadvirklist` | Others report AirPods disconnects and Bluetooth crashes with AX201 |
| IntelBTIdle, BTIdle | Little gain expected with Bluetooth on, not tested |
| IntelBluetoothFirmware forks | Version 2.4.0 works, not tested |
| IntelBTUnified, Eric-BlueToolFixup | Would replace a working setup, not tested |
| continuity-camera-caps | Needs a macOS security protection relaxed |
| VP8MetalDecoder | Not widely tested, not needed |
| S0ixStandby and similar | Normal sleep works on this laptop |
