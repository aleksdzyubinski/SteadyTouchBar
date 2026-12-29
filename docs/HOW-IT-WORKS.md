# How it works

On Macs with a T2 chip, the Touch Bar backlight is a USB HID device inside the Mac. SteadyTouchBar talks to it through Apple's public IOKit HID API. The reports themselves are undocumented: their layout below was worked out from the device's own descriptor and from values read on a `MacBookPro16,2`.

| Property | Value |
|---|---|
| Product | Touch Bar Backlight |
| Vendor / product ID | `0x05ac` / `0x8102` |
| Interface used | usage page `0xff12`, usage `0x01` |

**The same product has a second interface, usage page `0xff00`, usage `0x0f`. That one is the keyboard backlight.** SteadyTouchBar never opens it.

All numbers are little-endian feature reports.

## Report 1: state

`[1] [1] [state] [fade ms, u32] [factor, u32]`

| State | Meaning |
|---|---|
| 1 | On |
| 2 | Dim, 15% of the automatic brightness |
| 4 | Off |

The device ignored the factor in our tests. The Linux driver [`hid-appletb-bl`](https://github.com/torvalds/linux/blob/master/drivers/hid/hid-appletb-bl.c) uses the same report with states 1, 3 and 4.

## Report 3: brightness

`[3] [1 = nits, 2 = fraction] [nits × 1000, u32] [fraction × 1000, u32] [fade ms, u32]`

The device accepts this report without an error at any time but obeys it only in manual mode, which report 4 sets. Reading it returns the current brightness.

## Report 4: automatic brightness

`[4] [1, u16] [1 = manual, 2 = automatic] [min nits × 1000, u32] [max nits × 1000, u32] …` (116 bytes)

The tested Mac reports limits of 11.9 and 357.1 nits. The lowest brightness it accepted was about 22 nits.

## What the app does

- **Fixed:** saves the original report 4, switches it to manual and writes report 3. Every half second it reads the values back and writes again only if something changed them.
- **On lock, sleep and wake:** reopens the device and checks ten times a second for six seconds, because macOS resets the Touch Bar then. After a wake the panel can be lit while report 1 still says "off", and the controller ignores a repeated "off". For about half a minute the app therefore sends "dim" right before each "off". The app also opts out of App Nap, which would otherwise pause these checks while the screen is locked.
- **Off:** sends state 4 and repeats it, because macOS turns the Touch Bar on when it is touched.
- **Automatic, or on quit:** writes the original report 4 back.

The original is kept in `~/Library/Application Support/SteadyTouchBar/auto.orig` while it is changed, so the app can restore it even after a crash.

## Double tap

Touches come from another HID device, "Touch Bar Display" (`0x05ac` / `0x8302`, usage page `0x0d`, usage `0x05`). Each input report holds up to 11 fingers, 4 bytes each, and bit 4 of the first byte means "touching". The app opens this device only while double tap is enabled, and macOS requires the Input Monitoring permission for it.

Two taps count when each lasts under 0.3 seconds and they are at most 0.4 seconds apart. Double tap acts only in the Off mode, so quick presses on visible buttons do nothing.

## Code

- `Sources/core.h`: device access and logic, plain C
- `Sources/main.m`: the menu bar app
- `tests/core_test.c`: runs the logic against a simulated device
