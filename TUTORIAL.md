# Full tutorial: macOS Tahoe on a ThinkPad T14 Gen 1 (Intel)

You can prepare everything on **Windows** or **Linux**. You do not need a Mac.

> **This erases the whole laptop**, including Windows or Linux and all files on it. Back up first. Installing next to another system is not covered.

**What is tested:** the finished setup runs every day on one T14 Gen 1. The scripts were tested on macOS with a virtual USB stick. The Windows and Linux steps have not been run on a real Windows or Linux computer yet. If something fails there, please open an issue.

## Contents
1. [What you need](#1-what-you-need)
2. [Format the USB stick](#2-format-the-usb-stick): [Windows](#windows) or [Linux](#linux)
3. [Put everything on the stick](#3-put-everything-on-the-stick): [Windows](#windows-1) or [Linux](#linux-1)
4. [BIOS settings](#4-bios-settings)
5. [Install macOS](#5-install-macos)
6. [Switch to the daily settings](#6-switch-to-the-daily-settings)
7. [Start without the stick](#7-start-without-the-stick)
8. [Finish the setup](#8-finish-the-setup)
9. [macOS updates](#9-macos-updates)
10. [If something goes wrong](#10-if-something-goes-wrong)

## 1. What you need
- A ThinkPad T14 Gen 1 with an **Intel** processor. The AMD version does not work with this EFI.
- An empty USB stick with 4 GB or more. **It will be erased.**
- An **Ethernet cable** to your router. The installer downloads macOS from Apple, and Wi-Fi may not work yet at that point.
- A Windows or Linux computer for steps 2 and 3. It can be the T14 itself.
- A phone or second computer to read this tutorial during the installation.

## 2. Format the USB stick

### Windows
1. Download [Rufus](https://rufus.ie) and start it.
2. **Device:** choose your USB stick. Check the size, so you do not erase the wrong drive.
3. **Boot selection:** Non bootable.
4. **File system:** FAT32. On sticks bigger than 32 GB it is called **Large FAT32**.
5. **Volume label:** `T14USB`
6. Click **Start** and confirm.
7. Open File Explorer and remember the letter of the stick, for example `E:`.

### Linux
1. Plug in the stick and find its name. Look at the size, for example `sdb`:

```bash
lsblk -o NAME,SIZE,MODEL,TRAN,MOUNTPOINTS
```

2. In the next commands, replace `sdX` with that name. **The wrong name erases the wrong disk.** If the stick is mounted, unmount it first in your file manager.

```bash
sudo parted -s /dev/sdX mklabel gpt mkpart T14USB fat32 1MiB 100%
```

```bash
sudo mkfs.vfat -F 32 -n T14USB /dev/sdX1
```

```bash
udisksctl mount -b /dev/sdX1
```

3. The last command shows where the stick is, for example `/media/you/T14USB` or `/run/media/you/T14USB`. Remember it.

If `parted` or `mkfs.vfat` is missing, install the packages `parted` and `dosfstools`.

## 3. Put everything on the stick

One script does the work. It downloads the missing drivers from their authors, makes **your own** serial numbers, copies the EFI and downloads Apple's macOS installer. It checks its downloads and never formats a disk.

### Windows
1. Install [Python](https://www.python.org/downloads/windows/).
2. On the [project page](https://github.com/Schnitzze/ThinkPad-T14-Gen-1-Intel-Tahoe-EFI), click **Code > Download ZIP**. Right-click the ZIP > **Extract All**.
3. Open the extracted folder until you see `EFI` and `scripts`. Click the address bar, type `cmd` and press Enter.
4. Run this with the letter of **your** stick:

```bat
py scripts\prepare-efi.py --usb E:
```

5. Wait for `USB-READY`. Then eject the stick safely.

### Linux
1. Install `git` and `python3` if they are missing.
2. Download the project:

```bash
git clone https://github.com/Schnitzze/ThinkPad-T14-Gen-1-Intel-Tahoe-EFI.git
```

```bash
cd ThinkPad-T14-Gen-1-Intel-Tahoe-EFI
```

3. Run this with the place of **your** stick:

```bash
python3 scripts/prepare-efi.py --usb /media/you/T14USB
```

4. Wait for `USB-READY`. Then eject it:

```bash
udisksctl unmount -b /dev/sdX1
```

### After this step
- The folder and the stick now contain your personal serial numbers. **Never upload them or give them to anyone.**
- Before you use iMessage or FaceTime, enter the serial number at [checkcoverage.apple.com](https://checkcoverage.apple.com). It should **not** belong to a real Mac. If it does, start again with a freshly downloaded folder.

The stick should look like this:

```text
T14USB
├── EFI
│   ├── BOOT
│   └── OC
└── com.apple.recovery.boot
    ├── BaseSystem.chunklist
    └── BaseSystem.dmg
```

## 4. BIOS settings
Turn the T14 on and press **F1**. Names can differ a little between BIOS versions.

| Setting | Value |
|---|---|
| Security > Secure Boot | **Off** |
| Startup > UEFI/Legacy Boot | **UEFI Only** |
| Config > Thunderbolt > Thunderbolt BIOS Assist Mode | **Enabled**. Saves about 4 W of battery, and the port still works with our driver TBPowerSwitch |
| Security > I/O Port Access > Memory Card Slot | **Enabled** to use the SD card reader |
| Security > I/O Port Access > Fingerprint Reader | **Enabled** to use the fingerprint reader |

Press **F10** to save.

## 5. Install macOS
1. Connect the Ethernet cable and the charger. Plug in the stick.
2. Turn the T14 on, press **F12** and choose the USB stick.
3. The OpenCore menu appears. Choose the installer from the stick (its name contains `T14USB` or `dmg`). **If you do not see it, press the space bar.**
4. Wait for the macOS screen. The first start can take several minutes.
5. Open **Disk Utility**. Choose **View > Show All Devices** and select the internal SSD at the very top level.
6. Click **Erase**: name `Macintosh HD`, format **APFS**, scheme **GUID Partition Map**. **This deletes everything on the SSD.** Then close Disk Utility.
7. Choose **Reinstall macOS** and follow the steps. It downloads many gigabytes.
8. The laptop restarts several times. Each time, press **F12** and choose the stick again. In the menu choose **macOS Installer**, and later **Macintosh HD**.
9. Set up macOS. You can skip the Apple Account for now.
10. Open **Apple menu > About This Mac**. This setup is tested on **26.7.5**. If you have an older version, install 26.7.5 in System Settings > General > Software Update. Keep starting from the stick.

## 6. Switch to the daily settings
The stick started with careful settings. AirDrop advertising and one crash fix are still off. Now you turn on everything, first only on the stick.

1. Open **Terminal** on the T14 and install Apple's tools. Wait until the installation is finished:

```bash
xcode-select --install
```

2. Download the project on the T14:

```bash
git clone https://github.com/Schnitzze/ThinkPad-T14-Gen-1-Intel-Tahoe-EFI.git
```

```bash
cd ThinkPad-T14-Gen-1-Intel-Tahoe-EFI
```

3. With the stick plugged in, run:

```bash
./scripts/finish-on-mac.sh /Volumes/T14USB
```

4. Wait for `STICK-READY`. Restart, press **F12** and start from the stick again.
5. Check Wi-Fi, sound, Bluetooth and sleep.

## 7. Start without the stick
Do this only when everything works from the stick.

1. Find the EFI partition of the **internal** SSD. It is usually `disk0s1`:

```bash
diskutil list internal
```

2. Open it (use your name if it is not `disk0s1`):

```bash
sudo diskutil mount disk0s1
```

3. If this SSD already has an OpenCore EFI, make a copy of it first. Then copy the new one:

```bash
cp -RX /Volumes/T14USB/EFI /Volumes/EFI/
```

4. Check the copy. No output means that it is correct:

```bash
diff -r /Volumes/T14USB/EFI/OC /Volumes/EFI/EFI/OC
```

5. Eject the stick and restart without it.

**Keep the stick.** It starts your laptop if the SSD's EFI ever breaks.

## 8. Finish the setup
Run these commands in the project folder on the T14.

**Sleep settings:**

```bash
./scripts/mac-settings.sh
```

**Internal microphone:** download and install `TGLDmic-0.5.0.pkg` from [labrouss/TGLDmic](https://github.com/labrouss/TGLDmic/releases/tag/v0.5.0). The matching driver is already in this EFI.

**Better sound with Bluetooth headphones:** keeps the internal microphone selected, so the headphones stay in full quality. `off` removes it.

```bash
./scripts/keep-internal-mic.sh on
```

**Spatial Audio for AirPods:** `off` removes it.

```bash
./scripts/spatial.sh on
```

Restart. You are done.

### Fingerprint reader
Optional. The reader needs the free app **RidgeKey**:

1. Check that the fingerprint reader is **Enabled** in the BIOS (step 4).
2. Install RidgeKey from [labrouss/RidgeKey](https://github.com/labrouss/RidgeKey) and follow its guide.
3. Open RidgeKey > **Fingerprints** > **Enroll** and add your finger.
4. If the lock screen stays locked, allow **RidgeKey Agent** in System Settings > Privacy & Security > Accessibility.

RidgeKey can store your Mac password to unlock the lock screen. Read its security notes first. If it does not see your finger, type your password as usual.

## 9. macOS updates
Several fixes depend on the macOS version. Turn automatic updates off: System Settings > General > Software Update > (i) > **Install macOS updates: off**.

Before you install an update:
1. Check that [ForbiddenItlwm](https://github.com/retropineaple/ForbiddenItlwm/releases) supports the new version.
2. On the stick, in `EFI/OC`, rename `config.plist` to `config-daily.plist` and `config-first-boot.plist` to `config.plist`.
3. Start from the stick, install the update and check that macOS works.
4. Rename the files back, test the daily settings from the stick, and only then use the SSD again.

## 10. If something goes wrong

| Problem | What to do |
|---|---|
| The stick is not in the F12 menu | Check Secure Boot (off) and UEFI Only. Make the stick again |
| No installer in the OpenCore menu | Press the space bar. Check that `com.apple.recovery.boot` is on the stick |
| The installer has no internet | Use the Ethernet cable |
| The script says the stick is not empty | Format it again (step 2) |
| macOS does not start after step 6 | On the stick, go back to the first-boot file as in step 9, point 2 |
| macOS does not start from the SSD | Start from the stick and copy a working EFI to the SSD |
| Bluetooth keeps crashing | Add `-scwoff` to `boot-args` |
| Wi-Fi does not work | Use the official ForbiddenItlwm build and remove `-itlawdlondemand` from `boot-args` |
| Wi-Fi is slow right after AirDrop | One AirDrop connection can stay open for about 5 minutes. It ends by itself |
| Something in the ⚡ port is missing | Unplug it, wait 10 seconds and plug it in again. If it stays missing, set Thunderbolt BIOS Assist Mode to **Disabled**. This uses about 4 W more |
| You want to see what the ⚡ port is doing | Run `sysctl -n debug.tbps_state debug.tbps_log` in Terminal |
| The SD card does not show up | Set Memory Card Slot to **Enabled** in the BIOS |

General help: [Dortania's OpenCore guide](https://dortania.github.io/OpenCore-Install-Guide/).
