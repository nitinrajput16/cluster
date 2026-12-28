# Working Notes

## Project

MCUXpresso project: `evkbmimxrt1170_lvgl_guider_cm7` for the MIMXRT1170-EVKB,
using the RK055HDMIPI4MA0 on the MIPI LCD connector. LVGL is version 8.3.2.

## Current GUI behavior

- Startup loads `screen_drawing` directly and stays on that screen.
- The LVGL main loop continues to call `lv_task_handler()` so touch events and
  redraws are processed.
- Four large touch buttons control speed and RPM. Speed changes by one in the
  selected unit; RPM changes by 100 RPM (the number on screen is hundreds of
  RPM).
- Speed is stored in km/h and capped at 180 km/h; RPM is capped at 18,000.
  Initial values are 65 km/h and 5,000 RPM.
- The Menu button opens Dashboard, Rider Information, and Options. Options
  toggles speed units or resets gauges. RPM changes animate the central arc.
- GT911 touch initialization and LPI2C5 pin/clock configuration are enabled
  for the MIPI panel.

## Files changed for the touch-controlled gauge

- `../source/lvgl_guider.c` — initializes touch and loads the gauge directly.
- `../generated/events_init.c` — adds touch-sized speed and RPM buttons and
  their click callbacks.
- `../source/drawing_speed_RPM.c` — adds bounded gauge value setters.
- `../source/drawing_speed_RPM.h` — declares the value setters.
- `../board/pin_mux.c` — enables the touch I2C pin mux for this panel.

The current model/view/menu work also changes:

- `../source/cluster_model.c` and `.h` — owns gauge values and unit/reset
  operations.
- `../source/cluster_view.c` and `.h` — renders the model into LVGL widgets.
- `../source/cluster_animation.c` and `.h` — animates RPM arc movement.
- `../generated/events_init.c` — provides gauge, menu, and options actions.
- `../source/lvgl_guider.c` — initializes the model and renders the first view.

## GCC freestanding warning

The IDE warning reported `-ffreestanding` under **MCU C Compiler →
Miscellaneous → Other flags**. This project includes standard C headers and
uses the Newlib C runtime, so its application build is not configured as a
freestanding environment. Removed `-ffreestanding` from both Debug and Release
C compiler flag values in the project `.cproject` file. The remaining options
include `-fno-builtin`; it does not declare a freestanding environment.

MCUXpresso may need a clean/rebuild after importing the changed project
settings. Generated `Debug/` command files are build output and may continue to
show old flags until the IDE regenerates them. The source project settings are
the authoritative configuration.

## Board include path warning

The board directory exists at the project root. Updated the Debug and Release
C compiler include entries from `${workspace_loc:/${ProjName}/board}` to
`${ProjDirPath}/board`, so the include resolves from the physical project
directory even when the project is imported from a location outside the
workspace directory. The current project uses `board.h` and other headers from
this folder, so the include entry is required.

## Build error: unavailable button font

The reported `lv_font_montserrat_24` error came from the new touch button code.
This project disables the built-in 24 px Montserrat font and enables the 12 px
font in `source/lv_conf.h`. Updated the button label style to use
`lv_font_montserrat_12`, which is enabled and declared by this LVGL
configuration.

## Startup stop in `utilities/fsl_assert.c`

The debugger location `__assert_func()` in `fsl_assert.c` is the SDK's
intentional breakpoint loop after an assertion; it is not itself the failing
condition. The application touch path had an `assert(false)` when `GT911_Init()`
failed. Added the MIPI connector's GT911 interrupt/reset GPIO muxes and changed
touch initialization to return failure and leave touch unregistered instead of
halting LVGL startup. The app prints a diagnostic if the controller still does
not initialize. This fallback keeps the display running, but touch buttons will
not work until the GT911 wiring/I2C initialization succeeds.

## Touch coordinates on the portrait panel

The MIPI panel is 720x1280 while the generated gauge UI is a logical 800x480
canvas. Display flush scales, letterboxes, and rotates that canvas. Updated the
GT911 input mapping to invert that transform so physical touch points map back
into the logical LVGL canvas and its visible button locations.

## Cluster UI architecture and navigation

- `source/cluster_model.c` and `.h` own structured cluster state, including
  speed, RPM, gear, fuel, battery, temperature, and speed-unit selection.
- `source/cluster_view.c` renders model values into LVGL labels.
- `source/cluster_animation.c` handles RPM arc movement separately.
- `generated/events_init.c` wires gauge, menu, and options click events.
- Dashboard buttons adjust speed/RPM. Menu opens Dashboard, Rider Information,
  and Options. Options toggles km/h/mph and resets gauges. Rider Information
  has a Back to Dashboard button.
- CAN values are not yet connected to this model; current values remain manual.

## Documentation index

- [`about.md`](about.md) describes project hardware, architecture, CAN status,
  build setup, and current UI behavior.
- [`chatgptlearning.md`](chatgptlearning.md) collects project findings, source
  map, hardware/display/touch details, build notes, and known limits.
- This file records the current implementation changes and verification state.

## Modern Electric Scooter Button-Based UI

- Replaced the startup dashboard with a custom dark-cockpit electric scooter UI
  in `source/cluster_view.c` (`800×480` logical landscape canvas, scaled and
  rotated to the `720×1280` RK055 portrait panel by `board/lvgl_support.c`).
- Extended `source/cluster_model.h/.c` with EV scooter state: ride modes
  (`ECO` 45 km/h, `CITY` 75 km/h, `SPORT` 110 km/h), headlight modes
  (`OFF`/`LOW`/`HIGH`), `READY`/`PARK` lock, `REGEN` toggle, turn indicators
  (`L`/`R`) and `HAZARD`, battery %, estimated range, motor power (kW / regen),
  temperature, odometer, and Trip A.
- Updated `source/cluster_animation.h/.c` with a reusable
  `cluster_animation_animate_arc()` helper for smooth speed and power arc motion.
- Used compiled GUI Guider fonts (`lv_font_RussoOne_Regular_100` and
  `lv_font_Alatsi_Regular_12/14/15/16/18/20/22/60`) with pure ASCII labels to
  avoid missing glyphs.
- Built glove-friendly bottom button dock (`SPD -`, `SPD +`, `MODE`, `LIGHT`,
  `HAZARD`, `TRIP`, `MENU`), top status/indicator bar (`<< L`, `READY`/`PARK`,
  `REGEN`, `R >>`), quick battery/throttle simulation buttons, and matching
  dark overlays (`MENU`, `SETTINGS`, `TRIP & BATTERY STATS`).
- Simplified `generated/events_init.c` to call `cluster_view_create()` and add
  the matching return button on `Rider_screen`.
- Updated `source/lvgl_guider.c` to load `cluster_view_get_screen()` at startup.

## Build fix: accidental Manage SDK Components import

An SDK component import unpacked conflicting middleware into the project tree,
causing compiler/linker failures (`GCID_REV_CID`, `kSerialPort_BleWu`, LVGL
9.4.0 `lv_api_map_v8.h`, and duplicate `dcd_data`). Fixed non-destructively:

- Removed `SDK_OS_FREE_RTOS`, `vglite`, `freertos`, `utilities/debug_console`,
  `utilities/str`, and `lvgl/template` entries from `.cproject` (Debug and
  Release) and added `excluding="debug_console|str"` to `utilities`.
- Moved the added LVGL 9.4.0 files/folders (`lvgl/src`, `lvgl/template`,
  `lvgl/lvgl.h`, `lvgl/lvgl_private.h`, `lvgl/lv_conf_template.h`,
  `lvgl/lv_version.h`, `lvgl/LICENCE.txt`) to `../_sdk_v9_backup/lvgl/`.
  Original **LVGL 8.3.2** in `lvgl/lvgl/` is untouched.
- Moved duplicate `xip/dcd.c`, `xip/dcd.h`, `xip/xmcd.c`, `xip/xmcd.h` to
  `../_sdk_v9_backup/xip/`. Originals in `board/` are untouched.

## Verification status

- Reviewed project sources and `.cproject` settings.
- Confirmed the project-root `board/` directory exists and the include entry
  now resolves relative to the project location.
- Reviewed the 720x1280 touch mapping against the display's scaled and rotated
  landscape canvas transform.
- All C sources (including the modern electric scooter UI and LVGL 8.3.2)
  compiled cleanly with 0 errors in MCUXpresso IDE; the final `dcd_data` linker
  conflict was resolved by moving the duplicate `xip/dcd.*` / `xip/xmcd.*` files
  to `../_sdk_v9_backup/xip/`.
- Final Clean & Build link verification and EVKB hardware touch testing are
  ready to run.
- New source files, touch behavior, button placement, overlays, and display
  output still need a clean MCUXpresso build and target-board verification.
- CAN data is not connected to the manual gauge controls.

## Suggested board verification

1. Clean and build Debug and Release in MCUXpresso; confirm the compiler
   invocation no longer contains `-ffreestanding`.
2. Flash the CM7 image and confirm the drawing gauge screen appears at startup.
3. Tap each `−` and `+` control and verify the expected value step and bounds.
4. Confirm RPM arc motion and touch coordinates on the RK055HDMIPI4MA0.
