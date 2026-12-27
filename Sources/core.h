// Access to the Touch Bar backlight on T2 Macs. Call everything from one queue.
// The report layout is described in docs/HOW-IT-WORKS.md.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

enum { ModeAuto = 0, ModeFixed = 1, ModeOff = 2, ModeDim = 3 };
enum { ErrSave = 1, ErrMethod = 2, ErrFormat = 3 }; // anything else is an IOReturn
enum { StateOn = 1, StateDim = 2, StateOff = 4 };
enum { NITS_LEN = 14, AUTO_LEN = 116 };

static IOHIDDeviceRef gDev;
static int gApplied = -1;                           // mode currently in effect
static char gFile[1024];                            // original report 4; exists while it is modified
static int gPct = -1;                               // last requested percentage

// Ways to set the brightness; --try finds the one that works on this Mac.
enum { MNone = 0, MNits, MFraction, MLimits, MLimitsManual, MCount };
static int gMethod = MNone;

static void putInt(CFMutableDictionaryRef d, CFStringRef k, int v) {
    CFNumberRef n = CFNumberCreate(NULL, kCFNumberIntType, &v);
    CFDictionarySetValue(d, k, n);
    CFRelease(n);
}

static void tbClose(void) {
    if (!gDev) return;
    IOHIDDeviceClose(gDev, kIOHIDOptionsTypeNone);
    CFRelease(gDev);
    gDev = NULL;
}

static IOReturn tbOpen(void) {
    if (gDev) return kIOReturnSuccess;
    IOReturn e = kIOReturnNoDevice;
    IOHIDManagerRef m = IOHIDManagerCreate(NULL, kIOHIDOptionsTypeNone);
    CFMutableDictionaryRef d = CFDictionaryCreateMutable(NULL, 0,
        &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    putInt(d, CFSTR(kIOHIDVendorIDKey), 0x05ac);
    putInt(d, CFSTR(kIOHIDProductIDKey), 0x8102);
    putInt(d, CFSTR(kIOHIDDeviceUsagePageKey), 0xff12);  // 0xff00 is the KEYBOARD backlight, keep away
    putInt(d, CFSTR(kIOHIDDeviceUsageKey), 0x01);
    IOHIDManagerSetDeviceMatching(m, d);
    CFSetRef set = IOHIDManagerCopyDevices(m);
    if (set && CFSetGetCount(set) == 1) {
        const void *v[1];
        CFSetGetValues(set, v);
        IOHIDDeviceRef dev = (IOHIDDeviceRef)v[0];
        e = IOHIDDeviceOpen(dev, kIOHIDOptionsTypeNone);
        if (e == kIOReturnSuccess) { CFRetain(dev); gDev = dev; }
    }
    if (set) CFRelease(set);
    CFRelease(d);
    CFRelease(m);
    return e;
}

static void put32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)v; p[1] = v >> 8; p[2] = v >> 16; p[3] = v >> 24;
}

static uint32_t get32(const uint8_t *p) {
    return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24;
}

static IOReturn getReport(int id, uint8_t *r, CFIndex size) {
    CFIndex len = size;
    memset(r, 0, (size_t)size);
    r[0] = (uint8_t)id;
    IOReturn e = IOHIDDeviceGetReport(gDev, kIOHIDReportTypeFeature, id, r, &len);
    return e == kIOReturnSuccess && (len != size || r[0] != id) ? kIOReturnUnderrun : e;
}

// Report 1: [1][1][state][fade ms u32][factor u32]. The device ignores the factor:
// state 2 is always 15% of the automatic brightness.
static IOReturn setState(int state) {
    uint8_t r[11] = {1, 1, (uint8_t)state};
    return IOHIDDeviceSetReport(gDev, kIOHIDReportTypeFeature, 1, r, sizeof r);
}

// Report 3: [3][1 = nits, 2 = fraction][nits * 1000][fraction * 1000][fade ms]
static IOReturn setNits(int kind, uint32_t nits, uint32_t fraction) {
    uint8_t r[NITS_LEN] = {3, (uint8_t)kind};
    put32(r + 2, nits);
    put32(r + 6, fraction);
    return IOHIDDeviceSetReport(gDev, kIOHIDReportTypeFeature, 3, r, sizeof r);
}

// Report 4: [4][1 u16][1 = manual, 2 = automatic][min nits * 1000][max nits * 1000]...
static IOReturn setAuto(const uint8_t *r) {
    return IOHIDDeviceSetReport(gDev, kIOHIDReportTypeFeature, 4, r, AUTO_LEN);
}

static int loadAuto(uint8_t *r) {
    FILE *f = fopen(gFile, "rb");
    if (!f) return 0;
    int ok = fread(r, 1, AUTO_LEN, f) == AUTO_LEN && r[0] == 4;
    fclose(f);
    return ok;
}

static int saveAuto(uint8_t *r) {                   // leaves the original in r
    if (loadAuto(r)) return 0;
    IOReturn e = getReport(4, r, AUTO_LEN);
    if (e) return e;
    if (get32(r + 4) >= get32(r + 8) || get32(r + 8) > 2000000) return ErrFormat;
    FILE *f = fopen(gFile, "wb");
    int ok = f && fwrite(r, 1, AUTO_LEN, f) == AUTO_LEN;
    if (f && fclose(f) != 0) ok = 0;
    if (!ok) { remove(gFile); return ErrSave; }
    return 0;
}

static int restoreAuto(void) {
    uint8_t r[AUTO_LEN];
    if (!loadAuto(r)) return 0;                     // nothing was changed
    IOReturn e = setAuto(r);
    if (e == kIOReturnSuccess) remove(gFile);
    return e;
}

static int applyLevel(int pct) {
    uint8_t want[AUTO_LEN], cur[AUTO_LEN];
    if (gMethod <= MNone || gMethod >= MCount) return ErrMethod;
    int e = saveAuto(want);
    if (e) return e;
    uint32_t p = (uint32_t)pct, lo = get32(want + 4), hi = get32(want + 8);
    uint32_t nits = lo + (uint32_t)((uint64_t)(hi - lo) * p * p / 10000);   // squared: looks more even
    int limits = gMethod == MLimits || gMethod == MLimitsManual;
    int fresh = gApplied != ModeFixed || gPct != pct;
    if (gMethod != MLimits) want[3] = 1;
    if (limits) {                                   // never exceed the factory maximum
        uint32_t top = nits + 100 > hi ? hi : nits + 100;
        put32(want + 4, top - 100);
        put32(want + 8, top);
    }
    int changed = getReport(4, cur, AUTO_LEN) || memcmp(cur, want, 12);
    if (changed) {
        if ((e = setAuto(want))) return e;
    }
    if (limits) {
        if (fresh) {                                // toggling makes the new limits apply
            if ((e = setState(StateOff))) return e;
            usleep(150000);
            if ((e = setState(StateOn))) return e;
        }
    } else {
        uint32_t now = getReport(3, cur, NITS_LEN) ? 0 : get32(cur + 2);
        uint32_t diff = now > nits ? now - nits : nits - now;
        // The panel has a floor of about 22 nits: after a few tries accept what it settled on.
        static uint32_t accepted;
        static int retries;
        if (fresh || changed) { accepted = 0; retries = 0; }
        else if (diff <= nits / 100) { retries = 0; gPct = pct; return 0; }
        else if (now == accepted) return 0;
        else if (++retries > 3) { accepted = now; retries = 0; return 0; }
        if ((e = setNits(gMethod, nits, 10 * p))) return e;
    }
    gPct = pct;
    return 0;
}

static int applyDim(void) {
    uint8_t r[11];
    if (gApplied == ModeDim && !getReport(1, r, sizeof r)
        && (r[2] == StateDim || r[2] == StateOff)) return 0;    // already dim, or off after idling
    return setState(StateDim);
}

static int applyOpen(int mode, int pct) {
    int e = 0;
    // After a crash (gApplied < 0) the backlight may have been left off.
    if (gApplied != mode && mode != ModeOff && (e = setState(StateOn))) return e;
    if (mode == ModeOff) return setState(StateOff);
    if (mode == ModeFixed) return applyLevel(pct);
    if (mode == ModeDim) return applyDim();
    return gApplied == ModeAuto ? 0 : restoreAuto();
}

// 0 = success. Safe to call repeatedly: it writes only when something has to change.
static int tbApply(int mode, int pct) {
    int e = tbOpen();
    if (e) return e;
    e = applyOpen(mode, pct);
    if (e) tbClose();                               // the device can reappear after sleep
    else gApplied = mode;
    return e;
}

static void tbDump(void) {
    static const int size[] = {0, 11, 15, 14, 116, 13};
    if (tbOpen()) return;
    for (int id = 1; id <= 5; id++) {
        uint8_t r[116] = {(uint8_t)id};
        CFIndex len = size[id];
        IOReturn e = IOHIDDeviceGetReport(gDev, kIOHIDReportTypeFeature, id, r, &len);
        printf("report %d: 0x%08x ", id, (unsigned)e);
        for (CFIndex i = 0; e == kIOReturnSuccess && i < len; i++) printf("%02x", r[i]);
        printf("\n");
    }
}

// Tries one method: 4 s dim, 4 s bright, then back to normal.
static int tbTry(int method) {
    if (method <= MNone || method >= MCount) return 2;
    gMethod = method;
    int e = tbApply(ModeFixed, 3);
    printf("dim: 0x%08x\n", (unsigned)e);
    if (!e) {
        sleep(4);
        tbDump();
        e = tbApply(ModeFixed, 100);
        printf("bright: 0x%08x\n", (unsigned)e);
        sleep(4);
        tbDump();
    }
    int r = tbApply(ModeAuto, 0);
    printf("restore: 0x%08x\n", (unsigned)r);
    return e || r;
}
