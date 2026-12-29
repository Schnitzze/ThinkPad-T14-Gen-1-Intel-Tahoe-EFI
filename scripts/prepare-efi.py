#!/usr/bin/env python3
"""Prepares this EFI on Windows, Linux or macOS. Needs Python 3.8 or newer and internet, nothing else.

  prepare-efi.py               downloads the parts this repository may not re-upload and makes your own serial numbers
  prepare-efi.py --usb PLACE   does that too, then puts the EFI and Apple's macOS installer on an EMPTY FAT32 USB stick
                               PLACE is E: on Windows, /media/you/T14USB on Linux or /Volumes/T14USB on a Mac

Every download comes from its own author and is checked against a fixed SHA-256. This script never formats a disk."""
import argparse, hashlib, os, plistlib, platform, re, secrets, shutil, subprocess, sys, tarfile, urllib.request, uuid, zipfile, base64
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
OC, CACHE = ROOT / 'EFI/OC', ROOT / 'downloads'
GH = 'https://github.com/'
KEXTS = {
    'CASyncFix': ('trungkiengrxer/CASyncFix/releases/download/v0.9.1/CASyncFix-0.9.1-RELEASE.zip', 'e790aa24c459fa7310669714ff4dd89fbe1132267ba97c5c5b5a2a7623414856'),
    'USBToolBox': ('USBToolBox/kext/releases/download/1.2.0/USBToolBox-1.2.0-RELEASE.zip', 'c315a3a5acfd496dd97d0d19b4fbd1d487103d2fd541c5651583d4c9cebcfe07'),
    'SimpleHDA': ('laobamac/SimpleHDA/releases/download/v1.0.4-alpha/SimpleHDA-Tahoe-v1.0.4-RELEASE-alpha-0748ca7.zip', '0150baa88070aca224d81fb1b11932d2c2d5729d68bbf9d06bb0c3bb6b49f038'),
    'ECEnabler': ('averycblack/ECEnabler/releases/download/1.0.6/ECEnabler-1.0.6-RELEASE.zip', 'e21149519856308c6c4c06e0917aef9e3423ff3e23b6ea77989099f4f2cf0f0a'),
}
OPENCORE = ('acidanthera/OpenCorePkg/releases/download/1.0.8/OpenCore-1.0.8-RELEASE.zip', '2011e8b7216ecb2645d97ea710df965947edd406846e92050b9bc4190be6d27b')
PICTURES = ('https://codeload.github.com/acidanthera/OcBinaryData/tar.gz/c97da35bc2e0f3905c70a99c9e0ff22435cbf0a7', '868ae18a3700808c1c48507c598baf9256d71e948b9e59802d0b9e7361f96f53')
CONFIGS = ('config.plist', 'config-first-boot.plist')

def stop(text): sys.exit('STOPPED: ' + text)

def fetch(url, sha):
    CACHE.mkdir(exist_ok=True); f = CACHE / (sha[:12] + '-' + url.rsplit('/', 1)[1])
    good = lambda: hashlib.sha256(f.read_bytes()).hexdigest() == sha
    if not (f.exists() and good()):
        print('Downloading', url)
        try:
            with urllib.request.urlopen(url, timeout=60) as r: f.write_bytes(r.read())
        except OSError as e: stop(f'download failed: {e}')
        if not good(): f.unlink(); stop('this file is not the one this guide was tested with: ' + url)
    return f

def extract(names, read, wanted, target):
    """Writes the files below the folder `wanted` to `target`."""
    if target.exists(): shutil.rmtree(target)
    count = 0
    for n in names:
        parts = n.replace('\\', '/').split('/')
        if '__MACOSX' in parts or '..' in parts or parts[-1] in ('', '.DS_Store') or parts[-1].startswith('._'): continue
        for i in range(len(parts)):
            if parts[i:i + len(wanted)] == wanted and len(parts) > i + len(wanted):
                out = target.joinpath(*parts[i + len(wanted):]); out.parent.mkdir(parents=True, exist_ok=True); out.write_bytes(read(n)); count += 1; break
    if not count: stop('/'.join(wanted) + ' not found in the download')

def downloads():
    for name, (path, sha) in KEXTS.items():
        with zipfile.ZipFile(fetch(GH + path, sha)) as z:
            extract(z.namelist(), z.read, [name + '.kext'], OC / 'Kexts' / (name + '.kext'))
    with tarfile.open(fetch(*PICTURES)) as t:
        files = [m.name for m in t.getmembers() if m.isfile()]; read = lambda n: t.extractfile(n).read()
        for part in ('Font', 'Label', 'Image/Acidanthera/GoldenGate'): extract(files, read, ['Resources'] + part.split('/'), OC / 'Resources' / part)
    with zipfile.ZipFile(fetch(GH + OPENCORE[0], OPENCORE[1])) as z:
        for part in ('macserial', 'macrecovery'): extract(z.namelist(), z.read, ['Utilities', part], CACHE / part)

def generic(name): return plistlib.loads((OC / name).read_bytes())['PlatformInfo']['Generic']

def serials():
    if not generic('config.plist')['SystemSerialNumber'].startswith('W0000'):
        if generic('config.plist') != generic('config-first-boot.plist'): stop('the two config files have different serial numbers')
        print('Your own serial numbers are already set, kept.'); return
    tool = CACHE / 'macserial' / {'Windows': 'macserial.exe', 'Linux': 'macserial.linux', 'Darwin': 'macserial'}[platform.system()]
    tool.chmod(0o755)
    line = subprocess.run([str(tool), '-m', 'MacBookPro16,2', '-n', '1'], capture_output=True, text=True, check=True).stdout
    m = re.search(r'\b([A-Z0-9]{12}) \| ([A-Z0-9]{17})\b', line) or stop('macserial gave no serial number')
    uid, rom = str(uuid.uuid4()).upper(), secrets.token_bytes(6)
    for n in CONFIGS:
        s = (OC / n).read_text(encoding='utf-8')
        for key, kind, value in (('SystemSerialNumber', 'string', m[1]), ('MLB', 'string', m[2]), ('SystemUUID', 'string', uid), ('ROM', 'data', base64.b64encode(rom).decode())):
            s, c = re.subn(rf'(<key>{key}</key>\s*<{kind}>)[^<]*', lambda x: x[1] + value, s)
            if c != 1: stop(f'{key} not found in {n}')
        with open(OC / n, 'w', encoding='utf-8', newline='\n') as f: f.write(s)
        g = generic(n)
        if (g['SystemSerialNumber'], g['MLB'], g['SystemUUID'], g['ROM']) != (m[1], m[2], uid, rom): stop('the serial numbers were not saved correctly')
    print('Your own serial numbers are set. From now on, never upload this folder.')

def check():
    missing = []
    for n in CONFIGS:
        c = plistlib.loads((OC / n).read_bytes())
        want = [f"Kexts/{k['BundlePath']}/{p}" for k in c['Kernel']['Add'] if k['Enabled'] for p in (k['ExecutablePath'], k['PlistPath']) if p]
        want += ['ACPI/' + a['Path'] for a in c['ACPI']['Add'] if a['Enabled']] + ['Drivers/' + d['Path'] for d in c['UEFI']['Drivers'] if d['Enabled']]
        missing += [w for w in want if not (OC / w).is_file() and not w.startswith('Kexts/SharedCacheWire.kext/')]
    if missing: stop('missing: ' + ', '.join(sorted(set(missing))))

def usb(place):
    d = Path(place + '\\' if re.fullmatch('[A-Za-z]:', place) else place).resolve()
    if not d.is_dir(): stop(f'{d} does not exist')
    if d == Path.home() or not os.path.ismount(d) or d == Path(d.anchor) and (os.name != 'nt' or d.drive.upper() == os.environ.get('SystemDrive', 'C:').upper()):
        stop(f'{d} is not the main folder of a USB stick')
    if (d / 'EFI').exists() or (d / 'com.apple.recovery.boot').exists(): stop('the stick is not empty, format it first')
    if shutil.disk_usage(d).free < 2 * 1024 ** 3: stop('the stick needs at least 2 GB of free space')
    print("Downloading Apple's macOS installer to the stick, about 1 GB. This can take a while.")
    r = subprocess.run([sys.executable, str(CACHE / 'macrecovery/macrecovery.py'), '-b', 'Mac-CFF7D910A743CAAF', '-m', '0' * 17, '-os', 'latest', '-o', str(d / 'com.apple.recovery.boot'), 'download'], cwd=CACHE / 'macrecovery')
    if r.returncode or not list((d / 'com.apple.recovery.boot').glob('*.dmg')): stop('the macOS download failed, format the stick and try again')
    shutil.copytree(ROOT / 'EFI', d / 'EFI', copy_function=shutil.copyfile, ignore=shutil.ignore_patterns('._*', '.DS_Store'))
    o = d / 'EFI/OC'; (o / 'config.plist').rename(o / 'config-daily.plist'); (o / 'config-first-boot.plist').rename(o / 'config.plist')
    for f in (ROOT / 'EFI').rglob('*'):
        if f.is_file() and f.name not in CONFIGS and not f.name.startswith(('._', '.DS_Store')):
            if (d / f.relative_to(ROOT)).read_bytes() != f.read_bytes(): stop(f'{f.name} was not copied correctly')
    print('USB-READY. Eject the stick safely before you pull it out.')

a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
a.add_argument('--usb', metavar='PLACE'); args = a.parse_args()
downloads(); serials(); check(); print('EFI-READY')
if args.usb: usb(args.usb)
