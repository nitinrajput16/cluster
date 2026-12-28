# Project Learning Notes — Buffy Review

> Third learning note for `evkbmimxrt1170_lvgl_guider_cm7`. I checked the C
> source directly and compared it with the other docs in this folder. Facts
> that were only read from code are marked; nothing here was tested on hardware.

---

## 1. What I Checked

- Read all files in `evkbmimxrt1170_lvgl_guider_cm7/docs/`.
- Read `doc/about.md`, `doc/learning.md`, and `implementation_plan.md`.
- Read `source/lvgl_guider.c` (`main()` and PIT ISR), `cluster_model.c/.h`,
  `cluster_view.c`, `cluster_animation.c`, `drawing_speed_RPM.c`,
  `generated/events_init.c`, `source/FlexCan_3.c`, and `board/display_support.h`.
- Searched `source/lv_conf.h`, `.cproject` references, and
  `board/lvgl_support.c` touch handling.

I did not build the project or run it on the EVKB.

---

## 2. Confirmed Active Behavior (from source)

### Startup (`source/lvgl_guider.c`, `main()`)

The active flow matches `about.md` and `alllearning.md`:

1. MPU, clocks, display slice reset, UART/I2C/MIPI/CAN pin setup, touch I2C init.
2. `DEMO_SetupTick()` → SysTick at 1 ms, `SysTick_Handler()` calls
   `lv_tick_inc(LVGL_TICK_MS)`.
3. `lv_port_pre_init()`, `lv_init()`, `lv_port_disp_init()`,
   `lv_port_indev_init()`.
4. PIT1 Ch0 = 1 s, Ch1 = 1 ms, both started with `PIT_LED_HANDLER`.
5. `RTC_Init()`, `draw_RTC_Init()`.
6. `setup_ui()`, `cluster_model_init()`, copy model speed/RPM into
   `drawing_speed_val` / `drawing_rpm_val`, `cluster_view_render()`,
   `events_init()`, `custom_init()`, one `lv_task_handler()`.
7. `lv_scr_load(guider_ui.screen_drawing)` and
   `cluster_animation_set_rpm(cluster_model_get()->engine_rpm)`.
8. Loop: `lv_task_handler(); __asm volatile ("nop");`.

Notes:
- `BOARD_InitPins_CAN()` is called, but `FLexCAN_3_Init()` and
  `FLexCAN_3_RX_Msg()` are **not** called. CAN is inactive at runtime.
- `s_lvglTaskPending` is set every 5 SysTick ticks in `SysTick_Handler()` but
  nothing reads it. It is unused state.

### Touch controls (`generated/events_init.c`)

- All buttons are created at runtime under `screen_drawing_container_drawing`
  (and one under `Rider_screen_container_rider`).
- Actions: speed -/+, RPM -/+, MENU overlay, OPTIONS overlay, Dashboard,
  Rider information, Options, unit toggle, reset gauges, Close, Back to
  dashboard.
- Button labels use `lv_font_montserrat_12` (the 12 px font is enabled in
  `source/lv_conf.h`; the 24 px font is disabled).
- Menu and Options are overlay objects sized 800x480, created once and hidden.
- Rider information switches screen with `lv_scr_load(guider_ui.Rider_screen)`.

### Model / View / Animation

- `cluster_model.c` stores speed in km/h (0–180), RPM (0–18000), gear, fuel
  percent, battery percent, engine temp, and mph flag.
- Defaults: 65 km/h, 5000 RPM, gear 1, fuel 100, battery 100, temp 85, km/h.
- In mph mode, each speed step converts 1 mph to about 1.61 km/h with rounding.
  The stored value stays km/h; only the view converts for display.
- `cluster_model_reset_gauges()` resets **only** speed (65) and RPM (5000).
  It does not reset gear, fuel, battery, temperature, or the mph flag.
- `cluster_view_render()` writes speed value, unit text, and RPM/100 to labels.
- `cluster_animation_set_rpm()` animates `screen_drawing_arc_indicator`
  0–270 over 180 ms with ease-out.
- `drawing_speed_adjust()` and `drawing_rpm_adjust()` call the model, copy back
  to the legacy globals, re-render the view; the RPM setter also starts the arc
  animation.

### PIT ISR (`PIT_LED_HANDLER`)

- Ch0 (1 s): sets `pitIsrFlag`, `pitIsrFlag_drawing`,
  `pitIsrFlag_drawing_date_time`, increments `first_screen` to 5, increments
  `rider_screen_info` (up to 8), increments `drawing_screen_timer`.
- Ch1 (1 ms): sets `pitIsrFlag_GUI` every 500 ticks, increments legacy
  animation counters when their enable flag is set.
- Ends with `__DSB()`.
- The active main loop does not consume these flags; they are legacy.

---

## 3. Code Issues I Found in Review

1. **`source/FlexCan_3.c` RX frame metadata uses the TX ID.**
   `FLexCAN_3_RX_Msg()` sets `frame_RX.id = FLEXCAN_ID_STD(txIdentifier)`.
   The RX MB filter is set to `rxIdentifier` (0x321), so the receive should use
   `rxIdentifier`. This is not active today because CAN is not started in
   `main()`, but it should be fixed before CAN is wired in.
2. **CAN callback re-arms RX from the callback and increments its own
   `frame.dataByte0`.** The callback calls `FLexCAN_3_RX_Msg()` again and does
   `frame.dataByte0++` (wrapping at 250). That auto-incremented byte is only
   sent if `FLexCAN_3_TX_Msg()` is used. This is demo logic, not a protocol
   parser.
3. **Legacy `drawing_speed_rpm_update()` writes the Gear label from the PIT
   flag `pitIsrFlag_drawing`.** It is not called from the active main loop, but
   the 1 s PIT ISR still sets that flag. Any future re-enable should expect
   stale flag state.
4. **Unused global `s_cluster` fields.** `gear`, `fuel_percent`,
   `battery_percent`, and `engine_temp_c` have no view binding and no update
   path in the active UI.
5. **`drawing_speed_val` / `drawing_rpm_val` are duplicated state.** The model
   is the source of truth, but the legacy globals are still mirrored on every
   control action. Keep them in sync or remove them.
6. **`options` overlay unit button label** only updates when the unit toggles
   in the UI. If the unit is changed by any future path, the label will be
   stale until the next toggle.

---

## 4. Doc Discrepancies

- `doc/about.md` still describes the old demo loop
  (`Set_drawing_demo` → `scroll_menu_animation` → `rider_animation` →
  `display_rider_info`) and says touch init is commented out. The active code
  starts `screen_drawing` directly and touch init **is** called.
- `doc/learning.md` is identical to `docs/geminilearning.md` and lives outside
  the project folder. Treat both as copies, not separate evidence.
- `implementation_plan.md` says "Touch initialization is commented out" in
  section 7 and lists model/render separation as future work in section 8. Both
  are already done in `source/cluster_model.c`, `cluster_view.c`,
  `cluster_animation.c`.
- `implementation_plan.md` section 5 says to mark CAN variables `volatile`.
  `CAN_rx_Speed`, `rxComplete`, and `txComplete` are already `volatile`.
- `docs/alllearning.md` section 2 correctly warns that the root `doc/about.md`
  is the older demo description.
- `docs/about.md` and `docs/working.md` match the active code path.

---

## 5. Practical Next Steps (unchanged from earlier notes)

1. Build Debug and Release in MCUXpresso; confirm no `-ffreestanding` in the
   compiler command line.
2. Flash and check: startup screen, touch buttons, unit toggle, reset, Rider
   screen return, RPM arc.
3. Fix `frame_RX.id` in `FlexCan_3.c` to use the RX identifier before enabling
   CAN.
4. When wiring CAN, add a small decoder module that updates `cluster_model`
   from the main loop (or a queue), not from the ISR.
5. Add a timeout/age field to the model for stale-data handling.

---

## 6. Hard Rules for Future Edits

- Do not change `chatgptlearning.md` or `geminilearning.md`; they are private
  notes. Only update `alllearning.md` when shared lessons change.
- Keep `generated/events_init.c` changes in mind: GUI Guider regeneration will
  overwrite them.
- Keep button labels on `lv_font_montserrat_12`.
- Never call `lv_*` APIs from an interrupt or non-UI task.
