# ThinkPad T14 Gen 1 Intel: macOS Tahoe EFI

OpenCore EFI, tutorial and small fixes for a Lenovo ThinkPad T14 Gen 1 with macOS Tahoe **26.7.5 (25G450)**. System Integrity Protection and FileVault stay on.

> Tested on **one** laptop. Yours can differ. Make a backup first and use this at your own risk.
> Apple's licence only allows macOS on Apple computers. No macOS files are in this repository.

## Tested hardware

| Part | Model |
|---|---|
| Processor | Intel Core i5-10210U (Comet Lake), 16 GB memory |
| Graphics | Intel UHD |
| Wi-Fi and Bluetooth | Intel AX201 |
| Ethernet | Intel I219 |
| SSD | Samsung NVMe |
| Mac model used | MacBookPro16,2 |
| Bootloader | OpenCore 1.0.8 |

## What works

### The hard ones
These are usually hard to get working on a PC with macOS. Here they work:

| Feature | Status | Notes |
|---|---|---|
| **iMessage and iCloud** | ✅ Work | With your own serial numbers |
| **AirDrop** | ✅ Works | Send and receive, on the built-in **Intel** Wi-Fi card |
| **Continuity** | ✅ Works | With an iPhone. Instant Hotspot is not set up |
| **Spatial Audio** | ✅ Works | With AirPods Pro |
| **Live Text** | ✅ Works | With our own driver LiveTextFix |
| **Apple Music and hardware video together** | ✅ Works | Lossless too |
| **Internal microphone** | ✅ Works | With TGLDmic |
| **Fingerprint reader** | ✅ Works | With the free app [RidgeKey](https://github.com/labrouss/RidgeKey). It can miss a finger sometimes. [How to turn it on](TUTORIAL.md#fingerprint-reader) |
| **Thunderbolt port that saves battery** | ✅ Works | With our own driver TBPowerSwitch. The chip is off while the port is empty and wakes up when you plug something in. [Details](#thunderbolt-port) |
| **iPhone Mirroring** | ✅ Works | Over Wi-Fi with the app Mirrorcord, not Apple's own app |
| **System Integrity Protection and FileVault** | ✅ Work | Both stay fully on |

### Everything else

| Part | Status | Notes |
|---|---|---|
| Graphics | ✅ Works | Full acceleration with Metal, hardware video decoding |
| Built-in screen and brightness | ✅ Works | |
| Video output | ✅ Works | External monitors, also two at the same time |
| Docks | ✅ Work | Monitors, USB and Ethernet. Plugging in while macOS runs works too |
| Thunderbolt 3 port | ✅ Works | USB sticks appear by themselves within seconds. [Details](#thunderbolt-port) |
| Wi-Fi | ✅ Works | Wi-Fi 6, about 2 ms to the router |
| Bluetooth | ✅ Works | AirPods, headsets, no sound dropouts |
| Ethernet | ✅ Works | |
| Speakers | ✅ Work | |
| Camera | ✅ Works | |
| Keyboard and trackpad | ✅ Work | |
| USB ports | ✅ Work | |
| SD card reader | ✅ Works | Can be switched off, [see below](#switched-off-to-save-battery) |
| Sleep and wake | ✅ Works | Also by closing and opening the lid |
| Battery | ✅ Works | About 5.6 to 7.3 W in light use, about 10 W with full-screen video. Measured with the Thunderbolt port empty |

### Thunderbolt port
The Thunderbolt chip uses about 4 W even when nothing is plugged in. With **Thunderbolt BIOS Assist Mode: Enabled** the laptop keeps the chip off while the port is empty, but macOS then never notices when you plug something in. [TBPowerSwitch](src/TBPowerSwitch) fixes that: it notices the plug, wakes the chip up for macOS, and clears it away when you unplug.

| Tested | Result |
|---|---|
| USB stick in the ⚡ port | ✅ Appears by itself, also after unplugging and plugging in again |
| Battery with the port empty | ✅ About 7 W with the screen on, the same as without the driver |
| Sleep and wake with the port empty | ✅ Works |
| Dock | Worked in this BIOS mode before the driver existed. Not tested again with it yet |
| Sleep with something in the ⚡ port | Not tested yet |
| Devices that need real Thunderbolt, such as external graphics | Not tested. Set Assist Mode to **Disabled** for them. The driver then does nothing and the chip stays on |

### Switched off to save battery
This works, but we keep it off on our laptop because we do not need it. You can switch it on in the BIOS at any time (press F1 at startup):

| Part | To use it |
|---|---|
| SD card reader | Security > I/O Port Access > Memory Card Slot: **Enabled** |

### Known issue
Bluetooth restarted by itself once, 12 seconds after a wake. It came back on its own.

## Install it

**[Open the full tutorial](TUTORIAL.md)**. It covers Windows and Linux, from the empty USB stick to the finished laptop. You do not need a Mac.

Do not copy the `EFI` folder by itself. It is not complete until `scripts/prepare-efi.py` has added the missing drivers and your own serial numbers.

| Script | What it does |
|---|---|
| `prepare-efi.py` | Windows, Linux, macOS: completes the EFI and makes the USB stick |
| `finish-on-mac.sh` | After the installation: switches to the daily settings |
| `mac-settings.sh` | Sleep settings |
| `keep-internal-mic.sh` | Keeps Bluetooth headphones in full quality |
| `spatial.sh` | Spatial Audio for AirPods |

## Boot arguments

| Argument | What it does |
|---|---|
| `igfxonln=1 igfxonlnfbs=0` | Keeps the built-in screen online. Limited to that screen, otherwise the dock's monitors stayed black |
| `-igfxblr` | Brightness fix |
| `-wegnoegpu` | Ignores external graphics |
| `unfairgva=4` | With MusicGVA.kext: Apple Music plays and other apps keep hardware video |
| `itlwm_he=1` | Wi-Fi 6 |
| `itlawdlbtcoex=2` | Stopped sound dropouts while Wi-Fi was busy |
| `-itlwmnowpa3` | Fixed failing Wi-Fi connections to a FRITZ!Box |
| `-itlwmlidwake` | Wi-Fi after opening the lid |
| `-itlawdlondemand` | AirDrop part only runs when needed. Router answers went from 17 to 22 ms in bad moments to about 2 ms |
| `-btleadv -btleadvnodupfilter -btleadvclock` | Bluetooth advertising for AirDrop |
| `-ibtcompatbeta` | Lets the Intel Bluetooth plugin run on this macOS version |
| `-tgldmic` | Internal microphone |
| `keepsyms=1` | Readable crash reports |

## Own fixes in this repository

| Part | What it does | Switch off with |
|---|---|---|
| [LiveTextFix](src/LiveTextFix) | macOS 26.7.5 fails to compile Live Text on this graphics chip, again and again. 598 of 598 compiles work with it | `-ltfoff` |
| [SharedCacheWire patch](src/SharedCacheWire) | Limits [SharedCacheWire](https://github.com/trungkiengrxer/SharedCacheWire) to Apple's shared cache, because it could make Bluetooth crash in a loop | `-scwoff` |
| [TBPowerSwitch](src/TBPowerSwitch) | Makes the Thunderbolt port work while the BIOS keeps its chip off to save battery. Needs `SSDT-TBSWITCH.aml` and Thunderbolt BIOS Assist Mode **Enabled**. Only for this laptop model | `tbpsauto=0` |
| ForbiddenItlwm build | 0.8.0-alpha.2 plus [pull request 208](https://github.com/retropineaple/ForbiddenItlwm/pull/208). The official version ignores `-itlawdlondemand` until that is merged | remove the argument |

More: [what was tried and left out](docs/PROJECTS.md) and [credits, versions and licences](docs/CREDITS.md).
