# DipStick Lite 0.19-choke

**For the 2.8" NanoVNA-H only. Do not flash these files on an H4.**

An unofficial test build of DipStick Lite 0.19 with a **Choke Test** added. It measures the common-mode impedance of a choke through PORT 1 and PORT 2. DipStick is by HamRadioDude (Dude Tested); please report Choke Test problems here, not to the main project.

## Files

Tap a file name to download it.

| File | What it is |
| --- | --- |
| [NanoVNA-H_DipStick-Lite-0.19-choke.bin](https://github.com/ByteViper/NanoVNA-DipStick/raw/lite-0.19-choke/choke-test/NanoVNA-H_DipStick-Lite-0.19-choke.bin) | Standard Lite |
| [NanoVNA-H_DipStick-Lite-0.19-choke-smith.bin](https://github.com/ByteViper/NanoVNA-DipStick/raw/lite-0.19-choke/choke-test/NanoVNA-H_DipStick-Lite-0.19-choke-smith.bin) | Smith chart, no SD card |

## Using the Choke Test

1. Pick a range and press NEXT.
2. Join PORT 1 to PORT 2 with a thru adapter or short cable. Press MEASURE.
3. Tie the coax center and shield together at each end of the choke. Connect one end to the PORT 1 center pin and the other to PORT 2. If you use clip leads, join the two ground clips to each other and keep them off the choke. Press MEASURE.

It shows the peak impedance and its frequency, R and X, S21, and the span above 500 ohms. No calibration is needed.

## Tested so far

![Choke Test screens, hookup and result](NanoVNA_choke_test_photos_cropped.jpg)

- Run on one 2.8" H: a coax-on-toroid choke read 4.12 k ohm at 3.9 MHz, and above 500 ohms from below 1 MHz to 24.5 MHz.
- The project's simulator tests pass.
- Not yet compared with another analyzer. Reports are welcome.

## Limits

- Above 10 k ohms it reads "at least", because S21 is near the noise floor.
- About 2 KB of flash is left in the standard build.

## Install

Back up your calibration first. In DFU mode:

    dfu-util -d 0483:df11 -a 0 -s 0x08000000:leave -D <file>.bin

## SHA-256

    78797cce0879daa1a55fdc2d86fea3956321cee6a8943366d22238bd65b5a258  NanoVNA-H_DipStick-Lite-0.19-choke-smith.bin
    b286a0bd65415b27b408751af2ebd3a75d9da6e6f92390f27dd7d0ca38b8e72c  NanoVNA-H_DipStick-Lite-0.19-choke.bin
