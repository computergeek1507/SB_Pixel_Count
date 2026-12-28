# Copyright and Disclaimer
Copyright: Scott Hanson

This documentation describes Open Hardware and is licensed under the CERN Open Hardware License Version 2 - Strongly Reciprocal. (CERN-OHL-S)

You may redistribute and modify this documentation under the terms of the CERN OHL-S-v2 (https://ohwr.org/cern_ohl_s_v2.txt). This documentation is distributed WITHOUT ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING OF MERCHANTABILITY, SATISFACTORY QUALITY AND FITNESS FOR A PARTICULAR PURPOSE. Please see the CERN OHL v2-S for applicable conditions

**Under CERN OHL-S-v2, derivative work must be publicly released as defined in subsection 3.3**

# SB Pixel Count

[![Compile Sketch](https://github.com/computergeek1507/SB_Pixel_Count/actions/workflows/compile.yml/badge.svg)](https://github.com/computergeek1507/SB_Pixel_Count/actions/workflows/compile.yml)
[![DRC Files](https://github.com/computergeek1507/SB_Pixel_Count/actions/workflows/drc.yml/badge.svg)](https://github.com/computergeek1507/SB_Pixel_Count/actions/workflows/drc.yml)

SB Pixel Count is a 'pocket' Pixel Counter. The original (V1) board uses a Waveshare RP2040-Tiny Development Board.  All the design files are open source and available on github.

To order PCBs upload the ["GERBER-SB_Pixel_Count.zip"](https://github.com/computergeek1507/SB_Pixel_Count/raw/main/V1/PCB/jlcpcb/production_files/GERBER-SB_Pixel_Count.zip) file in the "V1\PCB\jlcpcb\production_files" folder to jlcpcb.com. Use the "BOM-SB_Pixel_Count.csv" for the JLC Assembly BOM and "CPL-SB_Pixel_Count.csv" as the footprint placement file.

## Assembly

The raw PCB's from JLC will be missing the RP2040-Tiny, OLED, Push Button and PigTails. These parts need to be soldered manually. The case is designed for flat pigtails.

Print the case out of PETG with 0.1mm layer height. Use #2-56 3/8" machine screws for case.

## Board Variants

This repo tracks a few PCB/firmware revisions side by side. `Firmware/SB_Pixel_Count/BoardConfig.h` selects the pin mapping for each via a build flag (`VERSION1`/`VERSION2`/`VERSION3`); the default is `VERSION2`.

| Variant | Folder | MCU module | Firmware | Interactive BOM | Notes |
| --- | --- | --- | --- | --- | --- |
| V1 (Original) | [`V1/`](https://github.com/computergeek1507/SB_Pixel_Count/tree/main/V1) | Waveshare RP2040-Tiny | `VERSION1` | [Open](https://computergeek1507.github.io/SB_Pixel_Count/V1/PCB/bom/ibom.html) | The board described above. |
| V2 | [`V2/`](https://github.com/computergeek1507/SB_Pixel_Count/tree/main/V2) | Seeed XIAO RP2040 | `VERSION2` (default) | [Open](https://computergeek1507.github.io/SB_Pixel_Count/V2/PCB/bom/ibom.html) | Standard redesign around the XIAO RP2040 module - firmware updates over USB (drag-and-drop UF2), no external programmer needed. |
| V2 Lite | [`V2 Lite/`](https://github.com/computergeek1507/SB_Pixel_Count/tree/main/V2%20Lite) | ATtiny1614 (megaTinyCore) | [`Firmware/ATtiny1614_Count/`](https://github.com/computergeek1507/SB_Pixel_Count/tree/main/Firmware/ATtiny1614_Count) | [Open](https://computergeek1507.github.io/SB_Pixel_Count/V2%20Lite/PCB/bom/ibom.html) | Cost-reduced BOM built around a bare ATtiny1614 instead of a RP2040 module; trades USB firmware updates for a UPDI programmer requirement. Uses FAB_LED/SSD1306Ascii instead of the Adafruit libraries to fit in 16KB flash / 2KB RAM. Shares the same case as V2 (`V2/Case/` and `V2 Lite/Case/` are the same design). |
| V3 Pro | [`V3 Pro/`](https://github.com/computergeek1507/SB_Pixel_Count/tree/main/V3%20Pro) | Seeed XIAO RP2040 | `VERSION3` | [Open](https://computergeek1507.github.io/SB_Pixel_Count/V3%20Pro/PCB/bom/ibom.html) | Adds a second button and a microSD card slot, for testing xLights models from the card or, as a build option, playing back xLights FSEQ sequences on the strip. See [V3 Pro SD card](#v3-pro-sd-card). |

Each variant folder that has its own `PCB/` directory also has its own `jlcpcb/production_files` gerbers/BOM/CPL for ordering that specific board.

## Model Test Mode

The RP2040 firmware (V1, V2, V3 Pro) can show static red/green/blue bars on a prop, mapped through its xLights custom model, to check that the pixels are in the right holes.

**Using it**

- Hold the button about 2 seconds to open the model list. Releasing earlier, when the screen says "Release: Count", recounts the pixels.
- In the list: tap for the next model, hold to start the test. "Exit" at the end of the list returns to the normal modes.
- In the test: tap to switch between vertical and horizontal bars, hold to go back to the list.

The default V3 Pro build is different: tap button B to open the list, and holding button A only recounts the pixels. Once the list is open, either button works. The FSEQ player build uses the 2 second hold on button A as above.

**Adding models**

In xLights, export the model as a `.xmodel` file. It must be a custom model; for a matrix, tree, etc. use "Export as Custom xLights Model".

On the V3 Pro (default build), copy the file to the root of the SD card (up to 64 models). Models on the card are listed first, by file name, followed by the ones built into the firmware. If a file holds several models, the first custom model is used.

For the V2, the [model builder page](https://computergeek1507.github.io/SB_Pixel_Count/model-builder/) makes a `.uf2` with your models in it, with nothing to install. It runs in the browser and adds the models to `V2/Firmware/SB_Pixel_Count.ino.uf2`, so update that file when the firmware changes. The models replace the built-in ones and stay on the board through later firmware updates.

To compile models into the firmware instead, which works on every board:

1. Put the file in `Firmware/Models/` and delete any models you don't want listed.
2. Run `python Firmware/tools/xmodel2header.py` (Python 3, no extra packages) to regenerate `ModelData.h`.
3. Rebuild and flash the firmware.

## V3 Pro SD card

The SD card and button B do one of two jobs, chosen when the firmware is built:

| Build | Flags | SD card and button B |
| --- | --- | --- |
| Model tester (default) | `-DVERSION3` | Test `.xmodel` files from the card, see [Model Test Mode](#model-test-mode). |
| FSEQ player | `-DVERSION3 -DSD_FSEQ_PLAYER` | Browse and play uncompressed `.fseq` files from the card. With no card, button B opens the list of built-in models. |

In the Arduino IDE, uncomment `VERSION3`, and `SD_FSEQ_PLAYER` for the FSEQ player, in `Firmware/SB_Pixel_Count/BoardConfig.h`.

## [Video of SB Pixel Count](https://youtu.be/7ThN9TBFA-g)

## [Part BOM](https://github.com/computergeek1507/SB_Pixel_Count/raw/main/V1/PCB/SB_Pixel_Count_BOM.ods)

![Image of SB Pixel Count](https://github.com/computergeek1507/SB_Pixel_Count/raw/main/PXL_20240302_150726946.jpg)

![Image of SB Pixel Count](https://github.com/computergeek1507/SB_Pixel_Count/raw/main/V1/Case/Case.bmp)

![Image of SB Pixel Count](https://github.com/computergeek1507/SB_Pixel_Count/raw/main/V1/PCB/SB_Pixel_Count.png)
