# Antigravity Logs — `evkbmimxrt1170_lvgl_guider_cm7`

Project-specific log of discovered defects, root causes, fixes, and rules to prevent regressions.

---

## 2026-12-28 — GT911 Status-Byte Buffer Overflow & Masked I2C Read Error
- **Context:** `touchpanel/fsl_gt911.c` (`GT911_ReadRawTouchData()`)
- **Mistake / Failure:** `*touchPointNum = gt911Stat & GT911_STAT_POINT_NUMBER_MASK` could evaluate to `11–15`, overflowing `handle->pointReg[GT911_MAX_TOUCHES]` (`10`). Additionally, the `I2C_ReceiveFunc` point-data return code was overwritten by the subsequent `I2C_SendFunc` clearing `GT911_REG_STAT`.
- **Root Cause:** No bounds validation against `GT911_MAX_TOUCHES` before multiplying by `sizeof(gt911_point_reg_t)`, and a single `status` variable reused for both read and status-clear transactions.
- **Fix / Rule:** Reject `*touchPointNum > GT911_MAX_TOUCHES` (set `*touchPointNum = 0`, return `kStatus_Fail`), track point-read status in a separate `readStatus` variable, and return `readStatus` after clearing `GT911_REG_STAT` if the read failed.
- **Verified By:** Source inspection (`touchpanel/fsl_gt911.c:205-248`); MCUXpresso compile & on-board touch check pending.

## 2026-12-28 — Missing `kCLOCK_Iomuxc_Lpsr` Clock Enable Before LPSR Pin Mux
- **Context:** `board/pin_mux.c` (`BOARD_InitI2CPins`) and `source/FlexCan_3.c` (`BOARD_InitPins_CAN`)
- **Mistake / Failure:** Writing `GPIO_LPSR_04/05` (`LPI2C5`) and `GPIO_LPSR_00/01` (`FLEXCAN3`) IOMUXC registers without enabling `kCLOCK_Iomuxc_Lpsr`.
- **Root Cause:** On `MIMXRT1176`, LPSR IOMUXC registers require the `kCLOCK_Iomuxc_Lpsr` clock gate; previously only unused `pca9530.c` enabled it.
- **Fix / Rule:** Always call `CLOCK_EnableClock(kCLOCK_Iomuxc_Lpsr);` before configuring any `IOMUXC_GPIO_LPSR_*` pin mux or pad register.
- **Verified By:** Source inspection (`board/pin_mux.c:107`, `source/FlexCan_3.c:115`); MCUXpresso compile & on-board verification pending.

## 2026-12-28 — FlexCAN3 RX ISR Re-Arm Order, Unsynchronized TX Mutation & Ignored Status
- **Context:** `source/FlexCan_3.c` (`flexcan_callback`, `FLexCAN_3_RX_Msg`)
- **Mistake / Failure:** `flexcan_callback()` re-armed `FLexCAN_3_RX_Msg()` before copying `frame_RX.dataByte0`, mutated TX `frame.dataByte0` inside the RX ISR without synchronization, discarded the `FLEXCAN_TransferReceiveNonBlocking()` return status, and initialized `frame_RX.id` with `txIdentifier`.
- **Root Cause:** Re-arming non-blocking RX before consuming the received buffer creates a race with back-to-back frames; discarding status hides silent RX stalls.
- **Fix / Rule:** Copy `frame_RX` payload *before* re-arming RX, never mutate shared TX buffers inside the RX ISR, use `rxIdentifier` for RX MB setup, and capture transfer status in `status_Can`. Cast `volatile flexcan_frame_t *` explicitly when passing to SDK transfer structs.
- **Verified By:** Source inspection (`source/FlexCan_3.c:83-94, 270-294`); MCUXpresso compile & CAN bus verification pending.

## 2026-12-28 — `.cproject` Header Shadowing from Excluded `utilities/` Subfolders
- **Context:** `.cproject` Debug & Release `-I` include paths
- **Mistake / Failure:** `utilities/debug_console` and `utilities/str` were excluded from compilation yet remained in `-I` ahead of `utilities/`, shadowing older root headers with newer subfolder headers.
- **Root Cause:** Excluding a source folder in MCUXpresso does not remove its `-I` path.
- **Fix / Rule:** Whenever excluding duplicate SDK subfolders, also remove them from Debug and Release `-I` include paths.
- **Verified By:** `Select-String` confirmed zero remaining references to `utilities/debug_console` or `utilities/str` in `.cproject`.

## 2026-12-28 — Display Flush Overhead & Oversized Rotate Draw Buffer
- **Context:** `board/lvgl_support.c` (`s_lvglBuffer`, `DEMO_FlushDisplay`)
- **Mistake / Failure:** Double `DEMO_FLUSH_DCACHE()` per frame, ~1.84M integer divisions per frame in the `720×1280` rotation loop, and `s_lvglBuffer` allocated at `DEMO_FB_SIZE` (`720×1280×2`) instead of `800×480×2`.
- **Root Cause:** Unoptimized sample flush code and reusing `DEMO_FB_SIZE` for the logical landscape canvas.
- **Fix / Rule:** Size `s_lvglBuffer` / `disp_buf` to `LVGL_BUFFER_WIDTH * LVGL_BUFFER_HEIGHT`, flush D-cache only *after* CPU writes to `inactiveFrameBuffer`, and precompute `sourceX`/`sourceY` LUTs once.
- **Verified By:** Source inspection (`board/lvgl_support.c`); MCUXpresso build & on-board frame-rate/visual check pending.

## 2026-12-28 — Hand-Written Code in `generated/events_init.c` & Startup Order
- **Context:** `generated/events_init.c`, `source/cluster_view.h/.c`, `source/lvgl_guider.c`
- **Mistake / Failure:** `cluster_view_create()` and the Rider `"BACK TO DASHBOARD"` button lived inside `generated/events_init.c`, and `cluster_view_render()` ran before `cluster_view_create()`.
- **Root Cause:** Hand-editing generated files risks silent overwrite on GUI Guider re-export.
- **Fix / Rule:** Keep application screen creation and custom overlays inside `source/cluster_view.c`, call `cluster_view_create()` → `cluster_view_attach_rider_back_button()` → `cluster_view_render()` from `main()`, and leave `generated/events_init.c` minimal.
- **Verified By:** `Select-String` confirmed single definition of `cluster_view_attach_rider_back_button`; MCUXpresso build pending.

## 2026-12-28 — Bare-Metal `s_lvglTaskPending` & Uncalled Legacy Path Defects
- **Context:** `source/lvgl_guider.c`, `source/drawing_speed_RPM.c`
- **Mistake / Failure:** `main()` ignored `s_lvglTaskPending`; `display_rider_info()` and `roll_menu_animation()` lacked `return`; `draw_canvas()` skipped `lv_draw_line_dsc_init()`; `test_1()` mismatched `LV_IMG_CF_TRUE_COLOR_ALPHA` buffer sizes; `roll_menu_animation()` lacked NULL guards; `drawing_speed_update()` compared against `180U` instead of ride-mode max.
- **Root Cause:** Legacy demo code and missing critical-section gating when migrating to bare-metal MVC.
- **Fix / Rule:** Consume `s_lvglTaskPending` under `DisableGlobalIRQ()`/`EnableGlobalIRQ()`, initialize LVGL draw descriptors, match alpha canvas buffer macros, guard optional screen pointers, and derive demo speed caps from `cluster_model_mode_max_speed_kph()`.
- **Verified By:** Source inspection; MCUXpresso compile & on-board check pending.

## 2026-12-28 — Duplicate Edit Match Prevention (`source/cluster_view.c`)
- **Context:** Automated `edit_file` replacement on `update_blink_visuals();`
- **Mistake / Failure:** Target matched two call sites in `source/cluster_view.c`, temporarily duplicating `rider_back_btn_cb` and `cluster_view_attach_rider_back_button`.
- **Root Cause:** Insufficient surrounding context in the edit target.
- **Fix / Rule:** Include enclosing function context in `edit_file` targets and always verify replacement count in tool output.
- **Verified By:** Duplicate removed; `Select-String` confirmed single definition of each symbol.

## 2026-12-28 — Minor Cleanup Pass (`cluster_model.c`, `lv_conf.h`, `pin_mux.c`, `lvgl_support.c`, `FlexCan_3.c`)
- **Context:** Audit minor issues across model, LVGL config, I2C pin comments, GT911 touch/GPIO, and CAN TX cast.
- **Mistake / Failure:** Manual RPM adjustments were overwritten on derived refresh; `cluster_model_toggle_ready()` had a redundant `power_dw = 0;` branch; `lv_conf.h` duplicated `LV_USE_FONT_PLACEHOLDER` and enabled `LV_USE_GPU_NXP_PXP_AUTO_INIT` / `LV_BUILD_EXAMPLES` without PXP or `examples/`; `BOARD_InitI2CPins()` had stale `LPI2C2` comments; `BOARD_ConfigMIPIPanelTouchIntPin()` modified `GDIR` non-atomically; `DEMO_ReadTouch()` kept stale coords on I2C failure; `txXfer.frame` dropped `volatile`.
- **Root Cause:** Accumulated copy-paste edits and demo defaults.
- **Fix / Rule:** Track `s_rpm_override` in `cluster_model.c`; keep `lv_conf.h` flags aligned with present hardware/folders; guard `GPIO->GDIR` RMW with `DisableGlobalIRQ()`/`EnableGlobalIRQ()`; clear touch coords only on actual error (`!= kStatus_TOUCHPANEL_NotTouched`); cast `volatile flexcan_frame_t *` explicitly.
- **Verified By:** Targeted `Select-String` check on `lv_conf.h` and `pin_mux.c`; MCUXpresso build & on-board check pending.

## 2026-12-28 — On-Hardware UI & Touch Latency Reduction
- **Context:** `source/lv_conf.h`, `board/lvgl_support.c` (`DEMO_FlushDisplay`, `DEMO_FLUSH_DCACHE`, `disp_drv`)
- **Mistake / Failure:** On-board EVKB test showed noticeable UI/touch latency due to `disp_drv.full_refresh = 1`, `30 ms` refresh/indev polling, rewriting black letterbox rows every frame, and full `SCB_CleanInvalidateDCache()` on every frame.
- **Root Cause:** Full-screen redraw + full-cache invalidate on every tap/blink.
- **Fix / Rule:** In `DEMO_USE_ROTATE` mode use `disp_drv.direct_mode = 1` (`full_refresh = 0`) and only rotate/swap on `lv_disp_flush_is_last(disp_drv)` reading from `s_lvglBuffer[0]`; skip rewriting zeroed letterbox bars; use `SCB_CleanDCache()` (clean-only since LCDIF only reads); set `LV_DISP_DEF_REFR_PERIOD = 16` and `LV_INDEV_DEF_READ_PERIOD = 12`.
- **Verified By:** Confirmed `lv_disp_flush_is_last` present in LVGL 8.3.2 `lv_hal_disp.h`; MCUXpresso build & on-board latency check pending.
