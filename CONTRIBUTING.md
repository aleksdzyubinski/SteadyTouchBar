# Contributing

The most useful contribution is a report from another Mac model: open an issue with the model (`sysctl -n hw.model`), the macOS version, what works, and the log from `~/Library/Application Support/SteadyStrip/detect.txt`.

To work on the code:

```bash
cc -o /tmp/core_test tests/core_test.c && /tmp/core_test   # logic, runs anywhere
./build.sh                                                 # builds build/SteadyStrip.app
```

Before changing what is sent to the device, read [How it works](docs/HOW-IT-WORKS.md). Never open the `0xff00` interface: it is the keyboard backlight. Any setting the app changes must be restored when it quits.
