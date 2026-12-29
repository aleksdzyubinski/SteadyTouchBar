// Runs core.h against a simulated Touch Bar. No Mac needed:
//   cc -o /tmp/core_test tests/core_test.c && /tmp/core_test
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>
#include <signal.h>
#include <time.h>
#include <unistd.h>
typedef int IOReturn; typedef long CFIndex; typedef const void*CFTypeRef,*CFStringRef,*CFNumberRef,*CFSetRef; typedef void*CFMutableDictionaryRef,*IOHIDDeviceRef,*IOHIDManagerRef; typedef uint32_t CGDirectDisplayID;
enum{kIOReturnSuccess=0,kIOReturnNoDevice=0xe00002c0,kIOReturnNotPrivileged=0xe00002c1,kIOReturnNotPermitted=0xe00002e2,kIOReturnUnderrun=0xe00002e7,kIOHIDOptionsTypeNone=0,kIOHIDReportTypeFeature=2,kCFNumberIntType=9};
#define CFSTR(x) (x)
#define kIOHIDVendorIDKey "VendorID"
#define kIOHIDProductIDKey "ProductID"
#define kIOHIDDeviceUsagePageKey "DeviceUsagePage"
#define kIOHIDDeviceUsageKey "DeviceUsage"
int kCFTypeDictionaryKeyCallBacks,kCFTypeDictionaryValueCallBacks; CFStringRef kCFRunLoopDefaultMode;
CFNumberRef CFNumberCreate(void*a,int t,const void*v){return v;} void CFDictionarySetValue(void*d,const void*k,const void*v){} void CFRelease(CFTypeRef x){} void CFRetain(CFTypeRef x){}
void*CFDictionaryCreateMutable(void*a,int n,void*k,void*v){return "";} void*IOHIDManagerCreate(void*a,int o){return "";} void IOHIDManagerSetDeviceMatching(void*m,void*d){}
CFSetRef IOHIDManagerCopyDevices(void*m){return "s";} CFIndex CFSetGetCount(CFSetRef s){return 1;} void CFSetGetValues(CFSetRef s,const void**v){v[0]="dev";}
IOReturn IOHIDDeviceOpen(void*d,int o){return getenv("DENY")?kIOReturnNotPermitted:0;} void IOHIDDeviceClose(void*d,int o){}

// Simulated device with the values read from a MacBookPro16,2.
static uint32_t nits = 94580;
static int state = 1, writes, dead;
static uint8_t aut[116] = {4, 1, 0, 2, 0x7b, 0x2e, 0, 0, 0xeb, 0x72, 5, 0};
IOReturn IOHIDDeviceGetReport(void *d, int t, CFIndex id, uint8_t *r, CFIndex *len) {
    static const int size[] = {0, 11, 15, 14, 116, 13};
    if (dead) return kIOReturnNoDevice;
    memset(r, 0, *len);
    *len = size[id];
    r[0] = id;
    if (id == 1) r[2] = state;
    if (id == 3) memcpy(r + 2, &nits, 4);
    if (id == 4) memcpy(r, aut, 116);
    return 0;
}
IOReturn IOHIDDeviceSetReport(void *d, int t, CFIndex id, const uint8_t *r, CFIndex len) {
    static const int size[] = {0, 11, 15, 14, 116, 13};
    if (dead) return kIOReturnNoDevice;
    if (len != size[id] || r[0] != id) abort();
    writes++;
    if (id == 1) state = r[2];
    if (id == 4) memcpy(aut, r, 116);
    if (id == 3 && aut[3] == 1) {                   // honoured only in manual mode
        memcpy(&nits, r + 2, 4);
        if (nits < 22255) nits = 22255;             // the real panel has this floor
    }
    return 0;
}
#include "../Sources/core.h"

#define CHECK(x) do { if (!(x)) { printf("FAILED line %d: %s\n", __LINE__, #x); return 1; } } while (0)

int main(void) {
    uint8_t factory[116];
    memcpy(factory, aut, 116);
    snprintf(gFile, sizeof gFile, "/tmp/steadytouchbar-test.%d", (int)getpid());
    gMethod = MNits;

    CHECK(tbApply(ModeAuto, 0) == 0 && access(gFile, F_OK) != 0);
    CHECK(tbApply(ModeFixed, 100) == 0 && nits == 357099 && aut[3] == 1);
    writes = 0;
    CHECK(tbApply(ModeFixed, 100) == 0 && writes == 0);     // nothing to do, no writes
    nits = 30000;
    CHECK(tbApply(ModeFixed, 100) == 0 && nits == 357099);  // override is undone
    aut[3] = 2; nits = 30000;
    CHECK(tbApply(ModeFixed, 100) == 0 && nits == 357099);  // back to manual mode

    CHECK(tbApply(ModeFixed, 5) == 0 && nits == 22255);     // below the floor
    for (int i = 0; i < 6; i++) CHECK(tbApply(ModeFixed, 5) == 0);
    writes = 0;
    for (int i = 0; i < 6; i++) CHECK(tbApply(ModeFixed, 5) == 0);
    CHECK(writes == 0);                                     // stops rewriting at the floor

    CHECK(tbApply(ModeOff, 0) == 0 && state == StateOff);
    CHECK(tbApply(ModeFixed, 60) == 0 && state == StateOn && nits > 130000);
    CHECK(tbApply(ModeDim, 0) == 0 && state == StateDim);
    state = StateOff;
    CHECK(tbApply(ModeDim, 0) == 0 && state == StateOff);   // idle-off is left alone
    CHECK(tbApply(ModeAuto, 0) == 0 && state == StateOn);
    CHECK(!memcmp(aut, factory, 116) && access(gFile, F_OK) != 0);

    CHECK(tbApply(ModeFixed, 80) == 0);                     // crash, then a fresh start
    gApplied = -1; gPct = -1;
    CHECK(tbApply(ModeAuto, 0) == 0 && !memcmp(aut, factory, 116));

    CHECK(tbApply(ModeFixed, 80) == 0);                     // the lock screen resets everything
    memcpy(aut, factory, 116); nits = 20000;
    tbReset();
    CHECK(tbApply(ModeFixed, 80) == 0 && aut[3] == 1 && nits > 200000);
    CHECK(tbApply(ModeOff, 0) == 0);
    state = StateOn;
    tbReset();
    gKick = 1;
    CHECK(tbApply(ModeOff, 0) == 0 && state == StateOff);
    CHECK(gKick == 0);
    CHECK(tbApply(ModeAuto, 0) == 0 && !memcmp(aut, factory, 116));

    CHECK(tbApply(ModeFixed, 80) == 0);                     // device vanishes during sleep
    dead = 1;
    CHECK(tbApply(ModeFixed, 80) != 0 && gDev == NULL);
    dead = 0;
    CHECK(tbApply(ModeFixed, 80) == 0 && tbApply(ModeAuto, 0) == 0 && !memcmp(aut, factory, 116));
    uint8_t touch[56] = {0};                                // double tap
    CHECK(!isTouching(touch, 56));
    touch[4] = 0x31;                                        // second finger slot
    CHECK(isTouching(touch, 56));
    TapState t = {0};
    CHECK(!tapFeed(&t, 1, 10.0) && !tapFeed(&t, 1, 10.05) && !tapFeed(&t, 0, 10.1));
    CHECK(!tapFeed(&t, 1, 10.3) && tapFeed(&t, 0, 10.4));   // two quick taps
    CHECK(!tapFeed(&t, 1, 10.6) && !tapFeed(&t, 0, 10.7));  // a third one starts over
    CHECK(!tapFeed(&t, 1, 12.0) && !tapFeed(&t, 0, 12.1));  // too late
    CHECK(!tapFeed(&t, 1, 12.3) && !tapFeed(&t, 0, 13.0));  // long press
    CHECK(!tapFeed(&t, 1, 13.2) && !tapFeed(&t, 0, 13.3));

    puts("all tests passed");
    return 0;
}
