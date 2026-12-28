# 2-Wheeler EV Scooter Digital Cluster — Implementation Plan

> **Target Platform:** NXP `MIMXRT1170-EVKB` (`MIMXRT1176` Cortex-M7), MCUXpresso IDE 25.6.136, SDK 2.13.0, LVGL 8.3.2
> **Reference Docs:** [docs/antigravity_logs.md](docs/antigravity_logs.md) (fixes & lessons), [docs/geminilearning.md](docs/geminilearning.md) (architecture notes)
> **Updated:** 2026-12-28

---

## 1. Current Baseline (Already Done)

The project is **bench-demo / POC ready (~80% of the UI foundation complete)**:

- **MVC UI Architecture:** `source/cluster_model.*`, `source/cluster_view.*`, and `source/cluster_animation.*` are implemented for an `800×480` dark EV scooter cockpit (`ECO`/`CITY`/`SPORT`, `READY`/`PARK`, `REGEN`, lights, turn/hazard, speed, battery %, range, kW, temp, ODO/Trip A).
- **Display & Touch:** `RK055HDMIPI4MA0` (`720×1280` portrait → `800×480` logical landscape) flush/touch inverse transforms verified. `s_lvglBuffer` sized to `800×480` (~1 MB RAM saved), redundant D-cache flush removed, and `sourceX`/`sourceY` LUTs eliminate per-pixel divisions.
- **High-Risk & Safe Code Fixes Applied:**
  - `touchpanel/fsl_gt911.c`: Bounds-checked `*touchPointNum` against `GT911_MAX_TOUCHES` and preserved point-read status.
  - `board/pin_mux.c` & `source/FlexCan_3.c`: Enabled `kCLOCK_Iomuxc_Lpsr` before LPSR pin muxing; fixed stale `LPI2C2` comments.
  - `source/FlexCan_3.c`: Copy `frame_RX.dataByte0` *before* re-arming RX, removed unsynchronized TX mutation inside RX ISR, fixed `rxIdentifier`, added explicit casts, captured `status_Can`.
  - `.cproject`: Removed header-shadowing `utilities/debug_console` and `utilities/str` include paths.
  - `generated/events_init.c` & `source/cluster_view.*`: Moved `cluster_view_create()` and Rider `"BACK TO DASHBOARD"` out of generated code into `source/cluster_view.c` / `main()`.
  - `source/lvgl_guider.c`: Atomic `DisableGlobalIRQ()`/`EnableGlobalIRQ()` gating on `s_lvglTaskPending`, plus legacy path fixes.
  - `source/cluster_model.c`, `source/lv_conf.h`, `board/lvgl_support.c`: Added `s_rpm_override`, cleaned `lv_conf.h` flags, atomic `GDIR` RMW, and touch error coordinate reset.

---

## 2. Feasibility Snapshot for a Real 2-Wheeler EV Scooter

| Subsystem | Readiness | Gap to Close |
| --- | --- | --- |
| **MCU / Compute** | **High** | `MIMXRT1176` has ample margin for `800×480` LVGL + CAN. |
| **UI / UX Layer** | **High** | Ready for telemetry binding; wire real RTC & tune button widths on panel. |
| **Display Panel** | **Medium** | Current dev panel is portrait-rotated; production needs **landscape-native, ≥800–1000 nits sunlit-readable** TFT + PWM auto-dimming. |
| **User Input** | **Low–Medium** | Currently GT911 touch only; real scooters need **physical handlebar switches / CAN keypad** (gloves, rain, vibration). |
| **Vehicle Data (FlexCAN3)** | **Low** | Unwired from `main()`/`cluster_model`; defaults to `1 Mbps`; no DBC decoder or timeout handling. |
| **Persistence (ODO/Trip)** | **Low** | RAM-only; resets on power loss. Needs FlexSPI NOR wear-leveled storage (or VCU/BMS master ODO). |
| **Safety & Reliability** | **Low** | No hardware watchdog (`WDOG`), no CAN bus-off recovery, no stale-data UI fallback (`--`). |
| **Automotive Hardware** | **Not Ready** | EVKB is lab-only; production needs automotive PSU (load-dump), protected CAN transceiver, ESD/EMC, IP65/IP67, wide-temp parts. |

---

## 3. Stage 1 — Live Bench Cluster (MVP, 1–2 Weeks)

### 3.1 Verify Baseline Build
- [x] Run clean **Debug** and **Release** builds in MCUXpresso IDE (confirm zero errors after recent fixes).
- [x] Verify display render speed, GT911 touch accuracy, mode/light/turn controls, and `BACK TO DASHBOARD` button on hardware *(working; minor UI/touch latency observed — see tuning items below)*.
- [ ] Decide on orphaned `freertos/` and `vglite/` folders + stale `.cproject` entries (`evkbmimxrt1170`, `VG_*` defines) and clean stale `Debug/` subfolders.

### 3.2 FlexCAN3 Live Integration
- [ ] Confirm scooter/test bus baud rate (`250 kbps` vs `500 kbps` vs `1 Mbps`) and configure explicitly in `FLexCAN_3_Init()`.
- [ ] Enable `FLexCAN_3_Init()` and `FLexCAN_3_RX_Msg()` in `main()`.
- [ ] Replace bare `CAN_rx_Speed` / `rxComplete` with an **ISR-safe ring buffer** (`can_rx_frame_t`).
- [ ] Add `source/can_decoder.c/.h`: multi-ID dispatcher, bit/byte scaling, endianness conversion, and signal mapping into `cluster_model` (Speed, SOC%, Range, Power/Current kW, Motor/BMS Temp, Mode, Lights, Turn/Hazard, Faults).
- [ ] Implement **CAN bus-off recovery** and error-counter logging.

### 3.3 Data Freshness & Fault States
- [ ] Track per-signal last-received timestamp (`s_tick` ms).
- [ ] Define quality state per signal: `FRESH`, `STALE` (> 500 ms timeout), `INVALID`.
- [ ] Display safe fallback UI (e.g., `--` for speed/range/SOC and a CAN fault icon) when critical frames time out — never freeze the last speed reading.

### 3.4 Clock & UI Polish
- [x] Replace hardcoded `"10:10"` in `cluster_view.c` with software/hardware RTC time (`draw_RtcTime` via 1 s LVGL timer).
- [x] Verify `"MODE: SPORT"` and `"LIGHT: HIGH"` button widths visually on `RK055HDMIPI4MA0`.
- [ ] Optional: adopt the modern dark EV cluster layout designed in `../digital_cluster_guiguider/` once ported to LVGL 8.3.2.

---

## 4. Stage 2 — On-Scooter Field Trial (2–4 Weeks)

### 4.1 Handlebar Inputs
- [ ] Add debounced GPIO or CAN keypad driver for **Mode**, **Lights (Low/High)**, **Turn L/R**, **Hazard**, and **Menu/Trip Reset** (keep touch optional/service-only).

### 4.2 Odometer & Trip Persistence
- [ ] Add wear-leveled **FlexSPI NOR flash** (or external EEPROM) storage module for `odometer_dkm`, `trip_dkm`, and user unit preference (`km/h` vs `mph`).
- [ ] Save on key-off / brownout detect (plus periodic write-throttled checkpoint to protect flash endurance), or read master ODO from VCU/BMS over CAN.

### 4.3 Watchdog, Boot & Power Management
- [ ] Enable **hardware watchdog (`WDOG`)** fed only when main loop + LVGL + CAN decoder stay healthy.
- [ ] Keep cold-boot splash-to-speedometer time **< 1.5 s**.
- [ ] Add **backlight PWM dimming** (day/night mode tied to headlight state or ambient light sensor).
- [ ] Optional: enable **FreeRTOS** with dedicated CAN RX and LVGL display tasks + queues if timing complexity grows.

### 4.4 Display Upgrade Path
- [ ] Transition from portrait `RK055HDMIPI4MA0` to a **landscape-native (`800×480` or `1024×600`), ≥800–1000 nits** TFT with optical bonding to remove CPU rotation overhead and ensure sunlight readability.

---

## 5. Stage 3 — Production Hardware & Compliance

- [ ] Custom carrier PCB around `MIMXRT1176` (or cost-optimized `RT1062` / `MCX N` if no 3D/navigation).
- [ ] Automotive 12 V → 5 V/3.3 V power supply (reverse polarity, transient/load-dump protection).
- [ ] Protected/isolated **CAN transceiver** + ESD protection on all harness pins.
- [ ] **IP65/IP67** sealed enclosure, vibration mounting, and **-20 °C to +70 °C** component ratings.
- [ ] EMC/EMI pre-compliance testing and field durability testing (rain, glare, cold start, cranking/inrush dips).

---

## 6. Success Criteria

### Bench MVP (Stage 1)
- [ ] Clean **Debug** and **Release** builds in MCUXpresso IDE.
- [ ] FlexCAN3 receives live frames at the confirmed bus baud rate with zero dropped frames under load.
- [ ] Speed, SOC%, range, power, temperature, mode, lights, and turn signals update `cluster_view` from CAN.
- [ ] Disconnecting CAN triggers stale-data fallback (`--` / fault indicator) within 500 ms.
- [ ] Top-bar clock displays live RTC time (not hardcoded `"10:10"`).

### On-Scooter Prototype (Stage 2)
- [ ] All rider controls operate reliably from physical handlebar inputs with gloves/wet conditions.
- [ ] Odometer & Trip A persist accurately across power cycles.
- [ ] Hardware watchdog recovers cleanly from injected lockups; CAN recovers from bus-off.
- [ ] Cold boot to usable speedometer in **< 1.5 s**.
- [ ] Display remains legible in direct sunlight with working day/night dimming.
