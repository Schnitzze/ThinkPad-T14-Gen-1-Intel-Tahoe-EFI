// TBPowerSwitch: makes the Thunderbolt port of the ThinkPad T14 Gen 1 usable in macOS while the BIOS keeps its chip off.
//
// With "Thunderbolt BIOS Assist Mode" enabled the firmware powers the chip only while something is plugged in, which saves
// several watts, but macOS never looks for the chip. This driver learns about plugging from the USB-C controller (UCSI, ACPI
// device USBC000), opens the port's address windows, tells the chip that the system is up and lets macOS scan the port.
// After unplugging it removes the chip's devices again. With Assist Mode disabled it does nothing.
//
// boot-arg tbpsauto=0      start without the automatic part
// boot-arg tbpscon=N       USB-C connector of the Thunderbolt port (default 1, 0 = any)
// sysctl debug.tbps_auto   the same switch at runtime
// sysctl debug.tbps_cmd    1 = remove the chip's devices, 2 = look for the chip, 3 = read USB-C state, 4 = show the port's registers
// sysctl debug.tbps_state / debug.tbps_log   read only
#include <IOKit/IOService.h>
#include <IOKit/IOLib.h>
#include <IOKit/IOMessage.h>
#include <IOKit/IOPlatformExpert.h>
#include <IOKit/pwr_mgt/RootDomain.h>
#include <IOKit/acpi/IOACPIPlatformDevice.h>
#include <IOKit/pci/IOPCIDevice.h>
#include <IOKit/pci/IOPCIBridge.h>
#include <sys/sysctl.h>
#include <kern/thread.h>
#include <pexpert/pexpert.h>
#include <stdarg.h>

#ifndef TBPS_TEST
#define TBPS_TEST 0
#endif
#if TBPS_TEST
#define TBPS_RW (CTLFLAG_RW | CTLFLAG_ANYBODY)   // test build: no password needed
#else
#define TBPS_RW CTLFLAG_RW
#endif

static int sAuto = 1, sCmd = 0, sCon = 1;
static char sLog[8192], sState[256];
static IOLock *sLogLock;
class TBPowerSwitch;
static TBPowerSwitch *sSelf;

static void note(const char *f, ...) __attribute__((format(printf, 1, 2)));
static void note(const char *f, ...) {
    char b[200]; va_list a; va_start(a, f); vsnprintf(b, sizeof(b), f, a); va_end(a);
    IOLog("TBPowerSwitch: %s\n", b);
    if (!sLogLock) return;
    clock_sec_t s; clock_usec_t u; clock_get_system_microtime(&s, &u);
    char l[232]; snprintf(l, sizeof(l), "%lu.%03u %s\n", (unsigned long)s, (unsigned)(u / 1000), b);
    size_t n = strlen(l);
    IOLockLock(sLogLock);
    size_t have = strlen(sLog);
    if (have + n + 1 > sizeof(sLog)) {   // drop the older half
        size_t cut = have / 2; while (cut < have && sLog[cut] != '\n') cut++;
        if (cut < have) cut++;
        memmove(sLog, sLog + cut, have - cut + 1);
        have -= cut;
    }
    memcpy(sLog + have, l, n + 1);
    IOLockUnlock(sLogLock);
}

// In Assist Mode the chip can disappear at any time, and Apple's Thunderbolt connection manager crashes the system when its
// controller is removed. So this sits on the controller there; USB devices and monitors do not need Apple's driver.
static bool assistMode(IOService *p) {
    for (; p; p = p->getProvider()) {
        auto d = OSDynamicCast(IOPCIDevice, p);
        if (!d || strcmp(d->getName(), "RP05")) continue;
        auto a = OSDynamicCast(IOACPIPlatformDevice, d->getProperty("acpi-device"));
        return a && a->validateObject("TBOS") == kIOReturnSuccess && a->validateObject("PON") != kIOReturnSuccess;
    }
    return false;
}

class TBPowerHold : public IOService {
    OSDeclareDefaultStructors(TBPowerHold)
public:
    IOService *probe(IOService *p, SInt32 *score) override { return assistMode(p) ? IOService::probe(p, score) : nullptr; }
};
OSDefineMetaClassAndStructors(TBPowerHold, IOService)

// Power states of the switch itself: state 1 needs the root port awake. Without any device below it macOS would put
// the port to sleep, and a sleeping port answers with old values and cannot be scanned.
static IOPMPowerState sStates[2] = {
    { 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { 1, kIOPMDeviceUsable, kIOPMPowerOn, kIOPMPowerOn, 0, 0, 0, 0, 0, 0, 0, 0 }
};

class TBPowerSwitch : public IOService {
    OSDeclareDefaultStructors(TBPowerSwitch)
    IOACPIPlatformDevice *ucsi = nullptr, *acpiPort = nullptr;
    IOPCIDevice *port = nullptr;
    IOMemoryMap *map = nullptr;
    volatile UInt8 *mb = nullptr;
    IONotifier *pmNote = nullptr;
    IOLock *lock = nullptr;
    bool quit = false, done = true, asleep = false, busy = false, woke = false, ready = false;
    bool plugEvent = false, joined = false;
    bool assist = false;      // BIOS Assist Mode: the firmware powers the chip, we only look for it and clear it away
    bool pendingChange = false;
    int request = 0, connected = -1, tries = 0, connectors = 0;

    bool findPort();
    bool wakePort();
    IOPCIDevice *chip();
    UInt16 link() { return port->configRead16(0x52); }     // PCIe capability is at 0x40
    bool command(UInt64 c, UInt8 *in, UInt32 *cciOut);
    void ack(UInt32 cci);
    bool setupUCSI();
    bool changed();
    int readConnectors(bool say);
    bool removeChip();
    bool lookForChip(int waitMs);
    void regs(const char *w);
    UInt32 behind();
    bool openWindow();
    bool answers(int waitMs);
    void show();
    void run();
    static void entry(void *p, wait_result_t) { static_cast<TBPowerSwitch *>(p)->run(); }
    static IOReturn pmHandler(void *t, void *, UInt32 type, IOService *, void *arg, vm_size_t);
public:
    bool start(IOService *p) override;
    void stop(IOService *p) override;
    void free() override;
    IOReturn message(UInt32 type, IOService *p, void *arg) override;
    IOReturn setPowerState(unsigned long, IOService *) override { return kIOPMAckImplied; }
    void ask(int c) { IOLockLock(lock); request = c; IOLockWakeup(lock, this, false); IOLockUnlock(lock); }
};
OSDefineMetaClassAndStructors(TBPowerSwitch, IOService)

static int cmdHandler SYSCTL_HANDLER_ARGS {
    int v = sCmd, e = sysctl_handle_int(oidp, &v, 0, req);
    if (e || !req->newptr) return e;
    if (v < 1 || v > 4 || !sSelf) return EINVAL;
    sCmd = v; sSelf->ask(v);
    return 0;
}
SYSCTL_PROC(_debug, OID_AUTO, tbps_cmd, CTLTYPE_INT | TBPS_RW | CTLFLAG_LOCKED, nullptr, 0, cmdHandler, "I", "");
SYSCTL_INT(_debug, OID_AUTO, tbps_auto, TBPS_RW | CTLFLAG_LOCKED, &sAuto, 0, "");
SYSCTL_INT(_debug, OID_AUTO, tbps_con, TBPS_RW | CTLFLAG_LOCKED, &sCon, 0, "");
SYSCTL_STRING(_debug, OID_AUTO, tbps_state, CTLFLAG_RD | CTLFLAG_LOCKED, sState, sizeof(sState), "");
SYSCTL_STRING(_debug, OID_AUTO, tbps_log, CTLFLAG_RD | CTLFLAG_LOCKED, sLog, sizeof(sLog), "");

bool TBPowerSwitch::start(IOService *p) {
    if (!IOService::start(p)) return false;
    ucsi = OSDynamicCast(IOACPIPlatformDevice, p);
    lock = IOLockAlloc();
    if (!sLogLock) sLogLock = IOLockAlloc();
    if (!ucsi || !lock || !sLogLock || sSelf) return false;
    map = ucsi->mapDeviceMemoryWithIndex(0);
    if (!map || map->getLength() < 0x30) { note("no USB-C mailbox"); return false; }
    mb = reinterpret_cast<volatile UInt8 *>(map->getVirtualAddress());
    PE_parse_boot_argn("tbpsauto", &sAuto, sizeof(sAuto));
    PE_parse_boot_argn("tbpscon", &sCon, sizeof(sCon));
    sSelf = this;
    done = false;
    thread_t t;
    if (kernel_thread_start(entry, this, &t) != KERN_SUCCESS) { done = true; sSelf = nullptr; return false; }
    thread_deallocate(t);
    pmNote = registerSleepWakeInterest(pmHandler, this);
    sysctl_register_oid(&sysctl__debug_tbps_cmd); sysctl_register_oid(&sysctl__debug_tbps_auto);
    sysctl_register_oid(&sysctl__debug_tbps_con); sysctl_register_oid(&sysctl__debug_tbps_state);
    sysctl_register_oid(&sysctl__debug_tbps_log);
    registerService();
    return true;
}

void TBPowerSwitch::stop(IOService *p) {
    if (sSelf == this) {
        sysctl_unregister_oid(&sysctl__debug_tbps_cmd); sysctl_unregister_oid(&sysctl__debug_tbps_auto);
        sysctl_unregister_oid(&sysctl__debug_tbps_con); sysctl_unregister_oid(&sysctl__debug_tbps_state);
        sysctl_unregister_oid(&sysctl__debug_tbps_log);
        sSelf = nullptr;
    }
    if (joined) { PMstop(); joined = false; }
    if (pmNote) { pmNote->remove(); pmNote = nullptr; }
    if (lock) {
        IOLockLock(lock); quit = true; IOLockWakeup(lock, this, false);
        while (!done) IOLockSleep(lock, &done, THREAD_UNINT);
        IOLockUnlock(lock);
    }
    IOService::stop(p);
}

void TBPowerSwitch::free() {
    OSSafeReleaseNULL(map); OSSafeReleaseNULL(port); OSSafeReleaseNULL(acpiPort);
    if (lock) IOLockFree(lock);
    IOService::free();
}

IOReturn TBPowerSwitch::message(UInt32 type, IOService *p, void *arg) {
    if (type == kIOACPIMessageDeviceNotification && lock) {
        IOLockLock(lock); plugEvent = true; IOLockWakeup(lock, this, false); IOLockUnlock(lock);
        return kIOReturnSuccess;
    }
    return IOService::message(type, p, arg);
}

IOReturn TBPowerSwitch::pmHandler(void *t, void *, UInt32 type, IOService *, void *arg, vm_size_t) {
    auto s = static_cast<TBPowerSwitch *>(t);
    if (type == kIOMessageSystemWillSleep) {
        IOLockLock(s->lock); s->asleep = true;
        while (s->busy) IOLockSleep(s->lock, &s->busy, THREAD_UNINT);   // never sleep in the middle of a switch
        IOLockUnlock(s->lock);
    } else if (type == kIOMessageSystemHasPoweredOn) {
        IOLockLock(s->lock); s->asleep = false; s->woke = true; IOLockWakeup(s->lock, s, false); IOLockUnlock(s->lock);
    }
    if (arg && (type == kIOMessageSystemWillSleep || type == kIOMessageCanSystemSleep)) reinterpret_cast<IOPowerStateChangeNotification *>(arg)->returnValue = 0;
    return kIOReturnSuccess;
}

bool TBPowerSwitch::findPort() {
    if (port) return true;
    OSDictionary *m = serviceMatching("IOPCIDevice");
    OSIterator *it = m ? getMatchingServices(m) : nullptr;
    if (it) while (auto d = OSDynamicCast(IOPCIDevice, it->getNextObject())) {
        if (strcmp(d->getName(), "RP05")) continue;
        auto a = OSDynamicCast(IOACPIPlatformDevice, d->getProperty("acpi-device"));
        if (a) {
            assist = assistMode(d);
            d->retain(); port = d; a->retain(); acpiPort = a;
            if (assist) { PMinit(); port->joinPMtree(this); registerPowerDriver(this, sStates, 2); changePowerStateTo(1); joined = true; }
        } else note("the port has no ACPI device");
        break;
    }
    OSSafeReleaseNULL(it); OSSafeReleaseNULL(m);
    return port != nullptr;
}

bool TBPowerSwitch::wakePort() {
    int ms = 0; while (port->getPowerState() != 2 && ms < 3000) { IOSleep(20); ms += 20; }
    if (port->getPowerState() == 2) return true;
    note("the port is asleep (state %u)", (unsigned)port->getPowerState());
    return false;
}

// The chip's topmost device below the root port; retained
IOPCIDevice *TBPowerSwitch::chip() {
    IOPCIDevice *r = nullptr;
    OSIterator *a = port->getClientIterator();
    if (a) while (auto br = OSDynamicCast(IOPCIBridge, a->getNextObject())) {
        OSIterator *b = br->getClientIterator();
        if (b) { while (OSObject *o = b->getNextObject()) if (auto d = OSDynamicCast(IOPCIDevice, o)) { d->retain(); r = d; break; } b->release(); }
        if (r) break;
    }
    OSSafeReleaseNULL(a);
    return r;
}

// ---- UCSI: version 0-1, CCI 4-7, control 8-15, message in 16-31

bool TBPowerSwitch::command(UInt64 c, UInt8 *in, UInt32 *cciOut) {
    for (int i = 0; i < 8; i++) mb[8 + i] = (UInt8)(c >> (8 * i));
    if (ucsi->evaluateObject("ECWR") != kIOReturnSuccess) return false;
    UInt32 cci = 0;
    for (int i = 0; i < 50; i++) {
        IOSleep(20);
        if (ucsi->evaluateObject("ECRD") != kIOReturnSuccess) return false;
        cci = mb[4] | (UInt32)mb[5] << 8 | (UInt32)mb[6] << 16 | (UInt32)mb[7] << 24;
        if ((c & 0xFF) == 1 ? (cci & (1u << 27)) : (cci & 0xE0000000)) break;   // reset complete, or ack / error / complete
    }
    if (in) for (int i = 0; i < 16; i++) in[i] = mb[16 + i];
    if (cci & 0xFE) pendingChange = true;
    if (cciOut) *cciOut = cci;
    return (cci & 0xE8000000) && !(cci & (1u << 30));
}

void TBPowerSwitch::ack(UInt32 cci) {
    UInt32 r;
    command(0x04 | (UInt64)(1u << 17) | ((cci & 0xFE) ? (UInt64)(1u << 16) : 0), nullptr, &r);
}

bool TBPowerSwitch::setupUCSI() {
    UInt32 cci = 0; UInt8 in[16];
    bool a = command(0x01, nullptr, &cci); note("USB-C reset %d cci %08x", a, cci);
    bool b = command(0x05 | (0xFFFFull << 16), nullptr, &cci); note("USB-C notifications %d cci %08x", b, cci);
    if (b) ack(cci);
    bool c = command(0x06, in, &cci); connectors = c ? in[4] & 0x7F : 0;
    note("USB-C capability %d cci %08x connectors %d version %02x%02x", c, cci, connectors, mb[1], mb[0]);
    if (c) ack(cci);
    return connectors > 0;
}

// Looks at the mailbox without sending a command: did a connector really change?
// Reading a connector raises an event itself, so reacting to every event would never end.
bool TBPowerSwitch::changed() {
    if (ucsi->evaluateObject("ECRD") != kIOReturnSuccess) return false;
    bool c = pendingChange || (mb[4] & 0xFE);
    pendingChange = false;
    return c;
}

// 1 = something is plugged in, 0 = nothing, -1 = could not be read
int TBPowerSwitch::readConnectors(bool say) {
    if (connectors <= 0 && !setupUCSI()) return -1;
    int any = 0;
    for (int n = 1; n <= connectors && n <= 4; n++) {
        if (sCon && n != sCon) { if (!say) continue; }
        UInt8 in[16] = {}; UInt32 cci = 0;
        if (!command(0x12 | (UInt64)n << 16, in, &cci)) { note("USB-C port %d not readable, cci %08x", n, cci); return -1; }
        ack(cci);
        bool on = in[2] & 0x08;
        if (say) note("USB-C port %d: %s, change %02x%02x status %02x %02x", n, on ? "plugged" : "empty", in[1], in[0], in[2], in[3]);
        if (on && (!sCon || n == sCon)) any = 1;
    }
    return any;
}

// ---- power

// Takes the chip's devices out of macOS; true when none are left
bool TBPowerSwitch::removeChip() {
    IOPCIDevice *c = chip();
    if (c) {
        note("removing %s", c->getName());
        c->terminate();
        for (int i = 0; i < 100; i++) { IOPCIDevice *x = chip(); if (!x) break; x->release(); IOSleep(100); }
        c->release();
        IOPCIDevice *x = chip();
        if (x) { x->release(); note("devices did not go away"); return false; }
    }
    port->waitQuiet(5ull * NSEC_PER_SEC);
    return true;
}

void TBPowerSwitch::regs(const char *w) {
    note("%s: link %04x control %04x slot %04x control %04x, port %u", w, link(), port->configRead16(0x50), port->configRead16(0x5A), port->configRead16(0x58), (unsigned)port->getPowerState());
}

// Vendor and device number answering right behind the port, all ones when nothing does
UInt32 TBPowerSwitch::behind() {
    IOPCIAddressSpace sp; sp.bits = 0; sp.s.busNum = (port->configRead32(0x18) >> 8) & 0xFF;
    return port->configRead32(sp, 0);
}

bool TBPowerSwitch::answers(int waitMs) {
    int ms = 0; while ((behind() & 0xFFFF) == 0xFFFF && ms < waitMs) { IOSleep(20); ms += 20; }
    return (behind() & 0xFFFF) != 0xFFFF;
}

// After a plug-in the firmware waits until the port's prefetchable window is open before it lets the chip answer (WSUB
// in the DSDT). macOS reserves addresses for the port at boot ("ranges") but leaves the window closed while the port is
// empty, so both would wait forever. Opens exactly the reserved windows.
bool TBPowerSwitch::openWindow() {
    if (port->configRead32(0x24) > 0x0001FFF1) return true;
    auto d = OSDynamicCast(OSData, port->getProperty("ranges"));
    if (!d) { note("macOS reserved no addresses for the port"); return false; }
    auto c = static_cast<const UInt32 *>(d->getBytesNoCopy());
    UInt64 mb = 0, me = 0, pb = 0, pe = 0;
    for (unsigned i = 0; i + 8 <= d->getLength() / 4; i += 8) {       // child address (3), parent address (3), size (2)
        UInt64 at = ((UInt64)c[i + 1] << 32) | c[i + 2], len = ((UInt64)c[i + 6] << 32) | c[i + 7];
        UInt32 kind = c[i] & 0x43000000;
        if (!len || (at & 0xFFFFF) || (len & 0xFFFFF)) continue;      // windows are whole megabytes
        if (kind == 0x42000000 || kind == 0x43000000) { pb = at; pe = at + len - 1; }
        else if (kind == 0x02000000 && !(at >> 32) && !((at + len - 1) >> 32)) { mb = at; me = at + len - 1; }
    }
    if (!pb) { note("no prefetchable addresses reserved for the port"); return false; }
    UInt16 cmd = port->configRead16(4);
    port->configWrite16(4, cmd & ~3);
    if (mb) port->configWrite32(0x20, (UInt32)(((me >> 16) & 0xFFF0) << 16 | ((mb >> 16) & 0xFFF0)));
    port->configWrite32(0x2C, (UInt32)(pe >> 32)); port->configWrite32(0x28, (UInt32)(pb >> 32));
    port->configWrite32(0x24, (UInt32)(((pe >> 16) & 0xFFF0) << 16 | ((pb >> 16) & 0xFFF0)));
    port->configWrite16(4, cmd | 7);
    note("window opened: mem %08x prefetch %08x upper %x/%x", port->configRead32(0x20), port->configRead32(0x24), port->configRead32(0x28), port->configRead32(0x2C));
    return true;
}

// BIOS Assist Mode: once the firmware has powered the chip its link comes up, then macOS has to be told to look
bool TBPowerSwitch::lookForChip(int waitMs) {
    if (!findPort() || !wakePort()) return false;
    if (IOPCIDevice *c = chip()) { c->release(); return true; }
    int ms = 0; while (!(link() & 0x2000) && ms < waitMs) { IOSleep(20); ms += 20; }
    if (!(link() & 0x2000)) { if (waitMs) regs("no chip"); return false; }
    regs("chip has power");
    IOSleep(500);             // let the firmware finish its own setup first
    openWindow();
    if (!answers(300)) {
        UInt32 v = 0; IOReturn e = acpiPort->evaluateInteger("TBOS", &v);
        bool a = answers(2000);
        note("message sent: result %x/%x, behind %08x", e, v, behind());
        if (!a) return false;
    }
    note("chip answers: %08x, bus %06x", behind(), port->configRead32(0x18) & 0xFFFFFF);
    IOReturn s = kIOReturnError;
    for (int t = 0; t < 3; t++) {
        s = port->kernelRequestProbe(kIOPCIProbeOptionNeedsScan | kIOPCIProbeOptionDone);
        for (int i = 0; i < 20; i++) { IOPCIDevice *c = chip(); if (c) { note("found: %s, scan %x try %d", c->getName(), s, t + 1); c->release(); return true; } IOSleep(100); }
    }
    note("macOS did not find the chip, scan %x bus %06x behind %08x", s, port->configRead32(0x18) & 0xFFFFFF, behind());
    return false;
}

void TBPowerSwitch::show() {
    IOPCIDevice *c = port ? chip() : nullptr;
    snprintf(sState, sizeof(sState), "assist=%d auto=%d plugged=%d devices=%d link=%04x portpower=%u connectors=%d", assist, sAuto, connected, c != nullptr, port ? link() : 0, port ? (unsigned)port->getPowerState() : 0, connectors);
    OSSafeReleaseNULL(c);
}

void TBPowerSwitch::run() {
    for (int i = 0; i < 40 && !quit; i++) IOSleep(500);   // let macOS finish starting
    bool have = findPort();
    note("ready: port %d auto %d mode %s", have, sAuto, assist ? "BIOS assist" : "native, nothing to do");
    if (assist) { regs("start"); if (wakePort()) openWindow(); connected = readConnectors(true); }
    IOLockLock(lock);
    while (!quit) {
        show();
        if (asleep || (!request && !plugEvent && !woke)) {
            AbsoluteTime d; clock_interval_to_deadline(30, kSecondScale, &d);
            IOLockSleepDeadline(lock, this, d, THREAD_UNINT);
        }
        if (quit) break;
        if (asleep) continue;
        int c = request; bool ev = plugEvent, wk = woke;
        request = 0; plugEvent = false; woke = false;
        busy = true;
        IOLockUnlock(lock);
        bool echo = false;      // only the event of our own last command: nothing to do
        if (ev) {
            ev = changed();
            if (ev) { note("USB-C change"); IOSleep(300); } else echo = !c && !wk;
        }
        if (!assist) c = 0, ev = wk = false;
        if (wk) { IOSleep(3000); regs("woke"); connectors = 0; tries = 0; }
        if (c == 1) removeChip();
        if (c == 2) lookForChip(5000);
        if (c == 4) { regs("now"); note("bus %06x mem %08x prefetch %08x behind %08x", port->configRead32(0x18) & 0xFFFFFF, port->configRead32(0x20), port->configRead32(0x24), behind()); }
        if (c == 3 || ev || wk) {
            connected = readConnectors(true);
            if (ev && connected == 0 && sAuto) { IOSleep(700); connected = readConnectors(false); }     // not just a short dropout
            if (c == 3) pendingChange = false;
            tries = 0;
        }
        if (assist && sAuto && c != 1 && !echo && wakePort()) {
            if (!ev && !wk && !c && connected == 0 && (link() & 0x2000)) connected = readConnectors(false);   // a missed plug-in
            // First clear away a chip that was unplugged or lost its power, then look for a new one.
            IOPCIDevice *x = chip();
            if (x) { x->release(); if (connected == 0 || !(link() & 0x2000) || !answers(200)) { if (!removeChip()) connected = -1; else x = nullptr; } }
            if (!x && connected != 0 && tries < 3) {
                if (lookForChip(ev || wk ? 5000 : 0)) tries = 0; else if (link() & 0x2000) tries++;
            }
        }
        IOLockLock(lock);
        busy = false; IOLockWakeup(lock, &busy, false);
    }
    done = true; IOLockWakeup(lock, &done, false);
    IOLockUnlock(lock);
}
