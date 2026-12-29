// Access to the Touch Bar backlight on T2 Macs. Call everything from one queue.
// The report layout is described in docs/HOW-IT-WORKS.md.
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

enum { ModeAuto = 0, ModeFixed = 1, ModeOff = 2, ModeDim = 3 };
enum { ErrSave = 1, ErrMethod = 2, ErrFormat = 3 }; // anything else is an IOReturn
enum { StateOn = 1, StateDim = 2, StateOff = 4 };
enum { NITS_LEN = 14, AUTO_LEN = 116 };

static IOHIDDeviceRef gDev;
static int gApplied = -1;                           // mode currently in effect
static char gFile[1024];                            // original report 4; exists while it is modified
static uint32_t gAccepted;                          // lowest brightness the panel settled on
static int gRetries;
static int gPct = -1;                               // last requested percentage

// Ways to set the brightness; --try finds the one that works on this Mac.
enum { MNone = 0, MNits, MFraction, MLimits, MLimitsManual, MCount };
static int gMethod = MNone;

static char gLog[1024];                             // empty = no log
static int gKick;                                   // send the off state again from scratch

// Events around lock and sleep, for bug reports. Touches and keys are never logged.
static void tbLog(const char *fmt, ...) {
    if (!gLog[0]) return;
    FILE *f = fopen(gLog, "a");
    if (!f) return;
    if (ftell(f) > 200000) f = freopen(gLog, "w", f);   // start over instead of growing
    if (!f) return;
    char when[32];
    time_t now = time(NULL);
    struct tm tm;
    strftime(when, sizeof when, "%m-%d %H:%M:%S", localtime_r(&now, &tm));
    fprintf(f, "%s ", when);
    va_list a;
    va_start(a, fmt);
    vfprintf(f, fmt, a);
    va_end(a);
    fputc('\n', f);
    fclose(f);
}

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
    // After sleep a stale copy of the device can be listed next to the new one: take one that answers.
    CFIndex n = set ? CFSetGetCount(set) : 0;
    const void *v[8];
    if (n > 0 && n <= 8) CFSetGetValues(set, v);
    else n = 0;
    for (CFIndex i = 0; i < n && !gDev; i++) {
        IOHIDDeviceRef dev = (IOHIDDeviceRef)v[i];
        uint8_t r[11] = {1};
        CFIndex len = sizeof r;
        e = IOHIDDeviceOpen(dev, kIOHIDOptionsTypeNone);
        if (e != kIOReturnSuccess) continue;
        e = IOHIDDeviceGetReport(dev, kIOHIDReportTypeFeature, 1, r, &len);
        if (e == kIOReturnSuccess) { CFRetain(dev); gDev = dev; }
        else IOHIDDeviceClose(dev, kIOHIDOptionsTypeNone);
    }
    static CFIndex lastCount = 1;
    if (n != lastCount) tbLog("devices found: %ld", (long)n);
    lastCount = n;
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
        if (fresh || changed) { gAccepted = 0; gRetries = 0; }
        else if (diff <= nits / 100) { gRetries = 0; gPct = pct; return 0; }
        else if (now == gAccepted) return 0;
        else if (++gRetries > 3) { gAccepted = now; gRetries = 0; return 0; }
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

static int applyOff(void) {
    static int seen = -1;
    uint8_t r[11];
    int before = getReport(1, r, sizeof r) ? -1 : r[2], e = 0;
    // After sleep the panel can be lit although the controller still reports "off", and it ignores
    // a repeated "off". Going through "dim" first makes the "off" count. Too short to be seen.
    if (gKick && (e = setState(StateDim))) return e;
    if ((e = setState(StateOff))) return e;
    int after = getReport(1, r, sizeof r) ? -1 : r[2];
    int now = before * 100 + after;
    if (now != seen) tbLog("off: state %d -> %d", before, after);
    seen = now;
    gKick = 0;
    return 0;
}

static int applyOpen(int mode, int pct) {
    int e = 0;
    // After a crash (gApplied < 0) the backlight may have been left off.
    if (gApplied != mode && mode != ModeOff && (e = setState(StateOn))) return e;
    if (mode == ModeOff) return applyOff();
    if (mode == ModeFixed) return applyLevel(pct);
    if (mode == ModeDim) return applyDim();
    return gApplied == ModeAuto ? 0 : restoreAuto();
}

// After a lock or sleep: open the device again and check everything from scratch.
static void tbReset(void) {
    tbClose();
    gAccepted = 0;
    gRetries = 0;
}

// 0 = success. Safe to call repeatedly: it writes only when something has to change.
static int tbApply(int mode, int pct) {
    static int last;
    int e = tbOpen();
    if (!e) {
        e = applyOpen(mode, pct);
        if (e) tbClose();                           // the device can reappear after sleep
        else {
            if (gApplied != mode) tbLog("mode %d -> %d", gApplied, mode);
            gApplied = mode;
        }
    }
    if (e != last) tbLog("mode %d: result 0x%08x", mode, (unsigned)e);
    last = e;
    return e;
}

// ---- Double tap -------------------------------------------------------------
// The Touch Bar digitizer reports up to 11 fingers, 4 bytes each; bit 4 of the first = touching.
static int isTouching(const uint8_t *r, CFIndex len) {
    for (int i = 0; i < 11 && 4 * i < len; i++)
        if (r[4 * i] & 0x10) return 1;
    return 0;
}

typedef struct { int down, taps; double since; } TapState;

// Feed every report with its time in seconds. Returns 1 when a second quick tap ends.
static int tapFeed(TapState *t, int touching, double now) {
    if (touching == t->down) return 0;
    double held = now - t->since;                   // time since the last press or release
    t->down = touching;
    t->since = now;
    if (touching) {
        if (held > 0.4) t->taps = 0;                // too long after the previous tap
        return 0;
    }
    if (held > 0.3) { t->taps = 0; return 0; }      // a long press or a swipe
    if (++t->taps < 2) return 0;
    t->taps = 0;
    return 1;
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

// For a Touch Bar that stays lit after sleep: tries ways to switch it off and asks which one worked.
static int tbWakeTest(void) {
    static const char *name[] = {"off", "dim, 0.4 s, off", "on, 0.4 s, off", "on, 2 s, off",
                                 "automatic brightness, on, 1 s, off"};
    uint8_t r[AUTO_LEN];
    char line[16];
    int e = tbOpen();
    if (e) { printf("no device: 0x%08x\n", (unsigned)e); return 1; }
    tbDump();
    for (int i = 0; i < 5; i++) {
        if (i == 1) e = setState(StateDim);
        if (i == 4 && !(e = getReport(4, r, AUTO_LEN))) { r[3] = 2; e = setAuto(r); }
        if (i >= 2) e = setState(StateOn);
        if (i > 0) usleep(i == 3 ? 2000000 : i == 4 ? 1000000 : 400000);
        e = setState(StateOff);
        printf("%d. %s: 0x%08x. Is the Touch Bar dark now? [y/n] ", i + 1, name[i], (unsigned)e);
        fflush(stdout);
        if (!fgets(line, sizeof line, stdin)) return 1;
        if (line[0] == 'y' || line[0] == 'Y') { printf("works: %d\n", i + 1); return 0; }
    }
    printf("nothing works\n");
    return 1;
}
