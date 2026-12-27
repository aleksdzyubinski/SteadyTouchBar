<p align="center"><img src="docs/icon.png" width="128" alt="SteadyTouchBar icon"></p>

# SteadyTouchBar

A small macOS menu bar app for MacBook Pro models with a Touch Bar and a T2 chip. It holds the Touch Bar at a brightness you choose, or turns it off.

[Українською](README.uk.md)

It helps when the Touch Bar **flickers in a dark room**. macOS dims the Touch Bar when the light is low and has no setting to prevent it, and a worn panel often flickers at low brightness. SteadyTouchBar lets you hold the brightness above that level. It works around a failing panel; it does not repair it.

<p align="center">
  <img src="docs/screenshots/menu-fixed.png" width="267" alt="Menu with fixed brightness at 60%">
  <img src="docs/screenshots/menu-off.png" width="267" alt="Menu with the Touch Bar turned off">
</p>

The menu bar icon shows the current mode:

| Fixed | Automatic | Dim | Off |
|:---:|:---:|:---:|:---:|
| ![Fixed](docs/screenshots/icon-fixed.png) | ![Automatic](docs/screenshots/icon-automatic.png) | ![Dim](docs/screenshots/icon-dim.png) | ![Off](docs/screenshots/icon-off.png) |

## Features

- **Fixed brightness:** a slider from about 22 to 357 nits that ignores the ambient light sensor
- **Turn Touch Bar off:** no light, no flicker
- **Dim:** 15% of the automatic brightness
- **Automatic:** the normal macOS behaviour
- Launch at login
- English and Ukrainian interface
- No admin password, no changes to system files or System Integrity Protection, no network access

## Supported Macs

| Mac | Status |
|---|---|
| MacBook Pro 13" 2020, four Thunderbolt ports (`MacBookPro16,2`), macOS 26.6.2 | Brightness and off confirmed |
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

## Use

Click the strip icon in the menu bar.

1. In a dark room, set the slider to about 60%.
2. If the Touch Bar does not flicker, lower it until it does, then go back up a little. Lower brightness means less wear.
3. If it flickers even at 100%, choose **Turn Touch Bar off**.
4. Turn on **Launch at login**.

The app has to keep running. When you quit it, the Touch Bar returns to automatic brightness.

## Uninstall

Turn off **Launch at login**, quit SteadyTouchBar from its menu and move it to the Trash. If you built it from source, run `./uninstall.sh`.

## More

- [Troubleshooting](docs/TROUBLESHOOTING.md)
- [How it works](docs/HOW-IT-WORKS.md)
- [Contributing](CONTRIBUTING.md)

SteadyTouchBar relies on undocumented behaviour of the Touch Bar controller, so a macOS update can break it. Use it at your own risk.

Touch Bar, MacBook Pro and macOS are trademarks of Apple Inc. This project is not affiliated with Apple. Licensed under [MIT](LICENSE).
