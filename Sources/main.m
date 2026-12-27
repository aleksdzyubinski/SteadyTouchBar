#import <Cocoa/Cocoa.h>
#import <IOKit/hid/IOHIDLib.h>
#import <ServiceManagement/ServiceManagement.h>
#include "core.h"

// English, or Ukrainian when it is the preferred system language.
static NSString *L(NSString *en, NSString *uk) {
    static BOOL isUK;
    static dispatch_once_t once;
    dispatch_once(&once, ^{ isUK = [NSLocale.preferredLanguages.firstObject hasPrefix:@"uk"]; });
    return isUK ? uk : en;
}

// Menu bar icon: the strip with rays. Filled = fixed, outline = automatic, pale = dim, slashed = off.
static NSImage *icon(NSInteger mode) {
    NSImage *image = [NSImage imageWithSize:NSMakeSize(18, 18) flipped:YES drawingHandler:^BOOL(NSRect r) {
        [NSColor.blackColor set];
        NSBezierPath *strip = [NSBezierPath bezierPathWithRoundedRect:NSMakeRect(1.75, 10, 14.5, 5)
                                                              xRadius:2.5 yRadius:2.5];
        strip.lineWidth = 1.4;
        if (mode == ModeFixed || mode == ModeDim) {
            [[NSColor colorWithWhite:0 alpha:mode == ModeDim ? 0.35 : 1] setFill];
            [strip fill];
        }
        [strip stroke];
        NSBezierPath *lines = [NSBezierPath bezierPath];
        lines.lineWidth = 1.4;
        lines.lineCapStyle = NSLineCapStyleRound;
        CGFloat k = mode == ModeDim ? 0.3 : 1;      // short rays when dim
        if (mode == ModeOff) {
            [lines moveToPoint:NSMakePoint(4, 17)];
            [lines lineToPoint:NSMakePoint(14, 6)];
        } else {
            [lines moveToPoint:NSMakePoint(9, 7)];
            [lines lineToPoint:NSMakePoint(9, 7 - 3.5 * k)];
            [lines moveToPoint:NSMakePoint(4.8, 7.3)];
            [lines lineToPoint:NSMakePoint(4.8 - 1.8 * k, 7.3 - 2.7 * k)];
            [lines moveToPoint:NSMakePoint(13.2, 7.3)];
            [lines lineToPoint:NSMakePoint(13.2 + 1.8 * k, 7.3 - 2.7 * k)];
        }
        [lines stroke];
        return YES;
    }];
    image.template = YES;                           // follows light and dark menu bars
    image.accessibilityDescription = @"SteadyTouchBar";
    return image;
}

static BOOL builtinAsleep(void) {
    CGDirectDisplayID ids[16];
    uint32_t n = 0;
    if (CGGetOnlineDisplayList(16, ids, &n) != kCGErrorSuccess) return NO;
    for (uint32_t i = 0; i < n; i++)
        if (CGDisplayIsBuiltin(ids[i])) return CGDisplayIsAsleep(ids[i]) ? YES : NO;
    return YES;                                     // lid closed
}

@interface App : NSObject <NSApplicationDelegate, NSMenuDelegate>
@end

@implementation App {
    NSStatusItem *_item;
    NSMenuItem *_auto, *_fixed, *_dim, *_off, *_login, *_error;
    NSSlider *_slider;
    NSTextField *_label;
    NSTimer *_timer;
    dispatch_queue_t _queue;
    dispatch_source_t _term;
    NSInteger _mode, _pct;
    int _skip;
    BOOL _busy, _again;
}

- (NSMenuItem *)add:(NSString *)title action:(SEL)action key:(NSString *)key to:(NSMenu *)menu {
    NSMenuItem *i = [[NSMenuItem alloc] initWithTitle:title action:action keyEquivalent:key];
    i.target = self;
    [menu addItem:i];
    return i;
}

- (void)applicationDidFinishLaunching:(NSNotification *)note {
    NSUserDefaults *d = NSUserDefaults.standardUserDefaults;
    // MNits works on the tested Mac; "install.sh detect" can store another method.
    [d registerDefaults:@{@"mode": @(ModeAuto), @"percent": @60, @"method": @(MNits)}];
    gMethod = (int)[d integerForKey:@"method"];
    if (gMethod < MNone || gMethod >= MCount) gMethod = MNone;
    _mode = MIN(MAX([d integerForKey:@"mode"], ModeAuto), ModeDim);
    if (_mode == ModeFixed && gMethod == MNone) _mode = ModeAuto;
    _pct = MIN(MAX([d integerForKey:@"percent"], 1), 100);
    _queue = dispatch_queue_create("touchbar", DISPATCH_QUEUE_SERIAL);

    NSMenu *menu = [[NSMenu alloc] init];
    menu.autoenablesItems = NO;
    menu.delegate = self;

    NSView *box = [[NSView alloc] initWithFrame:NSMakeRect(0, 0, 260, 52)];
    _label = [[NSTextField alloc] initWithFrame:NSMakeRect(14, 28, 232, 18)];
    _label.bezeled = NO;
    _label.editable = NO;
    _label.selectable = NO;
    _label.drawsBackground = NO;
    _label.font = [NSFont menuFontOfSize:0];
    _slider = [[NSSlider alloc] initWithFrame:NSMakeRect(14, 4, 232, 22)];
    _slider.minValue = 1;
    _slider.maxValue = 100;
    _slider.integerValue = _pct;
    _slider.continuous = YES;
    _slider.target = self;
    _slider.action = @selector(slide:);
    [box addSubview:_label];
    [box addSubview:_slider];
    NSMenuItem *sliderItem = [[NSMenuItem alloc] init];
    sliderItem.view = box;
    [menu addItem:sliderItem];
    [menu addItem:[NSMenuItem separatorItem]];

    _fixed = [self add:L(@"Fixed brightness", @"Постійна яскравість") action:@selector(pick:) key:@"" to:menu];
    _fixed.tag = ModeFixed;
    _dim = [self add:L(@"Dim (15% of automatic)", @"Тьмяний (15% від звичайного)") action:@selector(pick:) key:@"" to:menu];
    _dim.tag = ModeDim;
    _off = [self add:L(@"Turn Touch Bar off", @"Вимкнути Touch Bar") action:@selector(pick:) key:@"" to:menu];
    _off.tag = ModeOff;
    _auto = [self add:L(@"Automatic (macOS default)", @"Автоматично (як у macOS)") action:@selector(pick:) key:@"" to:menu];
    _auto.tag = ModeAuto;
    _error = [[NSMenuItem alloc] initWithTitle:@"" action:NULL keyEquivalent:@""];
    _error.enabled = NO;
    _error.hidden = YES;
    [menu addItem:_error];
    [menu addItem:[NSMenuItem separatorItem]];
    _login = [self add:L(@"Launch at login", @"Запускати при вході") action:@selector(toggleLogin:) key:@"" to:menu];
    [self add:L(@"Quit SteadyTouchBar", @"Вийти") action:@selector(quit:) key:@"q" to:menu];

    if (gMethod == MNone) {                         // no method works on this Mac
        sliderItem.hidden = YES;
        _fixed.hidden = YES;
    }

    _item = [NSStatusBar.systemStatusBar statusItemWithLength:NSSquareStatusItemLength];
    _item.menu = menu;

    // Quit cleanly on SIGTERM too, so the Touch Bar is always restored.
    signal(SIGTERM, SIG_IGN);
    _term = dispatch_source_create(DISPATCH_SOURCE_TYPE_SIGNAL, SIGTERM, 0, dispatch_get_main_queue());
    dispatch_source_set_event_handler(_term, ^{ [NSApp terminate:nil]; });
    dispatch_resume(_term);

    [self changed];
}

- (void)menuNeedsUpdate:(NSMenu *)menu {
    _login.state = SMAppService.mainAppService.status == SMAppServiceStatusEnabled
        ? NSControlStateValueOn : NSControlStateValueOff;
}

- (void)refresh {
    _label.stringValue = [NSString stringWithFormat:L(@"Touch Bar brightness: %ld%%", @"Яскравість Touch Bar: %ld%%"), (long)_pct];
    for (NSMenuItem *i in @[_auto, _fixed, _dim, _off])
        i.state = i.tag == _mode ? NSControlStateValueOn : NSControlStateValueOff;
    _item.button.image = icon(_mode);
}

- (void)changed {
    NSUserDefaults *d = NSUserDefaults.standardUserDefaults;
    [d setInteger:_mode forKey:@"mode"];
    [d setInteger:_pct forKey:@"percent"];
    [self refresh];
    [_timer invalidate];
    _timer = nil;
    _skip = 0;
    if (_mode != ModeAuto) {                        // macOS may override us, so keep checking
        _timer = [NSTimer timerWithTimeInterval:0.5 target:self
                                       selector:@selector(tick:) userInfo:nil repeats:YES];
        _timer.tolerance = 0.1;
        [NSRunLoop.mainRunLoop addTimer:_timer forMode:NSRunLoopCommonModes];
    }
    [self apply];
}

- (void)tick:(NSTimer *)t {
    if (_skip > 0) { _skip--; return; }
    if (_busy || builtinAsleep()) return;
    [self apply];
}

- (void)apply {
    if (_busy) { _again = YES; return; }            // the slider moves faster than the device
    _busy = YES;
    int mode = (int)_mode, pct = (int)_pct;
    dispatch_async(_queue, ^{
        int e = tbApply(mode, pct);
        dispatch_async(dispatch_get_main_queue(), ^{ [self done:e]; });
    });
}

- (void)done:(int)e {
    _busy = NO;
    if (e) _skip = 4;
    _error.hidden = e == 0;
    if (e == kIOReturnNoDevice) _error.title = L(@"No supported Touch Bar found", @"Touch Bar не знайдено");
    else if (e == kIOReturnNotPermitted || e == kIOReturnNotPrivileged)
        _error.title = L(@"macOS denied access to the Touch Bar", @"macOS не дає доступу до Touch Bar");
    else if (e == ErrFormat) _error.title = L(@"Unknown brightness format", @"Невідомий формат яскравості");
    else if (e == ErrSave) _error.title = L(@"Could not save the original settings", @"Не вдалося зберегти оригінал");
    else if (e) _error.title = [NSString stringWithFormat:L(@"Error 0x%08x", @"Помилка 0x%08x"), (unsigned)e];
    if (_again) { _again = NO; [self apply]; }
}

- (void)slide:(NSSlider *)s {
    NSInteger pct = MIN(MAX(s.integerValue, 1), 100);
    if (pct == _pct && _mode == ModeFixed) return;
    _pct = pct;
    _mode = ModeFixed;
    [self changed];
}

- (void)pick:(NSMenuItem *)i {
    _mode = i.tag;
    [self changed];
}

- (void)toggleLogin:(NSMenuItem *)i {
    SMAppService *s = SMAppService.mainAppService;
    NSError *err = nil;
    BOOL ok = s.status == SMAppServiceStatusEnabled ? [s unregisterAndReturnError:&err]
                                                    : [s registerAndReturnError:&err];
    if (ok && s.status != SMAppServiceStatusRequiresApproval) return;
    NSAlert *a = [[NSAlert alloc] init];
    a.messageText = L(@"Launch at login needs your permission", @"Потрібен дозвіл на автозапуск");
    a.informativeText = err.localizedDescription ?: L(@"Turn on SteadyTouchBar in the Login Items list.", @"Увімкніть SteadyTouchBar у списку об'єктів входу.");
    [NSApp activateIgnoringOtherApps:YES];
    [a runModal];
    [SMAppService openSystemSettingsLoginItems];
}

- (void)quit:(id)sender { [NSApp terminate:nil]; }

- (void)applicationWillTerminate:(NSNotification *)note {
    [_timer invalidate];
    if (_queue) dispatch_sync(_queue, ^{ tbApply(ModeAuto, 0); });
}
@end

int main(int argc, const char **argv) {
    @autoreleasepool {
        setvbuf(stdout, NULL, _IOLBF, 0);
        if (argc > 1 && !strcmp(argv[1], "--unregister")) {
            [SMAppService.mainAppService unregisterAndReturnError:NULL];
            return 0;
        }
        BOOL cli = argc > 1 && (!strcmp(argv[1], "--dump") || (argc > 2 && !strcmp(argv[1], "--try")));
        NSString *bid = NSBundle.mainBundle.bundleIdentifier;
        if (!cli && bid && [NSRunningApplication runningApplicationsWithBundleIdentifier:bid].count > 1) return 0;
        NSString *file = [NSHomeDirectory() stringByAppendingPathComponent:
            @"Library/Application Support/SteadyTouchBar/auto.orig"];
        [NSFileManager.defaultManager createDirectoryAtPath:file.stringByDeletingLastPathComponent
            withIntermediateDirectories:YES attributes:nil error:NULL];
        strlcpy(gFile, file.fileSystemRepresentation, sizeof gFile);
        if (cli && !strcmp(argv[1], "--dump")) { tbDump(); return 0; }
        if (cli) return tbTry(atoi(argv[2]));
        NSApplication *app = NSApplication.sharedApplication;
        App *delegate = [[App alloc] init];
        app.delegate = delegate;
        [app setActivationPolicy:NSApplicationActivationPolicyAccessory];
        [app run];
    }
    return 0;
}
