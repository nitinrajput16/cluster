# Merged Project Learning Notes — EVKBMIMXRT1170 LVGL Vehicle Cluster

> Consolidated reference merging all findings, pinouts, architecture notes, troubleshooting tables, and build-out recommendations from [`chatgptlearning.md`](chatgptlearning.md) and [`geminilearning.md`](geminilearning.md).
>
> Hardware behavior and recent edits still need to be confirmed on the EVKB and RK055 display.

---

## 1. Project Identity & Quick Reference

| Item | Detail |
|---|---|
| **MCUXpresso Project** | `evkbmimxrt1170_lvgl_guider_cm7` |
| **MCU / Board** | NXP MIMXRT1170-EVKB (`MIMXRT1176` Cortex-M7) |
| **IDE / SDK** | MCUXpresso IDE 25.6.136, NXP MCUXpresso SDK 2.13.0 |
| **UI Library** | LVGL 8.3.2 with GUI Guider-generated screens |
| **Display Panel** | Named by project owner as `RK055HDMIPI4MA0` (5.5" MIPI DSI); project selects `DEMO_PANEL_RK055MHD091` in `board/display_support.h` |
| **Display Connector** | EVKB MIPI LCD connector (documented as `J48`), **not** the Raspberry Pi DSI connection |
| **Native Framebuffer** | `720×1280` portrait (`board/display_support.h`) |
| **Logical UI Canvas** | `800×480` landscape (scaled, letterboxed, and rotated during flush) |
| **Touch Controller** | GT911 over `LPI2C5` (single touch point, address mode 0) |
| **CAN Peripheral** | FlexCAN3 (`GPIO_LPSR_00` = TX, `GPIO_LPSR_01` = RX) |
| **Timers** | `PIT1` Ch0 (1 s flags/counters), `PIT1` Ch1 (1 ms animation counters), SysTick (1 ms LVGL tick) |
| **Scheduling** | Bare-metal single loop (`FreeRTOS` code is present but commented out) |
| **Debug / Flash** | J-Link or MCUXpresso LinkServer (`Debug` / `Release`) |

> **Important:** Presence of a driver (FlexCAN3, FreeRTOS, legacy demo routines) does **not** mean the active application starts or uses it.

---

## 2. Documentation Status & Drift

- `doc/about.md` (workspace root `doc/`) describes the **older auto-cycling demo** (`Set_drawing_demo()` -> `scroll_menu_animation()` -> `rider_animation()` -> `display_rider_info()`).
- [`about.md`](about.md) is the concise project guide in `evkbmimxrt1170_lvgl_guider_cm7/docs/`.
- [`working.md`](working.md) tracks recent edits and verification state.
- `implementation_plan.md` (at the project root) is a **proposed work plan** — confirm its statements against current code before treating them as implemented behavior.
- [`chatgptlearning.md`](chatgptlearning.md) and [`geminilearning.md`](geminilearning.md) are the individual learning notes merged into this file.
- [`buffylearning.md`](buffylearning.md) is a third review note with source-checked findings (including CAN RX ID and doc drift notes). It is merged into the summary below.

**Always trust the actual C source code and [`working.md`](working.md) over older docs.**

---

## 3. Hardware, Display & Touch Model

### Display Pipeline
The RK055 panel path uses a native **portrait framebuffer of `720×1280` pixels** (`board/display_support.h`), while GUI Guider generates screens for an **`800×480` logical landscape canvas**.

`board/lvgl_support.c` transforms the logical canvas when flushing the LVGL draw buffer: it **scales, rotates, and centers** (letterboxes) the landscape content inside the portrait framebuffer. Generated widget coordinates therefore remain in the `800×480` coordinate system — they are **not** direct panel-pixel coordinates.

Key display files:
- `board/display_support.h` — panel selection (`DEMO_PANEL_RK055MHD091`), native resolution, pixel format.
- `board/display_support.c` — display controller, panel, and DSI setup.
- `board/lvgl_support.c` — LVGL display driver, framebuffer flush, rotation, touch input, and logical coordinate mapping.
- `board/pin_mux.c` — MIPI and touch I/O mux configuration.

### GT911 Touch Connection & Coordinate Transform
- **I2C controller:** `LPI2C5`
- **SCL:** `GPIO_LPSR_05`
- **SDA:** `GPIO_LPSR_04`
- **Touch Reset:** `GPIO9_IO00` on `GPIO_AD_01`
- **Touch Interrupt:** `GPIO8_IO31` on `GPIO_AD_00`
- **I2C Address Mode:** mode `0`, reads `1` touch point

**Coordinate mapping (`DEMO_ReadTouch()`):**
- Must **invert the exact flush transform** (same viewport dimensions and offset as display flush) to map physical panel coordinates back to logical `800×480` x/y coordinates.
- Scaling touch points only by the panel's full width/height gives incorrect coordinates, especially in the letterboxed portrait view.

**Initialization fallback:**
- `main()` calls the panel I2C clock/pin setup and `lv_port_indev_init()`.
- Previously, `GT911_Init()` failure triggered `assert(false)` and halted inside `__assert_func()` (`utilities/fsl_assert.c`).
- It now **logs the failure and skips registering the LVGL input device** so the display still boots and renders normally.
- Diagnostic clue:
  - **Visible gauge page + no touch response** → suspect touch initialization, wiring, or coordinate mapping.
  - **Blank / white display** → suspect display init or screen startup path.
- Note: `utilities/fsl_assert.c` (`__assert_func()`) is only the SDK assertion trap — inspect the caller, message, and call stack to find the real failure.

---

## 4. Startup & Runtime Flow (`source/lvgl_guider.c`)

`main()` currently executes:
1. `BOARD_ConfigMPU()`, `BOARD_BootClockRUN()`, `SRC_AssertSliceSoftwareReset(SRC, kSRC_DisplaySlice)`
2. `BOARD_InitLpuartPins()`, `BOARD_InitI2CPins()`, `BOARD_InitMipiPanelPins()` (unless `DEMO_PANEL_RASPI_7INCH`), `BOARD_MIPIPanelTouch_I2C_Init()`, `BOARD_InitDebugConsole()`, `BOARD_InitPins_CAN()`
3. `DEMO_SetupTick()` (1 ms SysTick → `lv_tick_inc(LVGL_TICK_MS)`)
4. `lv_port_pre_init()`, `lv_init()`, `lv_port_disp_init()`, `lv_port_indev_init()`
5. `PIT1` init & start:
   - **Ch0 (1 s):** sets `pitIsrFlag`, `pitIsrFlag_drawing`, `pitIsrFlag_drawing_date_time`; advances `first_screen`, `rider_screen_info`, `drawing_screen_timer`.
   - **Ch1 (1 ms):** drives 500 ms `pitIsrFlag_GUI` and animation counters.
6. `RTC_Init()`, `draw_RTC_Init()` (software RTC).
7. UI setup:
   - `setup_ui(&guider_ui)`
   - `cluster_model_init()`
   - `drawing_speed_val` / `drawing_rpm_val` synced from model
   - `cluster_view_render()`
   - `events_init(&guider_ui)` (calls `cluster_view_create()` + adds `BACK TO DASHBOARD` on `Rider_screen`)
   - `custom_init(&guider_ui)`
   - `lv_task_handler()`
8. Loads `cluster_view_get_screen()` directly (modern dark-cockpit electric scooter UI).
9. Main loop:
   ```c
   while (1) {
       lv_task_handler();
       __asm volatile ("nop");
   }
   ```

> **Legacy code not called by `main()`:** `Set_drawing_demo()`, `Set_cluster_demo()`, `rider_animation()`, `scroll_menu_animation()`, `display_rider_info()`, `draw_canvas()`, and `test_1()` remain in `source/lvgl_guider.c`. Avoid re-enabling them without checking their blocking loops and data ownership.

---

## 5. Active UI Behavior & MVC Architecture (Modern EV Scooter Cockpit)

The primary screen is now built programmatically in `source/cluster_view.c` (`800×480` dark EV cockpit, pure ASCII labels with verified compiled GUI Guider fonts: `lv_font_RussoOne_Regular_100` and `lv_font_Alatsi_Regular_12/14/15/16/18/20/22/60`). It is **event-driven and single-threaded** (manual touch buttons, not CAN yet).

### Layer Breakdown
1. **Model — `source/cluster_model.c`, `.h`**
   - Owns `cluster_data_t`: core telemetry (`speed_kph`, `engine_rpm`, `gear`, `fuel_percent`, `battery_percent`, `engine_temp_c`, `speed_in_mph`) plus EV scooter state (`ride_mode` `ECO`/`CITY`/`SPORT`, `light_mode` `OFF`/`LOW`/`HIGH`, `ready_to_ride`, `regen_enabled`, `turn_left`, `turn_right`, `hazard`, `range_km`, `power_dw`, `odometer_dkm`, `trip_dkm`).
   - Defaults: `CITY`, `READY`, **42 km/h**, **84% battery**, `LOW` headlight, `REGEN ON`, `ODO 1248.6 km`, `Trip A 18.4 km`.
   - Mode speed caps: `ECO` = 45 km/h, `CITY` = 75 km/h, `SPORT` = 110 km/h. Range scales by mode (`110/85/65 km` full charge). Does **not** call LVGL.

2. **View — `source/cluster_view.c`, `.h`**
   - `cluster_view_create()` builds the complete cockpit:
     - **Top bar:** blinking `<< L` / `R >>` turn buttons (450 ms LVGL timer), `READY`/`PARK` toggle, center status/clock pill, `REGEN ON/OFF` toggle.
     - **Center speedometer:** dual concentric arcs (outer Speed arc colored by mode, inner Power/Regen arc), large `RussoOne_100` speed, unit, mode pill, max-speed cap.
     - **Left battery card:** geometric battery icon, `%` readout, color-coded bar, estimated range, `BAT -` / `BAT +` simulation buttons.
     - **Right telemetry card:** `kW` / regen bar, motor temp, ODO, Trip A, light badge, `SPD -5` / `SPD +5` quick buttons.
     - **Bottom button dock:** `SPD -`, `SPD +`, `MODE`, `LIGHT`, `HAZARD`, `TRIP`, `MENU`.
     - **Overlays:** `SCOOTER MENU`, `SETTINGS` (unit `km/h ↔ mph`, regen, ready/park, reset defaults), `TRIP & BATTERY STATS` (with `RESET TRIP A`).
   - `cluster_view_render()` converts speed, range, max speed, ODO, and Trip A to `mph`/`mi` when `speed_in_mph` is enabled, and keeps `guider_ui.screen_Speed_Label` synced if present.

3. **Animation — `source/cluster_animation.c`, `.h`**
   - `cluster_animation_animate_arc()` smoothly animates any LVGL arc (`180 ms`, ease-out). Used by both Speed and Power arcs; `cluster_animation_set_rpm()` remains for backward compatibility.

4. **Input & Navigation — `generated/events_init.c`**
   - Calls `cluster_view_create()` and adds a matching `BACK TO DASHBOARD` button on `Rider_screen`.

### Concurrency Note
Model writes and LVGL rendering run in the single main event loop. When CAN or FreeRTOS is connected later, pass validated values to the UI thread via a queue or synchronization primitive — **never mutate LVGL widgets directly from an ISR or non-UI task**.

---

## 6. Other Subsystems

### FlexCAN3 (`source/FlexCan_3.c`, `.h`)
- **Instance:** `CAN3` (clock root `kCLOCK_Root_Can3`, OSC24M / 1)
- **Pins:** `GPIO_LPSR_00` (`FLEXCAN3_TX`), `GPIO_LPSR_01` (`FLEXCAN3_RX`)
- **Message Buffers:** RX MB `9` (ID `0x321`, standard, data, DLC 8), TX MB `8` (ID `0x123`)
- **Baud Rate:** SDK default (`1,000,000` bps in `FLEXCAN_GetDefaultConfig` — **verify against the actual vehicle/test bus baud rate**, e.g. 500 kbps)
- **Current Gap:** `FLexCAN_3_Init()` and `FLexCAN_3_RX_Msg()` are **not called** from `main()`. The callback re-arms RX recursively and writes `CAN_rx_Speed = frame_RX.dataByte0`, setting `rxComplete = true`, which nothing consumes.
- **Missing for production:** multi-ID dispatcher, bit/byte scaling, endianness conversion, DBC decoding, message rate monitoring, stale-data timeout/data-quality model, `cluster_model` wiring.

### PIT & RTC
- `source/lvgl_guider.c` initializes `PIT1` and calls `RTC_Init()` / `draw_RTC_Init()`.
- Active manual gauge controls do **not** depend on the old PIT-based value sweep.

### FreeRTOS
- Headers/hooks/task code exist, but `xTaskCreate(...)` and `vTaskStartScheduler()` are commented out. Runtime is bare-metal cooperative single loop.

### Legacy Drawing Modules
- `source/Screen_Task.c`, `draw_Task.c` — software RTC, odometer, telltale animation helpers.
- `source/arc_line.c`, `Battery_draw.c`, `Temp_draw.c`, `left_place_draw.c`, `right_place_draw.c`, `Meter_line_draw.c`, `Triangle_draw.c` — drawing helpers from the earlier animated demo.

---

## 7. Build Configuration Lessons

- **`.cproject`** is the authoritative source for MCUXpresso Debug and Release compiler settings.
- **`-ffreestanding`** was removed from C compiler "Other flags" in both Debug and Release because the project uses standard headers and Newlib (hosted runtime).
- **`-fno-builtin`** remains enabled; it does **not** mean the same thing as `-ffreestanding`.
- **`board/` include path** uses `${ProjDirPath}/board` so it resolves from the physical project directory even when the Eclipse workspace location differs.
- **New `.c` files under `source/`** require MCUXpresso to refresh/regenerate build metadata. Clean the project after source or `.cproject` changes.
- **`Debug/` and `Release/`** hold generated build output and can retain stale paths/flags until regenerated — do not treat old makefiles as authoritative.
- **Fonts (`source/lv_conf.h`):** `LV_FONT_MONTSERRAT_12=1` and `LV_FONT_MONTSERRAT_24=0`. Referencing `lv_font_montserrat_24` fails to compile; touch controls use `lv_font_montserrat_12`.
- **Generated code edits:** `generated/events_init.c` contains hand-written overlays and buttons; regenerating from GUI Guider will overwrite them unless moved to `custom/` or a separate module.
- **Debug launches:** J-Link and LinkServer launch files are present in the project.
- **DO NOT click "Manage SDK Components" in MCUXpresso on this project:** doing so on 23-12-2026 unpacked **LVGL 9.4.0** on top of the original **LVGL 8.3.2** (`lvgl/lvgl/`), added `vglite/`, `freertos/` (`-DSDK_OS_FREE_RTOS`), duplicate `utilities/debug_console/` & `utilities/str/`, and duplicate `xip/dcd.*` & `xip/xmcd.*`. Fixed by cleaning `.cproject` and moving those conflicting files to `../_sdk_v9_backup/` (outside the project).
- **2026-12-28 Hardening & Latency Pass (Verified on EVKB):**
  - Clean Debug/Release builds, display, GT911 touch, `MODE: SPORT`, `LIGHT: HIGH`, turn/hazard controls, and `BACK TO DASHBOARD` verified working on hardware.
  - **GT911 safety (`touchpanel/fsl_gt911.c`):** Bounds-check `*touchPointNum <= GT911_MAX_TOUCHES` and keep `readStatus` separate from the `GT911_REG_STAT` clear write.
  - **LPSR clock gating (`board/pin_mux.c`, `source/FlexCan_3.c`):** Call `CLOCK_EnableClock(kCLOCK_Iomuxc_Lpsr)` before configuring `IOMUXC_GPIO_LPSR_*` pins.
  - **FlexCAN3 ISR (`source/FlexCan_3.c`):** Copy `frame_RX.dataByte0` *before* re-arming `FLexCAN_3_RX_Msg()`, do not mutate TX buffers inside RX ISR, use `rxIdentifier`, cast `volatile` explicitly, and store return status in `status_Can`.
  - **`.cproject` `-I` shadowing:** Removed `utilities/debug_console` and `utilities/str` from Debug/Release include paths.
  - **Display/touch latency (`board/lvgl_support.c`, `source/lv_conf.h`):** Sized `s_lvglBuffer` to `800×480`, enabled `disp_drv.direct_mode = 1` (`full_refresh = 0`) with flush on `lv_disp_flush_is_last()`, precomputed `s_lutSourceX`/`s_lutSourceY` LUTs, skipped redrawing zeroed letterbox bars, switched to `SCB_CleanDCache()`, and lowered `LV_DISP_DEF_REFR_PERIOD=16` / `LV_INDEV_DEF_READ_PERIOD=12`.
  - **Generated code & RTC:** Moved `cluster_view_create()` and `BACK TO DASHBOARD` out of `generated/events_init.c`; seeded `draw_RtcTime` from `__TIME__`/`__DATE__` and ticked via 1 s LVGL timer in `cluster_view.c`. See [`antigravity_logs.md`](antigravity_logs.md).

---

## 8. Common Failure Interpretation

| Symptom | What It Tells Us | First Check |
|---|---|---|
| Stop in `__assert_func()` | An assertion fired; this is the SDK trap | Call stack and printed assertion source/condition |
| `Touch IC initialization failed` | GT911 was not detected/configured | Connector/cable, touch I2C mux/clock, reset/interrupt mux |
| Gauge screen visible, taps do nothing | Display/UI are running; input path is suspect | Touch init UART log and coordinate transform |
| White / blank screen | Display/startup path may not be rendering | Active screen load and panel/display init diagnostics |
| `arm-none-eabi-gdb ... terminated, exit value: 0` | GDB exited; alone says nothing about the panel | IDE console lines before termination and target state |
| `lv_font_montserrat_24 undeclared` | Built-in font is disabled in `source/lv_conf.h` | Use `lv_font_montserrat_12` or enable/link desired font |
| Include path `.../board` not found | Eclipse path did not resolve to project folder | Confirm `board/` exists; refresh/clean project metadata |
| `#error "GCID_REV_CID is not defined"` / `kSerialPort_BleWu` | `Manage SDK Components` added `vglite` and newer `utilities/debug_console` | Keep them excluded in `.cproject` (`excluding="debug_console|str"`) |
| `lvgl/src/lv_api_map_v8.h` / `unknown type name 'lv_obj_t'` | `Manage SDK Components` unpacked LVGL 9.4.0 into `lvgl/` ahead of LVGL 8.3.2 (`lvgl/lvgl/`) | Keep LVGL 9.4.0 moved out of `lvgl/` (backed up in `../_sdk_v9_backup/lvgl/`) |
| `multiple definition of 'dcd_data'` | Duplicate `xip/dcd.c` added alongside original `board/dcd.c` | Keep `xip/dcd.*` & `xip/xmcd.*` moved to `../_sdk_v9_backup/xip/` |

---

## 9. Complete Source Map

| Area | Main Files |
|---|---|
| Startup & application loop | `source/lvgl_guider.c` |
| Generated screen tree | `generated/gui_guider.c`, `generated/setup_scr_*.c` (`setup_scr_screen_drawing.c`) |
| Runtime click handlers & overlays | `generated/events_init.c` |
| Cluster state & actions (Model) | `source/cluster_model.c`, `source/cluster_model.h` |
| Model-to-widget rendering (View) | `source/cluster_view.c`, `source/cluster_view.h` |
| RPM arc animation | `source/cluster_animation.c`, `source/cluster_animation.h` |
| Bounded gauge setters & legacy helpers | `source/drawing_speed_RPM.c`, `source/drawing_speed_RPM.h` |
| Display & GT911 integration | `board/lvgl_support.c`, `board/display_support.c`, `board/display_support.h` |
| GT911 driver | `touchpanel/fsl_gt911.c`, `touchpanel/fsl_gt911.h` |
| Panel & touch pin mux | `board/pin_mux.c`, `board/pin_mux.h` |
| Board I2C controller | `board/board.c`, `board/board.h` |
| LVGL config (fonts/memory/features) | `source/lv_conf.h` |
| CAN driver | `source/FlexCan_3.c`, `source/FlexCan_3.h` |
| Legacy RTC / ODO / drawing modules | `source/Screen_Task.c`, `draw_Task.c`, `arc_line.c`, `Battery_draw.c`, `Temp_draw.c`, `left_place_draw.c`, `right_place_draw.c`, `Meter_line_draw.c`, `Triangle_draw.c` |
| Compiler / build settings | `.cproject`, `.project`, `.settings/` |

---

## 10. Known Limitations & Concurrency Risks

- Recent MVC, touch mapping, overlays, and `.cproject` changes have **not yet been built and verified on hardware** (per [`working.md`](working.md)).
- Menu/options UI is touch-only; unusable if GT911 init fails.
- CAN is not wired into `cluster_model` (no decoder, timeout, or data-quality state).
- `fuel_percent`, `battery_percent`, `gear`, and `engine_temp_c` are placeholders in `cluster_data_t` not yet bound to active widgets.
- Hand-written UI code in `generated/events_init.c` is at risk if GUI Guider regenerates `generated/`.
- Globals shared between `PIT1_IRQHandler`, `flexcan_callback`, and main context rely only on `volatile` (no critical sections, atomics, or ring buffers yet).
- Legacy demo code still contains blocking counters, simulations, and screen loops.

---

## 11. Recommended Build-Out Order

1. **Verify baseline on board:** Clean/build Debug & Release in MCUXpresso; confirm display, portrait scaling, button placement, GT911 touch rotation/accuracy, unit toggle, Rider screen return, and RPM arc on the RK055 panel.
2. **Protect custom UI code (optional):** Move hand-written overlays/buttons out of `generated/events_init.c` into `custom/` or a separate module so GUI Guider re-exports stay safe.
3. **Wire FlexCAN3 cleanly:**
   - Call `FLexCAN_3_Init()` and `FLexCAN_3_RX_Msg()` from `main()` after verifying the actual bus baud rate.
   - Replace bare `CAN_rx_Speed` with an ISR-safe ring buffer or double-buffered RX queue.
   - Add a signal decoder module (frame-ID dispatcher + bit/byte scaling + endianness conversion) updating `cluster_model`.
4. **Add data freshness & quality state:** Per-signal timestamps (`s_tick` or PIT ms), fresh/stale/invalid states, and fallback UI indicators when frames time out.
5. **Expand `cluster_view`:** Render `gear`, `fuel_percent`, `battery_percent`, `engine_temp_c`, and telltale warnings from `cluster_model`.
6. **Optional RTOS migration:** Enable FreeRTOS with dedicated CAN RX and LVGL display tasks + queues once bare-metal CAN→UI flow is verified.

---

## 12. Source-Checked Notes (merged from `buffylearning.md`)

These points were confirmed by reading the C source files directly. They were
not tested on hardware.

### Code findings
- **CAN RX ID bug (inactive code):** `FLexCAN_3_RX_Msg()` sets
  `frame_RX.id = FLEXCAN_ID_STD(txIdentifier)`, so the RX frame carries the TX
  ID `0x123`. The RX MB filter is `rxIdentifier` (`0x321`). Fix to use the RX
  identifier before enabling CAN.
- **CAN callback is demo logic:** it re-arms RX from the callback and
  auto-increments `frame.dataByte0` (wrap at 250). It is not a protocol parser.
- **Reset scope:** `cluster_model_reset_gauges()` resets only speed (65) and
  RPM (5000). It does not reset gear, fuel, battery, temperature, or the unit.
- **Speed unit model:** speed is always stored in km/h. In mph mode, one button
  step is about 1.61 km/h with rounding; the view converts for display.
- **Duplicated state:** legacy globals `drawing_speed_val` and
  `drawing_rpm_val` mirror the model on every control action. Keep them in
  sync or remove them.
- **Unused state:** `s_lvglTaskPending` is set in `SysTick_Handler()` every 5
  ticks but nothing reads it. `gear`, `fuel_percent`, `battery_percent`, and
  `engine_temp_c` in `cluster_model` have no view binding yet.
- **PIT flags are legacy:** the active main loop does not consume `pitIsrFlag`,
  `pitIsrFlag_drawing`, `pitIsrFlag_drawing_date_time`, or `pitIsrFlag_GUI`, but
  the ISR still sets them and increments legacy counters.
- **Options unit label:** the options overlay button text updates only on a UI
  toggle. A future non-UI unit change would leave the label stale.
- **Main loop detail:** after `lv_task_handler()` it runs
  `__asm volatile ("nop")`. `main()` also copies model speed/RPM into the
  legacy globals before the first `cluster_view_render()`.

### Documentation drift
- `doc/about.md` (root `doc/`) still describes the old demo loop and says touch
  init is commented out. The active code starts `screen_drawing` directly and
  calls touch init.
- `doc/learning.md` is a copy of `docs/geminilearning.md` and sits outside the
  project folder.
- `implementation_plan.md` still lists touch init as commented out and lists
  model/render separation as future work. Both are already implemented in
  `cluster_model.c`, `cluster_view.c`, and `cluster_animation.c`. Its note to
  mark CAN variables `volatile` is already satisfied (`CAN_rx_Speed`,
  `rxComplete`, `txComplete`).
- `docs/about.md` and `docs/working.md` match the active code path.

### Working agreement
- Do not edit `chatgptlearning.md` or `geminilearning.md`; they are private
  notes. `alllearning.md` is the shared file where merged findings go.
- New review notes go into a separate own learning file (this one is
  `buffylearning.md`), then key points are merged here.
- Keep button labels on `lv_font_montserrat_12`.
- Never call `lv_*` APIs from an interrupt or a non-UI task.
