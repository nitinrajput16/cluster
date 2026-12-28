# Project Learning Notes — EVKBMIMXRT1170 LVGL Vehicle Cluster

> Living reference for future development on `evkbmimxrt1170_lvgl_guider_cm7`.

---

## 1. Quick Reference

| Item | Detail |
|---|---|
| **MCU / Board** | NXP MIMXRT1170-EVKB (`MIMXRT1176` Cortex-M7) |
| **IDE / SDK** | MCUXpresso IDE 25.6.136, NXP MCUXpresso SDK 2.13.0 |
| **UI Framework** | LVGL 8.3.2 (UI originally generated with GUI Guider) |
| **Display Panel** | RK055HDMIPI4MA0 (5.5" MIPI DSI on connector J48), physical `720×1280` portrait |
| **Logical UI Canvas** | `800×480` landscape (scaled, letterboxed, rotated during flush) |
| **Touch Controller** | GT911 over `LPI2C5` |
| **CAN Peripheral** | FlexCAN3 (`GPIO_LPSR_00` = TX, `GPIO_LPSR_01` = RX) |
| **Timers** | `PIT1` Ch0 (1 s flags/counters), `PIT1` Ch1 (1 ms animation counters), SysTick (1 ms LVGL tick) |
| **Scheduling** | Bare-metal single loop (`FreeRTOS` code is present but commented out) |
| **Debug / Flash** | J-Link or MCUXpresso LinkServer (`Debug` / `Release`) |

---

## 2. Current State vs. Earlier Demo

There is **documentation drift** between the two `doc` folders:
- `doc/about.md` describes the **older auto-cycling demo** (`Set_drawing_demo()` -> `scroll_menu_animation()` -> `rider_animation()` -> `display_rider_info()`).
- `evkbmimxrt1170_lvgl_guider_cm7/docs/working.md` and the **actual C source code** reflect the **current interactive touch-controlled MVC cluster**.

Always trust the source code and `evkbmimxrt1170_lvgl_guider_cm7/docs/working.md` over `doc/about.md`.

---

## 3. Boot & Runtime Flow (`source/lvgl_guider.c`)

`main()` currently executes:
1. `BOARD_ConfigMPU()`, `BOARD_BootClockRUN()`, `SRC_AssertSliceSoftwareReset(SRC, kSRC_DisplaySlice)`
2. `BOARD_InitLpuartPins()`, `BOARD_InitI2CPins()`, `BOARD_InitMipiPanelPins()` (unless `DEMO_PANEL_RASPI_7INCH`), `BOARD_MIPIPanelTouch_I2C_Init()`, `BOARD_InitDebugConsole()`, `BOARD_InitPins_CAN()`
3. `DEMO_SetupTick()` (1 ms SysTick -> `lv_tick_inc(LVGL_TICK_MS)`)
4. `lv_port_pre_init()`, `lv_init()`, `lv_port_disp_init()`, `lv_port_indev_init()`
5. `PIT1` init & start:
   - Ch0: 1 s interrupt (`pitIsrFlag`, `pitIsrFlag_drawing`, `pitIsrFlag_drawing_date_time`, `first_screen`, `rider_screen_info`, `drawing_screen_timer`)
   - Ch1: 1 ms interrupt (500 ms `pitIsrFlag_GUI` + animation counters)
6. `RTC_Init()`, `draw_RTC_Init()` (software RTC)
7. UI setup:
   - `setup_ui(&guider_ui)`
   - `cluster_model_init()`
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

> **Note:** Legacy functions (`Set_drawing_demo()`, `Set_cluster_demo()`, `rider_animation()`, `scroll_menu_animation()`, `display_rider_info()`, `draw_canvas()`, `test_1()`) remain in `source/lvgl_guider.c` but are **not called** from `main()`.

---

## 4. Key Architecture & File Map

### Active Application Layer (MVC-style)
| File | Responsibility |
|---|---|
| `source/cluster_model.h`, `.c` | Owns `cluster_data_t` electric scooter state: speed, RPM, ride mode (`ECO`/`CITY`/`SPORT`), lights (`OFF`/`LOW`/`HIGH`), `READY`/`PARK`, `REGEN`, turn/hazard signals, battery %, range, power (kW/regen), temp, ODO, Trip A, `speed_in_mph`. Defaults: `CITY`, `READY`, **42 km/h**, **84% battery**. |
| `source/cluster_view.h`, `.c` | Builds & renders the modern `800×480` dark EV scooter button-based cockpit (`cluster_view_create()`, `cluster_view_get_screen()`, `cluster_view_render()`), `MENU`/`SETTINGS`/`TRIP` overlays, and 450 ms turn/hazard blink timer. Uses verified `lv_font_RussoOne_Regular_100` & `lv_font_Alatsi_Regular_*` fonts. |
| `source/cluster_animation.h`, `.c` | Reusable `cluster_animation_animate_arc()` (180 ms ease-out) for Speed and Power arcs, plus `cluster_animation_set_rpm()`. |
| `source/drawing_speed_RPM.h`, `.c` | Bounded setters (`drawing_speed_adjust()`, `drawing_rpm_adjust()`) bridged to `cluster_model` + legacy sweep helpers. |
| `generated/events_init.c` | Minimal wrapper calling `cluster_view_create()` and adding a matching `BACK TO DASHBOARD` button on `Rider_screen`. |

### Display, Touch & Board Support
| File | Responsibility |
|---|---|
| `board/lvgl_support.c`, `.h` | Display flush, buffering, MIPI DSI/LCDIFv2 integration, GT911 touch init & coordinate mapping. |
| `board/pin_mux.c`, `.h` | Pin muxing including LPI2C5 touch pins and GT911 INT/RST GPIOs. |
| `touchpanel/fsl_gt911.c`, `.h` | GT911 touch driver. |
| `source/lv_conf.h` | LVGL config (font availability, memory, features). |

### CAN & Legacy Drawing Modules
| File | Responsibility |
|---|---|
| `source/FlexCan_3.h`, `.c` | FlexCAN3 init, RX MB9 (`0x321`), TX MB8 (`0x123`), callback writes `CAN_rx_Speed = frame_RX.dataByte0` and sets `rxComplete = true`. **Not yet called from `main()`.** |
| `source/Screen_Task.c`, `draw_Task.c` | Software RTC, odometer, telltale animation helpers. |
| `source/arc_line.c`, `Battery_draw.c`, `Temp_draw.c`, `left_place_draw.c`, `right_place_draw.c`, `Meter_line_draw.c`, `Triangle_draw.c` | Individual drawing helpers from the earlier animated demo. |

---

## 5. Known Gotchas & Constraints

1. **Available Fonts:** `lv_font_montserrat_24` is **disabled** in `source/lv_conf.h`. Use `lv_font_montserrat_12` (or verify `source/lv_conf.h` before referencing other built-in fonts).
2. **Touch Coordinate Transform:** Panel is `720×1280` portrait; UI is `800×480` logical landscape. Touch mapping in `board/lvgl_support.c` inverts the scale/letterbox/rotate transform.
3. **GT911 Init Fallback:** Previously triggered `assert(false)` -> stopped in `__assert_func()` (`utilities/fsl_assert.c`). Now returns failure and leaves touch unregistered so the display still boots. Check debug UART output if touch stops responding.
4. **Compiler Flags (`.cproject`):** `-ffreestanding` was removed from Debug/Release because the project uses standard C headers / Newlib (`-fno-builtin` remains). `board/` include path uses `${ProjDirPath}/board`.
5. **Verified on Hardware (2026-12-28):** Clean Debug/Release builds, display, GT911 touch accuracy, `MODE: SPORT`, `LIGHT: HIGH`, turn/hazard controls, and `BACK TO DASHBOARD` all verified working on EVKB.
6. **Generated Code Edits (Fixed):** Hand-written `cluster_view_create()` and `BACK TO DASHBOARD` moved out of `generated/events_init.c` into `source/cluster_view.c` (`cluster_view_attach_rider_back_button()`) and `main()`.
7. **Concurrency (Partially Hardened):** `s_lvglTaskPending` is now consumed under `DisableGlobalIRQ()`/`EnableGlobalIRQ()`, `GPIO->GDIR` RMW in `lvgl_support.c` is atomic, and `flexcan_callback()` copies `frame_RX.dataByte0` *before* re-arming RX without mutating TX buffers. Full CAN RX ring buffer still pending for Stage 1.
8. **Avoid "Manage SDK Components":** Clicking it in MCUXpresso unpacks LVGL 9.4.0 into `lvgl/` (breaking LVGL 8.3.2 in `lvgl/lvgl/`), adds `vglite/` & `freertos/` (`-DSDK_OS_FREE_RTOS`), duplicates `utilities/debug_console/` & `utilities/str/`, and duplicates `xip/dcd.*` & `xip/xmcd.*`. These were cleaned from `.cproject` and moved to `../_sdk_v9_backup/`.
9. **Header Shadowing Trap (`.cproject`):** Excluding a duplicate SDK subfolder from compilation does **not** remove its `-I` include path — always remove `utilities/debug_console` and `utilities/str` from both Debug and Release `-I` lists.
10. **LPSR Clock Gating & GT911 Overflow:** Always call `CLOCK_EnableClock(kCLOCK_Iomuxc_Lpsr)` before writing `IOMUXC_GPIO_LPSR_*` registers (`LPI2C5`, `FLEXCAN3`). In `GT911_ReadRawTouchData()`, reject `*touchPointNum > GT911_MAX_TOUCHES` and keep `readStatus` separate from the status-clear write.
11. **Latency Tuning (`DEMO_USE_ROTATE`):** Sizing `s_lvglBuffer` to `800×480` saves ~1 MB RAM; using `disp_drv.direct_mode = 1` (`full_refresh = 0`) + flushing only on `lv_disp_flush_is_last()` + precomputed `s_lutSourceX`/`s_lutSourceY` LUTs + skipping zeroed letterbox bars + `SCB_CleanDCache()` + `LV_DISP_DEF_REFR_PERIOD 16` / `LV_INDEV_DEF_READ_PERIOD 12` significantly reduces UI/touch latency.
12. **RTC Seeding:** `fsl_snvs_lp` is not in `drivers/`. `draw_RTC_Init()` now seeds from compiler `__TIME__`/`__DATE__` and advances via a 1 s LVGL timer in `cluster_view.c`.

---

## 6. FlexCAN3 Snapshot (`source/FlexCan_3.c`)

- Instance: `CAN3` (clock root `kCLOCK_Root_Can3`, OSC24M / 1)
- Pins: `GPIO_LPSR_00` (`FLEXCAN3_TX`), `GPIO_LPSR_01` (`FLEXCAN3_RX`)
- MBs: RX MB `9` (ID `0x321`, standard, data, DLC 8), TX MB `8` (ID `0x123`)
- Baud rate: SDK default (`1,000,000` bps in `FLEXCAN_GetDefaultConfig` — **verify against actual vehicle/test bus baud rate, e.g. 500 kbps**)
- Gap: `FLexCAN_3_Init()` and `FLexCAN_3_RX_Msg()` are **not called** in `main()`. Callback calls `FLexCAN_3_RX_Msg()` recursively to re-arm and stores `frame_RX.dataByte0` in `CAN_rx_Speed`, which nothing consumes.
- Missing: multi-ID dispatcher, bit/byte scaling, endianness conversion, DBC decoding, message rate monitoring, stale-data timeouts, `cluster_model` wiring.

---

## 7. Recommended Build-Out Order

1. **Verify baseline on board:** Clean/build Debug & Release in MCUXpresso; verify display, GT911 touch accuracy, buttons, overlays, and RPM arc on RK055HDMIPI4MA0.
2. **Keep `generated/` clean (optional):** Consider moving hand-written overlays/buttons out of `generated/events_init.c` so GUI Guider re-exports stay safe.
3. **Wire FlexCAN3 cleanly:**
   - Call `FLexCAN_3_Init()` and `FLexCAN_3_RX_Msg()` from `main()` (confirm bus baud rate).
   - Replace bare `CAN_rx_Speed` with a thread/ISR-safe ring buffer or double-buffered RX queue.
   - Add a signal decoder module (ID dispatcher + scaling + endianness) updating `cluster_model`.
4. **Add data freshness & quality state:** Per-signal timestamps (`s_tick` or PIT ms), fresh/stale/invalid states, and fallback UI indicators when CAN frames time out.
5. **Expand `cluster_view`:** Render `gear`, `fuel_percent`, `battery_percent`, `engine_temp_c`, and telltale warnings from `cluster_model` (not just speed/RPM).
6. **Optional RTOS migration:** Enable FreeRTOS with dedicated CAN RX and LVGL display tasks + queues once bare-metal CAN→UI flow is verified.
