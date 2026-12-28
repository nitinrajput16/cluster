# LVGL Vehicle Cluster Project Documentation

## 1. Project Overview

This project implements an animated automotive/e-bike instrument cluster on the NXP MIMXRT1170-EVKB using:

- Cortex-M7 core
- LVGL 8.3.2
- NXP RK055HDMIPI4MA0 MIPI DSI display
- FlexCAN3
- PIT timers
- LVGL GUI Guider-generated UI
- NXP MCUXpresso IDE and SDK 2.13.0

The demonstration displays vehicle information and simulated animations, including:

- Speed and RPM
- Fuel level
- Battery status
- Temperature
- Clock and date
- Odometer
- Warning indicators
- Left/right animations
- Rider and menu screens
- CAN receive demonstration

For detailed project findings, source locations, current limitations, and
debugging notes, see [`learning.md`](learning.md).

> **Current working-tree behavior:** firmware startup loads a custom dark-cockpit
> button-based **electric scooter UI** (`cluster_view_get_screen()` in
> `source/cluster_view.c`) directly. Ride modes (`ECO`/`CITY`/`SPORT`), speed,
> battery simulation, lights, turn/hazard signals, `READY`/`PARK`, `REGEN`, and
> Trip/Settings/Menu overlays are all controlled via on-screen touch buttons.
> See [`working.md`](working.md) for the change log and verification status.

---

## 2. Hardware

| Component | Purpose |
|---|---|
| MIMXRT1170-EVKB | Main controller and Cortex-M7 application |
| MIMXRT1176 CM7 | Executes the cluster firmware |
| RK055HDMIPI4MA0 | 5.5-inch MIPI DSI touch display |
| CAN3 | Vehicle communication interface |
| PIT1 | 1-second and 1-millisecond software timing |
| MIPI DSI/LCDIFv2 | Display output |
| LPUART | Debug console |
| RTC variables | Software clock and date |

The display connects to MIPI LCD connector J48.

---

## 3. Software Architecture

The active gauges use three small layers:

- `source/cluster_model.c` owns the structured `cluster_data_t` electric scooter
  state (speed, RPM, ride mode `ECO`/`CITY`/`SPORT`, headlight mode, `READY`/`PARK`,
  `REGEN`, turn/hazard signals, battery %, estimated range, power, temp, ODO, Trip A).
- `source/cluster_view.c` builds and renders the modern `800×480` dark-cockpit
  button-based scooter UI, overlays (`MENU`, `SETTINGS`, `TRIP & STATS`), and
  handles button callbacks + the 450 ms turn/hazard blink LVGL timer.
- `source/cluster_animation.c` provides a reusable `cluster_animation_animate_arc()`
  helper for smooth speed and power arc transitions.
- `generated/events_init.c` is intentionally minimal (no hand-written UI code) so GUI Guider re-exports stay safe; `cluster_view_create()` and `cluster_view_attach_rider_back_button()` are called directly from `main()`.
- `source/draw_Task.c` provides the software RTC (`draw_RtcTime`), now seeded from compiler `__TIME__`/`__DATE__` in `draw_RTC_Init()` and ticked every 1 s by an LVGL timer (`s_clock_timer`) inside `source/cluster_view.c`.
- `board/lvgl_support.c` runs `DEMO_USE_ROTATE` with `s_lvglBuffer` sized to `800×480`, `disp_drv.direct_mode = 1` (`full_refresh = 0`), precomputed `s_lutSourceX`/`s_lutSourceY` LUTs, skipped black letterbox redraws, and `SCB_CleanDCache()`.
- `source/lv_conf.h` uses `LV_DISP_DEF_REFR_PERIOD 16`, `LV_INDEV_DEF_READ_PERIOD 12`, `LV_USE_GPU_NXP_PXP_AUTO_INIT 0`, `LV_BUILD_EXAMPLES 0`, and a single `LV_USE_FONT_PLACEHOLDER 1`.
- See [`antigravity_logs.md`](antigravity_logs.md) for the fix/mistake log and `../implementation_plan.md` for the 2-wheeler EV scooter roadmap.

```text
Reset
  |
  v
startup_mimxrt1176_cm7.c
  |
  v
main()
  |
  +-- Board clock and MPU setup
  +-- Display controller setup
  +-- LVGL initialization
  +-- PIT initialization
  +-- RTC initialization
  +-- GUI and touch initialization
  +-- Cluster model initialization
  |
  v
LVGL event loop
  |
  +-- Button callbacks update the model
  +-- View renders current model values
  +-- Animation layer moves the RPM arc
```

---

# 4. Startup Process

## 4.1 Startup File

The startup file is `startup_mimxrt1176_cm7.c`.

The reset sequence performs:

1. Disables interrupts.
2. Sets the initial main stack pointer.
3. Calls `SystemInit()` or performs direct board initialization.
4. Disables watchdogs.
5. Copies initialized `.data` into RAM.
6. Clears the `.bss` memory section.
7. Configures the interrupt vector table.
8. Initializes C/C++ runtime code.
9. Re-enables interrupts.
10. Calls `main()`.

The startup file also contains the interrupt vector table and default weak handlers for Cortex-M exceptions and peripheral interrupts.

---

# 5. Main Application

The application entry point is `main()`.

## Initialization sequence

```c
BOARD_ConfigMPU();
BOARD_BootClockRUN();
SRC_AssertSliceSoftwareReset(SRC, kSRC_DisplaySlice);

BOARD_InitLpuartPins();
BOARD_InitI2CPins();
BOARD_InitDebugConsole();
BOARD_InitPins_CAN();
```

These calls initialize memory protection, clocks, display reset, debug UART, pin multiplexing, and CAN pins.

## LVGL initialization

```c
lv_port_pre_init();
lv_init();
lv_port_disp_init();
lv_port_indev_init();
```

LVGL, the display port, and GT911 touch input are initialized before any application screen is created.

## PIT initialization

PIT channel 0 runs at 1 second:

```c
PIT_SetTimerPeriod(
    DEMO_PIT_BASEADDR,
    DEMO_PIT_CHANNEL,
    USEC_TO_COUNT(1000000U, PIT_SOURCE_CLOCK));
```

PIT channel 1 runs at 1 millisecond:

```c
PIT_SetTimerPeriod(
    DEMO_PIT_BASEADDR,
    DEMO_PIT_GUI_CHANNEL,
    MSEC_TO_COUNT(1U, PIT_SOURCE_CLOCK));
```

Both channels are started and connected to `PIT_LED_HANDLER()`.

## GUI initialization

```c
RTC_Init();
draw_RTC_Init();

setup_ui(&guider_ui);
cluster_model_init();
drawing_speed_val = (uint8_t)cluster_model_get()->speed_kph;
drawing_rpm_val = (uint8_t)(cluster_model_get()->engine_rpm / 100U);
events_init(&guider_ui);
cluster_view_create();
cluster_view_attach_rider_back_button(guider_ui.Rider_screen_container_rider);
cluster_view_render();
custom_init(&guider_ui);

lv_scr_load(cluster_view_get_screen());
lv_task_handler();  // Initial frame render
```

The main loop gates `lv_task_handler()` atomically on `s_lvglTaskPending` (set every 5 ms by `SysTick_Handler`) using `DisableGlobalIRQ()`/`EnableGlobalIRQ()`.

## Hardware & Build Verification Status (2026-12-28)

- Clean **Debug** and **Release** builds pass in MCUXpresso IDE.
- Verified on `MIMXRT1170-EVKB` + `RK055HDMIPI4MA0`: display rendering, GT911 touch accuracy, `MODE: SPORT`, `LIGHT: HIGH`, turn/hazard controls, and `BACK TO DASHBOARD`.
- High-risk, safe Major, and Minor audit fixes applied (GT911 bounds/error preservation, `kCLOCK_Iomuxc_Lpsr` clock enable, FlexCAN3 RX ISR re-arm order, `.cproject` `-I` header-shadowing removal, `direct_mode = 1` + LUT latency optimizations, `s_rpm_override`, and `__TIME__`/`__DATE__` RTC seed).

## CAN initialization

The FlexCAN3 driver remains in the project, but CAN initialization and receive
are not called by the current active `main()` path. Gauge values are currently
controlled through the touch UI.

---

# 6. Main Runtime Loop

The active main loop is:

```c
while (1)
{
    lv_task_handler();
}
```

## Current sequence

The LVGL handler dispatches touch events and runs the RPM arc animation.
Button callbacks update the model and ask the view to render its current values.
The menu and options panels are event-driven overlays; Rider Information is a
separate generated screen with a return button. Legacy demo functions remain in
the source tree but are not called from this main loop.

---

# 7. Timing and Animation System

## 7.1 One-second PIT channel

`PIT_LED_HANDLER()` processes channel 0.

Every second it:

- Sets `pitIsrFlag`
- Sets `pitIsrFlag_drawing`
- Sets `pitIsrFlag_drawing_date_time`
- Advances the startup first-screen counter
- Updates rider information counters
- Advances the RTC/drawing counters

The application processes these flags in the cluster loop.

## 7.2 One-millisecond PIT channel

Channel 1 increments animation counters:

```text
rider_screen
scroll_menu_screen
roller_menu_screen
drawing_screen
drawing_screen_arc
right_drawing_screen
fuel_drawing_screen_arc
drawing_speed_rpm
battery_drawing_screen
temp_drawing_screen
```

A function can therefore create a delay without a blocking fixed CPU delay:

```c
drawing_screen = 0;
drawing_screen_inc_enable = 1;

while (drawing_screen < 600)
{
    lv_task_handler();
}

drawing_screen_inc_enable = 0;
```

The PIT ISR increments `drawing_screen` once per millisecond.

## 7.3 LVGL SysTick

`DEMO_SetupTick()` configures Cortex-M SysTick for LVGL.

`SysTick_Handler()` calls:

```c
lv_tick_inc(LVGL_TICK_MS);
```

This provides LVGL’s internal time base for timers and animations.

---

# 8. Display and LVGL Subsystem

The LVGL port provides:

- Frame-buffer management
- MIPI DSI flushing
- LCDIFv2 integration
- Cache handling
- Display rotation or buffering
- LVGL draw-buffer initialization
- Optional touch input

The main display integration is in `lvgl_support.c`.

Generated UI objects are referenced through `guider_ui`, for example:

- `guider_ui.screen_Dial_meter`
- `guider_ui.screen_Speed_Label`
- `guider_ui.screen_drawing`
- `guider_ui.rider_selected_screen`
- `guider_ui.screen_High_Beam`
- `guider_ui.screen_Engine`
- `guider_ui.screen_Battery`

Generated UI code is stored in:

- `custom/`
- `generated/`

---

# 9. Cluster Data and Animations

## 9.1 Speed and RPM

The active drawing gauge initializes speed to 65 km/h and RPM to 5,000 RPM
(the displayed RPM number is in hundreds). Tap controls in `generated/events_init.c`
adjust the readings: speed changes by 1 in the selected display unit and RPM by
100 RPM. Speed is stored in km/h and limited to 180 km/h; RPM is limited to
18,000. The RPM arc animates independently. Model, view, and animation code are
in `cluster_model.c`, `cluster_view.c`, and `cluster_animation.c`.

The **Menu** button opens Dashboard, Rider Information, and Options. The
**Options** button opens the speed unit toggle (km/h/mph) and gauge reset.
Rider Information has a Back to Dashboard button.

The old simulation functions remain in the source tree for reference, but the
active main loop no longer invokes the demonstration sequence. CAN data is not
connected to these manual controls.

## 9.2 Clock and date

`RTC_Init()` initializes the software date/time.

Initial values are:

```text
10:10:00
3 June 2022
```

`RTC_Animate()` increments seconds, minutes, hours, and date fields. It includes overflow handling for:

- Seconds
- Minutes
- Hours
- Month lengths
- Month rollover
- Year rollover

## 9.3 Odometer

Odometer values and animation functions are implemented in `Screen_Task.c`.

The display is periodically updated once every two PIT channel-0 events.

## 9.4 Warning indicators

`Screen_teltail_Animate()` rotates between combinations of:

- High-beam indicator
- Engine indicator
- Fuel indicator
- Battery indicator
- Hidden state

It advances through eight states every second.

## 9.5 Drawing modules

| Module | Responsibility |
|---|---|
| `arc_line.c` | Main speed/fuel arc drawing |
| `Battery_draw.c` | Battery animation |
| `Temp_draw.c` | Temperature animation |
| `drawing_speed_RPM.c` | RPM and speed text/animation |
| `left_place_draw.c` | Left-side graphics |
| `right_place_draw.c` | Right-side graphics |
| `Meter_line_draw.c` | Gauge or meter lines |
| `draw_Task.c` | Drawing-screen RTC and date updates |
| `Triangle_draw.c` | Additional drawing objects |

These modules contain legacy drawing and animation helpers. The active main
loop services LVGL and touch events; it does not repeatedly call the former
`Set_drawing_demo()` sequence.

---

# 10. CAN Subsystem

CAN implementation is in `FlexCan_3.c`.

## 10.1 CAN configuration

| Setting | Current value |
|---|---|
| FlexCAN instance | CAN3 |
| Receive ID | `0x321` |
| Transmit ID | `0x123` |
| Format | Standard CAN |
| Frame type | Data |
| DLC | 8 bytes |
| Receive message buffer | 9 |
| Transmit message buffer | 8 |
| Default baud rate | SDK default value |
| CAN FD | Optional, only if compiled with `USE_CANFD` |

CAN3 uses GPIO_LPSR_00 as TX and GPIO_LPSR_01 as RX.

## 10.2 Receive behavior

The receive callback:

```c
CAN_rx_Speed = frame_RX.dataByte0;
rxComplete = true;
```

It only reads byte 0 of a standard 8-byte frame.

The callback restarts the receive operation for the next frame.

## 10.3 Transmit behavior

`FLexCAN_3_TX_Msg()` constructs and sends a frame using the configured TX identifier.

The application currently disables the transmit call:

```c
// FLexCAN_3_TX_Msg();
```

## 10.4 CAN UI integration status

The CAN receive implementation currently is only a demonstration:

- `CAN_rx_Speed` receives the first data byte.
- No function uses `CAN_rx_Speed`.
- Speed remains locally simulated.
- RPM remains locally simulated.
- Battery remains locally simulated.
- Temperature remains locally simulated.
- Fuel remains locally simulated.
- There is no DBC parsing.
- There is no scaling or signal extraction.
- There is no frame-ID dispatcher.
- There is no stale-frame timeout.

Therefore, it is not currently a complete vehicle CAN protocol implementation.

---

# 11. FreeRTOS and Scheduling

FreeRTOS code is present but disabled in the main function.

The original LVGL task implementation is commented out:

```c
// stat = xTaskCreate(AppTask, "lvgl", ...);
// vTaskStartScheduler();
```

The current implementation runs as a **bare-metal/cooperative single loop**:

```c
while (1)
{
    lv_task_handler();
}
```

PIT and CAN interrupts provide asynchronous events and counters, but GUI work is still processed primarily by the main loop.

---

# 12. User Interface Flow

## Active startup

- Board clocks, display, LVGL, and GT911 touch input are initialized.
- Generated UI objects and event callbacks are created.
- `screen_drawing` is loaded directly.
- Speed starts at 65; RPM starts at 50 (5,000 RPM).
- The main loop continuously calls the LVGL task handler.

## Touch controls

- Speed and RPM have large decrement/increment buttons.
- Menu opens dashboard, rider information, and options actions.
- Options toggles km/h and mph or restores the initial gauge values.
- The rider screen provides a button back to the gauge.

Legacy menu and animation demo functions remain in source but are not called
from the active main loop. Menu and Rider Information are available through the
new touch buttons.

---

# 13. Important Shared Variables

| Variable | Purpose |
|---|---|
| `pitIsrFlag` | 1-second application event |
| `pitIsrFlag_drawing` | Drawing update event |
| `pitIsrFlag_drawing_date_time` | Drawing clock update event |
| `pitIsrFlag_GUI` | 500-millisecond GUI event |
| `drawing_screen` | Drawing animation counter |
| `rider_screen` | Rider animation counter |
| `scroll_menu_screen` | Menu animation counter |
| `drawing_speed_val` | Touch-adjusted speed value (km/h) |
| `drawing_rpm_val` | Touch-adjusted RPM value (hundreds of RPM) |
| `fuel_arc_value_red` | Fuel arc value |
| `CAN_rx_Speed` | Received first CAN data byte |
| `rxComplete` | CAN receive completion flag |
| `button_state_pressed` | Button pressed state |
| `button_state_released` | Button released state |

---

# 14. Build and Environment

The project is an MCUXpresso IDE project for the Cortex-M7 target.

Typical build artifacts:

- `.elf`
- `.axf`
- `.map`
- `.bin`
- `.hex`
- debugger launch configuration

Debug launch configurations are present for:

- J-Link
- MCUXpresso LinkServer

The project may be built in Debug or Release configuration.

---

# 15. Hardware Setup

1. Connect the RK055HDMIPI4MA0 display to MIPI LCD connector J48.
2. Configure EVKB power and display jumpers as specified in the board manual.
3. Import the project into MCUXpresso IDE.
4. Select the Cortex-M7 target.
5. Build Debug or Release.
6. Download through J-Link or LinkServer.
7. Reset and run the application.

Optional CAN connection:

- CAN3 RX: GPIO_LPSR_01
- CAN3 TX: GPIO_LPSR_00
- Provide appropriate CAN transceiver and termination.

---

# 16. Known Limitations

- CAN data is not connected to the gauges.
- Gauge values are manually controlled; CAN-fed live values are not wired in.
- Legacy demo animation functions can block if re-enabled in the main loop.
- FreeRTOS initialization is disabled.
- Touch input depends on the MIPI panel's GT911 controller. If it fails to
  initialize, the display continues without touch input and logs a diagnostic.
- CAN transmission is disabled.
- The RTC is software-managed.
- There is no CAN timeout or data-age detection.
- Standard 8-byte CAN frames are assumed.
- Frame receive filtering is limited to ID `0x321`.
- Many animation counters use 1-ms timing but include busy LVGL calls.
- Several source files contain large sections of commented-out code.
- Some variables are unprotected between interrupt and main context despite `volatile`.

---

# 17. Recommended Future Improvements

## CAN

- Define a CAN signal database or DBC parser.
- Decode all speed, RPM, battery, temperature, and fuel signals.
- Support multiple frame IDs.
- Add byte and bit scaling.
- Add endian conversion.
- Add timeout handling.
- Add message rate monitoring.
- Add standard and extended CAN support.
- Add CAN FD support where required.

## UI architecture

- Add data-quality state for stale or invalid CAN frames.
- Feed the model from decoded CAN values when CAN mapping is defined.

## Scheduling

- Enable an RTOS task if necessary.
- Use dedicated display and CAN tasks.
- Add thread-safe queues or ring buffers.
- Replace busy animation counters with LVGL timers.

## Reliability

- Move duplicate receive setup to a controlled receive state.
- Configure interrupt priorities systematically.
- Use atomic state handling.
- Add watchdog behavior.
- Add startup and CAN diagnostic logging.

---

## 18. Summary

The project is a modern button-based **electric scooter LVGL cluster** running
on bare-metal Cortex-M7 with touch-controlled telemetry and overlays. It is not
yet wired to live vehicle CAN frames.

It currently provides:

- MIPI display output (`720×1280` panel hosting an `800×480` logical canvas)
- Modern dark-cockpit EV scooter UI with dual animated arcs and tactile buttons
- Ride modes (`ECO`/`CITY`/`SPORT`), `READY`/`PARK`, `REGEN`, lights, turn/hazard
- Battery/range card, power/temp/ODO/Trip A card, and `MENU`/`SETTINGS`/`TRIP` overlays
- `km/h` ↔ `mph` (and `km` ↔ `mi`) unit conversion
- PIT timing and software RTC helpers
- CAN3 driver source (not started by the active main loop)

For a production implementation, the next major step is to feed the model with
decoded CAN signals and add explicit data freshness and error handling.
