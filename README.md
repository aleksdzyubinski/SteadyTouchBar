<p align="center"><img src="docs/icon.png" width="128" alt="SteadyTouchBar icon"></p>

# SteadyTouchBar

**Touch Bar flickering on your MacBook Pro?** SteadyTouchBar is a free, open-source menu bar app that holds the Touch Bar at a brightness you choose, or turns it off. It works on Intel MacBook Pro models with a T2 chip (2018–2020).

**[Download the latest version](../../releases/latest)**

[Українською](README.uk.md)

It helps when the Touch Bar **flickers in a dark room**. macOS dims the Touch Bar when the light is low and has no setting to prevent it, and a worn panel often flickers at low brightness. SteadyTouchBar lets you hold the brightness above that level. It works around a failing panel; it does not repair it.

<p align="center">
  <img src="docs/screenshots/menu-fixed.png" width="267" alt="Menu with fixed brightness at 60%">
  <img src="docs/screenshots/menu-off.png" width="267" alt="Menu with the Touch Bar turned off and double tap enabled">
</p>

## Modes

The menu bar icon shows the current mode.

| Icon | Mode | What it does |
|:---:|---|---|
| <img src="docs/screenshots/icon-fixed.png" width="72" alt="Fixed brightness"> | **Fixed brightness** | Holds the brightness you set with the slider, from about 22 to 357 nits. Ignores the ambient light sensor |
| <img src="docs/screenshots/icon-dim.png" width="72" alt="Dim"> | **Dim** | 15% of the automatic brightness |
| <img src="docs/screenshots/icon-off.png" width="72" alt="Turn Touch Bar off"> | **Turn Touch Bar off** | No light, no flicker. Can be woken with a double tap |
| <img src="docs/screenshots/icon-automatic.png" width="72" alt="Automatic"> | **Automatic** | The normal macOS behaviour |

The app applies the chosen mode again when the screen locks and when the Mac wakes. macOS lights the Touch Bar while waking, so it can be on for a moment before the app turns it off. After a restart it takes effect once you log in and the app starts.

### Double tap

With the Touch Bar turned off, tap it twice quickly. It turns on at full brightness and goes off again 30 seconds after your last touch. Meanwhile the menu shows **Fixed brightness** at 100%. To keep it on, choose that item or move the slider.

This is optional:

1. Choose **Double-tap to turn on for 30 s** in the menu.
2. Allow SteadyTouchBar in **System Settings → Privacy & Security → Input Monitoring**.
3. Quit the app and open it again. A checkmark means it works, a dash means the permission is missing.

The buttons stay active while the Touch Bar is dark, so tap an empty area.

## Features

- Brightness slider, dim, off and automatic modes in the menu bar
- Optional double tap to wake a switched-off Touch Bar
- Launch at login
- English and Ukrainian interface
- No admin password, no changes to system files or System Integrity Protection, no network access

## Supported Macs

| Mac | Status |
|---|---|
| MacBook Pro 13" 2020, four Thunderbolt ports (`MacBookPro16,2`), macOS 26.6.2 | Brightness, off and double tap confirmed |
| Other MacBook Pro models with a Touch Bar and T2 chip (2018–2020) | Should work, untested |
| 2016–2017 models (T1 chip) and M1/M2 models | Not supported: SteadyTouchBar looks for the T2 backlight device |

It needs macOS 13 or later. If you try it on another T2 model, please [open an issue](../../issues/new) and tell us how it went.

## Install

1. Download the `.dmg` file from [Releases](../../releases/latest) and open it.
2. Drag **SteadyTouchBar** to **Applications**.
3. Open it. macOS will refuse the first time, because the app is not notarized by Apple.
4. Go to **System Settings → Privacy & Security**, scroll down and click **Open Anyway**. You do this only once.

On macOS 13 and 14 you can instead right-click the app and choose **Open**.

### Build it yourself

If you prefer not to run a downloaded binary, build it from source. You need Apple's Command Line Tools (`xcode-select --install`).

```bash
git clone https://github.com/aleksdzyubinski/SteadyTouchBar.git
cd SteadyTouchBar
./install.sh
```

This installs the app into `/Applications`. If the slider has no effect on your Mac, run `./install.sh detect`: it tries four ways of setting the brightness and asks what you see.

### Update

Quit the app and install the new version over the old one. If you use double tap, remove SteadyTouchBar from the Input Monitoring list with the minus button, then add it again: macOS treats every unsigned build as a new app.

## Use

Click the strip icon in the menu bar.

1. In a dark room, set the slider to about 60%.
2. If the Touch Bar does not flicker, lower it until it does, then go back up a little. Lower brightness means less wear.
3. If it flickers even at 100%, choose **Turn Touch Bar off** and use double tap when you need the buttons.
4. Turn on **Launch at login**.

The app has to keep running. When you quit it, the Touch Bar returns to automatic brightness.

## FAQ

### Why does my MacBook Pro Touch Bar flicker or flash?

If it happens mostly in the dark, the likely cause is a worn Touch Bar panel. macOS lowers the Touch Bar brightness in a dark room, and worn panels often become unstable at low brightness. If it flickers in bright light too, brightness is probably not the cause.

### How do I change the Touch Bar brightness on a Mac?

macOS has no setting for it: the Touch Bar follows the ambient light sensor. SteadyTouchBar adds a slider for it on Macs with a T2 chip.

### How do I turn off the Touch Bar completely?

macOS has no setting for this either. In SteadyTouchBar, choose **Turn Touch Bar off**. The Esc key is a real key on 2020 models and the 16-inch 2019 model, and volume and brightness are also in Control Center. On 2018 and 2019 13-inch and 15-inch models Esc is part of the Touch Bar, so you will not see it.

With double tap enabled, two quick taps bring the Touch Bar back for 30 seconds.

### Does it fix a broken Touch Bar?

No. It avoids the brightness at which a worn panel flickers. It cannot help a Touch Bar that is dead or does not react to touch.

### Does it work on M1 or M2 MacBook Pro models?

No, only on Intel models with a T2 chip. For M1, try [Touchbar-Control](https://github.com/enix223/Touchbar-Control), which its author tested on an M1 MacBook Pro. We have not tested it.

### Is it safe?

It needs no admin password, changes no system files and makes no network connections. It changes only the Touch Bar backlight settings and restores them when you quit. If you enable double tap, macOS asks for the Input Monitoring permission; the app then listens to touches on the Touch Bar, not to the keyboard. The source code is here to read, and you can build the app yourself.

## Uninstall

Turn off **Launch at login**, quit SteadyTouchBar from its menu and move it to the Trash. If you built it from source, run `./uninstall.sh`.

## More

- [Troubleshooting](docs/TROUBLESHOOTING.md)
- [How it works](docs/HOW-IT-WORKS.md)
- [Contributing](CONTRIBUTING.md)

SteadyTouchBar relies on undocumented behaviour of the Touch Bar controller, so a macOS update can break it. Use it at your own risk.

Touch Bar, MacBook Pro and macOS are trademarks of Apple Inc. This project is not affiliated with Apple. Licensed under [MIT](LICENSE).
