# Saturn 48

An emulator of HP 48G-series calculator hardware for 64-bit Windows 10/11.

- Build or download `Saturn48.exe` and run it. On first run it looks for the firmware (`gxrom-r.zip`) in its own folder and in Downloads, and offers to download it if it isn't there.
- Your calculator's memory and settings are saved in `%APPDATA%\Saturn48`. Delete that folder to start again.
- Keyboard guide: Help > Keyboard guide.

## Not emulated
Infrared and serial connections (printer, calculator-to-calculator, Kermit) and plug-in cards.
Use File > Load / Save to move programs in and out.

## Building
`pip install ziglang`, then `cd src && sh build.sh`.

## Testing
The function tests need your own copy of the firmware:

    cc -O2 -w tests/functions.c src/engine.c -o functions
    ./functions path/to/gxrom-r

## Licence
GNU GPL, version 2 or later; see LICENSE. The CPU decoder in `src/saturn_cpu.inc` is adapted from
x48 (Eddie C. Dost, G. Allen Morris III) and x48ng 0.51.2 (Gwenhael Le Moine,
https://github.com/gwenhael-le-moine/x48ng). Modified December 2026.
Not made or endorsed by HP. The HP firmware is not included.
