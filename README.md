# T14 Gen 1 Intel Hackintosh (macOS Tahoe)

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

| Works | Notes |
|---|---|
| Graphics acceleration, brightness | Hardware video decoding, Apple Music plays |
| Wi-Fi | About 2 ms to the router |
| AirDrop | Both directions, tested with an iPhone |
| Bluetooth sound | AirPods Pro with Spatial Audio, other headsets |
| Internal microphone, speakers | |
| Sleep and wake | |
| Live Text | Needs the included LiveTextFix |
| Dock with two monitors | |
| Battery | About 5.6 to 7.3 W in light use (one-minute measurement), about 10 W with full-screen video |

**Does not work or is off**
- Fingerprint reader: no driver.
- Thunderbolt devices: the Thunderbolt chip is switched off to save about 4 W.
- SD card reader: switched off in the BIOS here, not tested.

**Seen once:** Bluetooth restarted by itself 12 seconds after a wake and recovered on its own.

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
| ForbiddenItlwm build | 0.8.0-alpha.2 plus [pull request 208](https://github.com/retropineaple/ForbiddenItlwm/pull/208). The official version ignores `-itlawdlondemand` until that is merged | remove the argument |

More: [what was tried and left out](docs/PROJECTS.md) and [credits, versions and licences](docs/CREDITS.md).
