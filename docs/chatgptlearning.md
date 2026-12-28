# Project Learning Notes

This file collects the project facts and implementation lessons learned while
reviewing and updating `evkbmimxrt1170_lvgl_guider_cm7`. It describes the
working tree in this project directory. Hardware behavior still needs to be
confirmed on the EVKB and RK055 display.

## 1. Project identity

- MCUXpresso IDE project: `evkbmimxrt1170_lvgl_guider_cm7`.
- Board: MIMXRT1170-EVKB, running the Cortex-M7 application on MIMXRT1176.
- UI library: LVGL 8.3.2 with GUI Guider generated screens.
- Display panel named by the project owner: RK055HDMIPI4MA0.
- The project selects `DEMO_PANEL_RK055MHD091` in `board/display_support.h`.
- Panel interface: MIPI DSI through the EVKB MIPI LCD connector, documented
  by the project as J48. It is not the Raspberry Pi DSI connection.
- The code also contains FlexCAN3, PIT, RTC, touch-panel, and NXP display
  support. Presence of a driver does not mean the active application starts it.

## 2. Hardware and display model

The RK055 panel path is configured as a native portrait framebuffer of
720x1280 pixels in `board/display_support.h`. The generated gauge screens use
an 800x480 logical landscape canvas. `board/lvgl_support.c` transforms that
canvas when flushing the LVGL draw buffer: it scales, rotates, and centers the
landscape content in the portrait framebuffer. This means generated widget
coordinates remain in the 800x480 coordinate system; they are not direct
panel-pixel coordinates.

For touch input, `DEMO_ReadTouch()` must invert the exact flush transform.
Scaling touch points only by the panel's full width/height gives incorrect
logical coordinates, especially in the letterboxed portrait view. The current
touch mapping derives the same viewport dimensions and offset as the display
flush, then maps panel coordinates back to logical x/y.

The display path is implemented mainly in:

- `board/display_support.h` — panel selection, native resolution, pixel format.
- `board/display_support.c` — display controller, panel, and DSI setup.
- `board/lvgl_support.c` — LVGL display driver, framebuffer flush, rotation,
  touch input, and logical coordinate mapping.
- `board/pin_mux.c` — MIPI and touch I/O mux configuration.

## 3. GT911 touch connection and initialization

The LVGL input device uses the GT911 driver. In the current board support:

- Touch I2C uses LPI2C5.
- SCL and SDA are muxed on GPIO_LPSR_05 and GPIO_LPSR_04 respectively.
- Touch reset uses GPIO9_IO00 on GPIO_AD_01.
- Touch interrupt uses GPIO8_IO31 on GPIO_AD_00.
- The configured GT911 I2C address mode is mode 0 and one touch point is read.

`main()` calls the panel I2C clock/pin setup and `lv_port_indev_init()`. If
`GT911_Init()` fails, the firmware now logs the failure and skips registering
the LVGL input device instead of stopping in an assertion. In that case the
display may render normally but no touch button can work. A visible gauge page
with no response to taps points toward touch initialization, wiring, or
coordinate mapping. A blank/white display points toward the display or screen
startup path instead.

`utilities/fsl_assert.c` implements the SDK assertion trap. A debugger stopped
in `__assert_func()` is showing where the assertion halts, not necessarily the
original bad condition. Inspect the caller and the assertion message/call stack.
The application previously asserted on GT911 initialization failure; that
failure path was changed to a diagnostic and input-disabled fallback.

## 4. Startup and runtime flow

The current active path in `source/lvgl_guider.c` is approximately:

1. Configure the MPU, boot clocks, and reset the display slice.
2. Configure UART, touch I2C, and MIPI panel pins and initialize touch I2C.
3. Set up the LVGL tick, LVGL core, display driver, and optional touch input.
4. Start PIT channels and initialize the software RTC support.
5. Build the generated screens with `setup_ui()`.
6. Initialize the cluster model, render initial values, and create UI events.
7. Load `guider_ui.screen_drawing` and service `lv_task_handler()` forever.

The active main loop does not call the old repeated drawing/menu/rider demo
sequence. Older animation and screen routines remain in the source tree. The
current UI is event driven, with a small LVGL animation for the RPM arc. PIT
interrupts are still initialized, but the active manual gauge controls do not
depend on the old PIT-based value sweep.

The existing FlexCAN3 driver source is not initialized in the active `main()`
path. Current speed and RPM therefore come from touch actions, not CAN. The
implementation plan's CAN decode items are proposals, not completed features.

## 5. Active UI behavior

The primary screen is `screen_drawing`, an 800x480 LVGL GUI Guider screen. Its
large speed and RPM labels and the visual cluster art are generated in
`generated/setup_scr_screen_drawing.c`.

Controls added at runtime in `generated/events_init.c`:

- Speed `−` and `+` buttons.
- RPM `−` and `+` buttons.
- **MENU**, opening a panel with Dashboard, Rider Information, Options, and
  Close actions.
- **OPTIONS**, opening speed-unit and reset actions.
- Rider Information screen has a Back to Dashboard button.
- Options toggles displayed speed between km/h and mph and resets speed/RPM to
  their initial values.

The initial model state is 65 km/h and 5,000 RPM. The RPM label displays
hundreds of RPM, so it shows `50` for 5,000 RPM. The RPM arc is animated when
the model RPM changes. Speed is stored in km/h and capped at 180 km/h; RPM is
stored in RPM and capped at 18,000.

## 6. UI architecture

The active gauge path now separates three responsibilities:

### Model — `source/cluster_model.c` and `.h`

`cluster_data_t` holds speed, RPM, gear, fuel percent, battery percent, engine
temperature, and speed-unit selection. The model owns initial values, bounds,
unit toggling, and gauge reset. It does not call LVGL.

### View — `source/cluster_view.c` and `.h`

`cluster_view_render()` reads the model and writes the speed/RPM LVGL labels and
speed unit label. It is the active model-to-widget boundary.

### Animation — `source/cluster_animation.c` and `.h`

`cluster_animation_set_rpm()` animates the central arc. The arc is a visual
representation; the exact RPM remains in the model.

### Input and navigation — `generated/events_init.c`

Button callbacks dispatch actions to model/view functions and switch between
the gauge and Rider Information screens. The overlays are created once under
the drawing screen and hidden until opened.

The architecture is currently single-threaded. Model writes and LVGL rendering
occur in the main LVGL event path. If CAN or an RTOS task is connected later,
pass validated values to the UI thread via a queue or another synchronization
mechanism rather than changing LVGL widgets from an interrupt/task context.

## 7. Other project subsystems

### CAN

CAN code is in `source/FlexCan_3.c` and related files. The project notes
describe CAN3, a receive example ID `0x321`, transmit ID `0x123`, and standard
8-byte frames. The exact deployed protocol, baud rate, bit layout, scaling,
and endianness must be confirmed before binding real vehicle values. No DBC
decoder, stale-data timeout, or signal-quality model is currently connected to
the gauges.

### PIT and RTC

`source/lvgl_guider.c` configures PIT channels and the RTC-related helpers.
Legacy demo routines use PIT flags/counters. The active gauge value controls
are manual, and the broader older animation paths should not be re-enabled
without checking their blocking behavior and data ownership.

### FreeRTOS

FreeRTOS includes and task code are present, but scheduler startup is commented
out in the active application. The current runtime is a bare-metal loop that
calls the LVGL task handler.

## 8. Build configuration lessons

- `.cproject` is the source of MCUXpresso Debug and Release compiler settings.
- `-ffreestanding` was removed from both C compiler “Other flags” entries
  because the project uses standard headers and Newlib; the IDE warning was
  about mixing that hosted library environment with the freestanding flag.
- `-fno-builtin` remains a separate compiler option and does not mean the same
  thing as `-ffreestanding`.
- The `board` compiler include path uses `${ProjDirPath}/board`, resolving from
  the physical project directory when the Eclipse workspace location differs.
- New `.c` files under `source/` need MCUXpresso to refresh/regenerate build
  metadata. Clean the project after source or `.cproject` changes.
- `Debug/` and `Release/` contain generated build output and can retain old
  paths/flags until regenerated. Do not treat old generated makefiles as the
  authoritative project settings.
- The project uses `LV_FONT_MONTSERRAT_12=1` and `LV_FONT_MONTSERRAT_24=0` in
  `source/lv_conf.h`; code referencing the disabled 24 px built-in font fails
  to compile. The touch controls use the enabled 12 px font.
- The project can be launched with its J-Link or LinkServer debug launch files.

## 9. Common failure interpretation

| Symptom | What it tells us | First check |
|---|---|---|
| Stop in `__assert_func()` | Some assertion fired; this is the SDK trap | Call stack and printed assertion source/condition |
| `Touch IC initialization failed` | GT911 was not detected/configured | Connector/cable, touch I2C mux/clock, reset/interrupt mux |
| Gauge screen visible, taps do nothing | Display/UI are running; input path remains suspect | Touch init log and coordinate transform |
| White/blank screen | Display/startup path may not be rendering the gauge | Active screen load and panel/display init diagnostics |
| `arm-none-eabi-gdb ... terminated, exit value: 0` | GDB exited; this alone says nothing about the panel | IDE console lines before termination and target state |
| `lv_font_montserrat_24 undeclared` | Built-in font is disabled in this configuration | Use enabled `lv_font_montserrat_12` or enable/link desired font |
| Include path `.../board` not found | Eclipse path did not resolve to the project folder | Confirm `board/` exists and refresh/clean project metadata |

## 10. Known limits and next work

- The new architecture and menus have not been built or verified on the board
  in this documentation update.
- The menu/options screen is touch driven; it cannot be used if GT911 init
  fails.
- CAN is not wired into the model. Add real signal decoding, validation,
  timeout/data-age state, and a defined update boundary before using it.
- Model fields for fuel, battery, gear, and temperature are currently data
  structure placeholders; the active UI does not bind every field yet.
- The generated UI and event files may be overwritten if regenerated in GUI
  Guider; preserve/reapply custom event wiring as needed.
- The older demo code still contains counters, simulations, and screen loops.
  Keep it out of the active main path until it is refactored or explicitly
  needed.
- Verify the portrait scaling, button placement, GT911 touch rotation, unit
  behavior, and Rider screen return on the real RK055 panel.

## 11. Source map

| Area | Main files |
|---|---|
| Startup and application loop | `source/lvgl_guider.c` |
| Generated screen tree | `generated/gui_guider.c`, `generated/setup_scr_*.c` |
| Runtime click handlers/overlays | `generated/events_init.c` |
| Cluster state and actions | `source/cluster_model.c`, `source/cluster_model.h` |
| Model-to-widget rendering | `source/cluster_view.c`, `source/cluster_view.h` |
| RPM arc animation | `source/cluster_animation.c`, `source/cluster_animation.h` |
| Legacy speed/RPM helpers | `source/drawing_speed_RPM.c`, `source/drawing_speed_RPM.h` |
| Display and GT911 | `board/lvgl_support.c`, `board/display_support.c` |
| Panel and touch pin mux | `board/pin_mux.c` |
| Board I2C controller | `board/board.c`, `board/board.h` |
| Compiler/build settings | `.cproject`, `.project`, `.settings/` |
| CAN driver | `source/FlexCan_3.c`, related CAN files |

## 12. Documentation status

- [`about.md`](about.md) is the concise project guide.
- [`working.md`](working.md) tracks recent edits and verification state.
- This file is the broader project learning/reference document.
- `implementation_plan.md` lives at the project root and is a proposed work
  plan. Confirm its statements against current code before treating them as
  implemented behavior.
