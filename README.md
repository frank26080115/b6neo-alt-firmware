# B6neo-alt-firmware

Alternative firmware for the original SkyRC B6neo. (not the B6neo+ or B6neo-2)

![](docs/pics/splash.gif)

## Added New Features

- Redesigned main dashboard display, shows cell voltages

![](docs/pics/dashboard.jpg)

- Smoke Stopper Mode, with an instant cutoff and soft-start for in-rush
- A way to manually perform a battery internal resistance test
- A more comprehensive discharge mode, including battery-killer
- Way better number selection that actually makes sense
- Fixed USB-PD unreliability
- Fixed discharge current regulation not working
- Self-tests that warns user if the charger might have a dangerous internal hardware fault
- Factory calibration wizard made to work with cheap equipment, more hacker friendly
- USB command line interface
- Data logging over USB
- Mini game

And this is now open source so if you wanna add your own features, go nuts.

See the [bug fixes](docs/other-fw-engineering-notes.md#bug-fixes) for changes to
charger protection, settings, and the display.

## Games

The charger firmware has a hidden mini-game, to encourage people to supervise their batteries during charging.

![](docs/pics/minigame.webp)

I also made a port of the game [Anarch](https://drummyfish.gitlab.io/anarch/) to the charger, but it can't be a battery charger while running this.

![](docs/pics/anarch.webp)

## Flash

Run `build.bat` to build the charger or `build-sfg.bat` to build Anarch.

Hold **Up (+) and Down (−)** while powering on the B6neo to enter the stock bootloader. From the charger firmware, you can also select **System Upgrade** in the **System Setting** menu and confirm.

![](docs/pics/flashbootloader.jpg)

Connect the B6neo to the PC over USB and run the uploader.

```powershell
python tools/flash.py build/b6neo.bin
```

## Documentation

- [Build, flash, and engineering notes](docs/other-fw-engineering-notes.md)
- [USB console and testing commands](docs/usb-testing-commands.md)
- [USB telemetry format](docs/usb-telemetry.md)
- [Calibration procedures and coefficients](docs/calibration-procedure.md)
- [Anarch game firmware](docs/sfg-b6neo.md)
