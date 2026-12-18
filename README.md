# Nixie retro clock

English | [Русский](README.ru.md)

[![CI](https://github.com/navoff/nixie/actions/workflows/ci.yml/badge.svg)](https://github.com/navoff/nixie/actions/workflows/ci.yml)

![Nixie clock in the Arch case with a blinking separator and moving green backlight](docs/images/nixie-clock-arch.gif)

![Nixie clock with four IN-14 tubes and green backlight](docs/images/nixie-clock.png)

A desk clock on four IN-14 nixie tubes driven by an STM32F100 microcontroller. This repository
holds the firmware, KiCad schematics and boards for the clock and tube adapters, an assembly
drawing and a [3D-printable Arch case](#3d-printable-arch-case).

The firmware shows the time from the on-chip RTC on multiplexed tubes, blinks or holds the
separator dot, runs backlight effects on four LEDs under the tubes and lets you set the time with
two buttons. The backlight effect and the dot mode survive power cycles in internal flash.

## Hardware

Board `retro_clock_rev_002`, the only one the firmware supports:

- MCU: STM32F100C6, 32 KB of flash and 4 KB of RAM; the firmware with its settings uses all
  32 KB. The core runs from the internal 8 MHz HSI oscillator; the board has no HSE crystal.
- RTC: 32.768 kHz crystal and a CR2032 holder that keeps the clock running without power.
- Tubes: four IN-14 on adapter boards, multiplexed: anodes switched by MMBTA42/MMBTA92 pairs,
  cathodes by ULN2003A. Adapters for IN-8 and IN-8-2 are in `sch/` as well.
- High voltage for the anodes comes from an MC33063-based boost converter with an IRFR320
  switch. Do not touch the board while it is powered.
- Bluetooth: HC-06 module on USART1.
- Two buttons, four backlight LEDs, two status LEDs, SWD header.

## Controls

The buttons are `BTN1` (MODE) and `BTN2` (SELECT) on the schematic. A long press is one second.

| State | Action | Result |
|---|---|---|
| Clock | long MODE | enter time setting, minute units blink |
| Clock | long SELECT | next backlight effect |
| Time setting | click MODE | move to the next position: minute units, minute tens, hour units, hour tens, separator dot |
| Time setting | click SELECT | increment the blinking digit |
| Time setting | click SELECT on the dot | next dot mode, back to the clock without saving the digits |
| Time setting | long MODE | save the time with seconds set to zero if a digit was changed, back to the clock |
| Time setting | long SELECT | tube test |
| Tube test | any click | stop the test |

The tube test lights every digit of every tube in turn for half a second, 20 seconds in total,
then returns to the clock.

Separator dot modes: blinking (on for 200 ms every second, the default), always on, off.

Backlight effects, in the order long SELECT walks through them:

1. Off.
2. Wave: the LEDs pulse one by one from the fourth to the first, pause, then from the first to
   the fourth. Default.
3. Run: the LEDs pulse one by one from the first to the fourth, then a 2 second pause.
4. Breathe: all four LEDs slowly brighten and dim, once every 15 seconds.
5. Dim: all four LEDs stay on at the lowest brightness.

Except in "Off", the LEDs glow at the lowest brightness between pulses. The status LED `LED1`
flashes once a second while the main loop runs.

## Bluetooth

The firmware resets the HC-06 after power-up and then sends `AT` every two seconds to check that
the module answers. It does not accept any commands yet: the link is a placeholder for a future
phone app. The module name and PIN are set once over AT commands, outside of this firmware.

## Repository layout

| Path | Contents |
|---|---|
| `src/application/` | Firmware: clock logic, tubes, buttons, backlight, Bluetooth, settings |
| `src/application/configs/` | Board configuration: pin assignment and enabled peripherals |
| `src/system/stm32f1xx/` | Startup code, `SystemInit`, exception handlers, linker script |
| `src/hal/` | Submodule [stm32-like-hal](https://github.com/navoff/stm32-like-hal): drivers, NVRAM, fw_info |
| `prj/cmake/` | CMake project, presets and `build_all.sh` |
| `prj/fix_format.sh` | clang-format over the firmware sources |
| `sch/` | KiCad schematics and boards, PDFs and `make_pdfs.sh` that rebuilds them |
| [`mechanical/cases/`](mechanical/cases/) | Ready-to-print STL files and STEP assemblies |
| [`mechanical/enclosure/`](mechanical/enclosure/) | Python scripts that read the board layout and generate the case |
| `.vscode/` | Build, flash and debug tasks for VS Code |

## Schematics and boards

KiCad 10 projects in `sch/`, one directory per board:

- `sch/retro_clock_rev_002/` - the clock main board.
- `sch/adapter_IN14_rev_102/`, `sch/adapter_IN8_rev_102/`, `sch/adapter_IN8-2_rev_102/` - tube
  adapters, one per tube type.
- `sch/lib/` - the shared `nixie` library: symbols in `nixie.kicad_sym` and footprints in
  `nixie.pretty/`, connected through `sym-lib-table` and `fp-lib-table`.
- `sch/nixie_schematics.pdf` - all schematics in one file.
- `sch/retro_clock_rev_002_assembly.pdf` - assembly drawing of the main board: part placement
  with reference designators and the parts list.

Run `sch/make_pdfs.sh` after editing a schematic or the main board; it rebuilds both PDFs. It
needs `kicad-cli`, `pdfunite` from poppler-utils, and a Python with the KiCad `pcbnew` module and
reportlab (`KICAD_PYTHON`, `/usr/bin/python3` by default). The drawing is the F.Fab and Edge.Cuts
layers with the board title block: every footprint carries its reference designator as
`${REFERENCE}` text on the fab layer. The parts list page comes from `sch/tools/parts_list.py`.

## 3D-printable Arch case

| Variant | Fasteners |
|---|---|
| [Arch Direct](mechanical/cases/arch-direct/) | M3 screws thread directly into the plastic. |
| [Arch Inserts](mechanical/cases/arch-inserts/) | Use 10 M3 brass heat-set inserts, 4 mm outside diameter and 5 mm long. |

Print one of each part from the directory for your chosen variant.

- `tray.stl` - base
- `hood.stl` - cover
- `frame.stl` - arch

| Button head screws | Arch Direct | Arch Inserts |
|---|---|---|
| Board (4) | M3 × 10 mm | M3 × 6 mm |
| Arch (2) | M3 × 10 mm | M3 × 10 mm |
| Case halves (4) | M3 × 16 mm | M3 × 16 mm |

Open `case.step` to view the assembly.

### How to generate the models

1. Go to the repository root.
2. Extract the board dimensions using Python with KiCad 10's `pcbnew` module and Matplotlib.

   ```sh
   /usr/bin/python3 mechanical/enclosure/extract_layout.py
   ```

3. In a Python environment with CadQuery 2.5.2, run the command for your chosen variant.

   ```sh
   python3 mechanical/enclosure/case.py             # Arch Direct
   python3 mechanical/enclosure/case.py --inserts   # Arch Inserts
   ```

4. Find the models in `output/arch-direct/` or `output/arch-inserts/`.

## Building

Requirements:

- `arm-none-eabi-gcc` 10 or newer
- CMake 3.21 or newer, Ninja
- Python 3, for the CRC step after linking
- OpenOCD, for flashing
- clang-format 20, for `prj/fix_format.sh`

```sh
git clone --recurse-submodules https://github.com/navoff/nixie.git
cd nixie/prj/cmake
cmake --preset retro_clock_rev002 -DFW_VERSION=my-build
cmake --build --preset retro_clock_rev002_release   # or retro_clock_rev002_debug
```

Run `git submodule update --init` if the repository was cloned without submodules.

The output goes to `prj/cmake/build/retro_clock_rev002/<Debug|Release>/`: `nixie` (ELF),
`nixie.hex` and `nixie.bin`; `nixie.map` is next to the configuration directories.

The image ends with the hal `fw_info` structure: platform name, board type, version string and
CRC-32 of the whole image. The post-build step stamps the CRC into all three files. The version
string comes from `-DFW_VERSION` at configure time, with `.debug` appended in Debug; without it
the image says `undefined`.

`prj/cmake/build_all.sh` rebuilds every preset from scratch. It takes the version from the
`FW_VERSION` environment variable, or from `git describe --tags --always --dirty` if it is not
set.

The code follows the hal style (`.clang-format` in the root, see the hal
[CONTRIBUTING](https://github.com/navoff/stm32-like-hal/blob/master/CONTRIBUTING.md)).
`prj/fix_format.sh` formats all firmware sources except `src/hal/` and `src/system/`;
`prj/fix_format.sh --check` only reports files that need formatting.

## Flashing and debugging

The board has an SWD header. The commands below use the author's CMSIS-DAP adapter
(VID:PID `0xc251:0xf001`); for another adapter replace the first four `-c` options with its
interface file, for example `-f interface/stlink.cfg`.

```sh
openocd -c "adapter driver cmsis-dap" -c "cmsis_dap_vid_pid 0xc251 0xf001" \
  -c "cmsis_dap_backend hid" -c "transport select swd" -c "adapter speed 1000" \
  -f target/stm32f1x.cfg \
  -c "program prj/cmake/build/retro_clock_rev002/Release/nixie verify reset exit"
```

In VS Code (extensions CMake Tools and Cortex-Debug) the tasks "Flash: Debug with OpenOCD
(CMSIS-DAP)" and "Flash: Release with OpenOCD (CMSIS-DAP)" build and flash, and
`.vscode/launch.json` has launch and attach configurations. `.vscode/settings.json` points to
`/usr/local/bin/openocd` and `/usr/bin` for the toolchain; adjust the paths for your system.

The firmware disables JTAG and keeps SWD: PA15, PB3 and PB4 drive tube cathodes.

## Pin assignment, rev002

From `src/application/configs/config_retro_clock_rev002.h`.

| Function | Pins |
|---|---|
| Tube anodes 1-4 (minute units to hour tens) | PA12, PA9, PB0, PA6 |
| Cathodes, digits 0-9 | PB3, PA15, PB10, PB11, PB12, PB13, PB14, PB15, PA8, PB4 |
| Separator dot | PB2 |
| Backlight LEDs 1-4 | PA11, PA10, PB1, PA7 (software PWM on TIM2) |
| Status LEDs 1-2 | PA3, PA4 |
| Buttons MODE, SELECT | PA2, PA1 (pull-up, active low) |
| USART1 TX, RX to HC-06; HC-06 reset | PB6, PB7 (remap, 9600 baud, RX over DMA1 channel 5); PB5 |
| SWD | PA13, PA14 |

Flash map, within the 32 KB the linker script uses: application from `0x08000000`, the 128-byte
`fw_info` at `0x08006F80`, settings in the 4 KB from `0x08007000`.

## Licenses

- Firmware (`src/application/`, `prj/`, `.vscode/`): MIT, see `LICENSE`.
- Schematics, boards and the KiCad library in `sch/`: CERN-OHL-P-2.0, see `LICENSE-HARDWARE`.
- `src/hal/` is a separate repository under MIT with ST vendor code inside, see its README.
- ST files in `src/system/stm32f1xx/` keep the terms in their headers: `system_stm32f10x.c/.h`
  and `stm32f10x_it.c/.h` come from the Standard Peripheral Library 3.5.0,
  `startup_stm32f100c6tx.s` and `stm32f100c6.ld` (BSD-3-Clause) from STM32CubeIDE.
