# Troubleshooting

**The slider has no effect or is missing.** Another brightness method may work on your Mac. Build the app from source and run `./install.sh detect`. Answer yes only if the Touch Bar went from dim to clearly brighter.

**macOS says the app cannot be opened.** It is not notarized. Go to System Settings → Privacy & Security and click **Open Anyway**.

**The Touch Bar still flickers.** Raise the brightness. If it flickers at 100% too, the panel or its cable is failing in a way brightness cannot hide. Use **Turn Touch Bar off**.

**The Touch Bar flashes briefly while it is off.** macOS turns it on when you touch it. SteadyTouchBar turns it off again within half a second.

**Nothing changes at the low end of the slider.** The panel does not go below about 22 nits, which is reached at roughly 17%.

**"No supported Touch Bar found".** The app supports only Macs with a T2 chip. Check with:

```bash
ioreg -p IOUSB -w0 | grep "Touch Bar Backlight"
```

**The Touch Bar behaves oddly after you quit the app.** Shut the Mac down and turn it on again. A full shutdown resets more than a restart.

**It stopped working after a macOS update.** From the source folder, run `./install.sh detect`. If that does not help, open an issue and attach the log.

**Double tap does nothing.** Go to System Settings → Privacy & Security → Input Monitoring, turn SteadyTouchBar on, then quit the app and open it again. After an update, remove SteadyTouchBar from that list with the minus button and add it again: without an Apple developer signature, macOS treats each build as a new app. Double tap works only in the Off mode.

**A double tap also pressed a button.** The buttons stay active while the Touch Bar is dark. Tap an empty area.

**The mode is lost after sleep or on the lock screen.** Open an issue and attach `~/Library/Application Support/SteadyTouchBar/events.log`. It lists lock and wake events and the state of the backlight. It does not record touches or keys.

**Another Touch Bar app is running.** Quit it: two apps will keep overriding each other.

The detection log is in `~/Library/Application Support/SteadyTouchBar/detect.txt`. It holds the macOS version, the Mac model and brightness values, but no serial numbers.
