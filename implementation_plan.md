# 1. LVGL Vehicle Cluster Implementation Plan

## Project Overview
This project implements an animated automotive/e-bike instrument cluster on the NXP MIMXRT1170-EVKB using LVGL 8.3.2, MIPI DSI display, FlexCAN3, and PIT timers.
## 1. CAN Integration

### 1.1 Driver Setup
- Enable CAN3 clock in system_MIMXRT1176_cm7.c
- Configure CAN3 pin muxing (GPIO_LPSR_01 for RX, GPIO_LPSR_00 for TX)
- Initialize CAN3 controller with appropriate baud rate
- Set up acceptance filter for ID 0x321 (as noted in about.md section 17)
- Create CAN message buffer structure for vehicle signals

### 1.2 Signal Decoding
- Define CAN signal database/DBC parser (per section 17 recommendations)
- Decode speed, RPM, battery, temperature, and fuel signals
- Support byte and bit scaling
- Implement endian conversion if needed
- Add timeout handling for missing messages
- Add message rate monitoring

### 1.3 GUI Integration
- Update speed gauge with decoded CAN speed value
- Update RPM gauge with decoded CAN RPM value
- Update fuel level arc with decoded CAN fuel value
- Update temperature display with decoded CAN temperature
- Update battery status display
- Connect CAN receive callback to UI update functions

## 2. UI Architecture Improvements

### 2.1 Model-View-Controller Separation
- Create structured cluster data structure to hold vehicle state
- Separate model updates from UI rendering
- Update UI only after receiving fresh data (add data-quality state)
- Implement stale/invalid frame detection

### 2.2 Animation System
- Replace busy animation counters with LVGL timers
- Decouple animation state from 1ms PIT timing
- Use LVGL's built-in timer mechanisms
- Reduce busy LVGL calls in animation loops

## 3. Scheduling and RTOS

### 3.1 FreeRTOS Integration
- Enable FreeRTOS task initialization
- Create dedicated display task
- Create dedicated CAN receive task
- Add thread-safe queues or ring buffers for data transfer
- Replace busy-wait loops with RTOS synchronization primitives

### 3.2 Task Priorities
- Configure interrupt priorities systematically
- Set appropriate task priorities for display vs CAN processing
- Add watchdog behavior for task monitoring
- Add startup and CAN diagnostic logging

## 4. Reliability Enhancements

### 4.1 CAN Communication
- Define controlled receive state machine
- Configure interrupt priorities systematically
- Use atomic state handling between interrupt and main context
- Add watchdog behavior
- Add startup and CAN diagnostic logging

### 4.2 Data Freshness
- Track last receive timestamp for each signal
- Implement data quality state (fresh/stale/invalid)
- Display warnings for stale data
- Add fallback values or default behaviors for missing data

## 5. Code Structure Updates

### 5.1 Key Variables (from about.md section 13)
Current shared variables that need protection:
- pitIsrFlag, pitIsrFlag_drawing, pitIsrFlag_drawing_date_time, pitIsrFlag_GUI
- drawing_screen, rider_screen, scroll_menu_screen
- drawing_speed_val, drawing_rpm_val, fuel_arc_value_red
- CAN_rx_Speed, rxComplete
- button_state_pressed, button_state_released

### 5.2 Protection Measures
- Mark CAN-related variables as `volatile`
- Add critical section protection when sharing between ISR and main
- Use atomic operations for flag updates
- Implement proper data validation before UI update

## 6. Build and Environment

### 6.1 Project Configuration
- Project is MCUXpresso IDE project for Cortex-M7 target
- Build artifacts: .elf, .axf, .map, .bin, .hex
- Debug launch configurations: J-Link, MCUXpresso LinkServer
- Build in Debug or Release configuration

### 6.2 Hardware Setup (from about.md section 15)
1. Connect RK055HDMIPI4MA0 display to MIPI LCD connector J48
2. Configure EVKB power and display jumpers per board manual
3. Import project into MCUXpresso IDE
4. Select Cortex-M7 target
5. Build Debug or Release
6. Download through J-Link or LinkServer
7. Reset and run the application

### 6.3 Optional CAN Connection
- CAN3 RX: GPIO_LPSR_01
- CAN3 TX: GPIO_LPSR_00
- Provide appropriate CAN transceiver and termination

## 7. Known Limitations (from about.md section 16)
- CAN data is not connected to the gauges
- Most displayed values are simulated
- Single-loop implementation can block during animation loops
- FreeRTOS initialization is disabled
- Touch initialization is commented out
- CAN transmission is disabled
- RTC is software-managed
- No CAN timeout or data-age detection
- Standard 8-byte CAN frames assumed
- Frame receive filtering limited to ID 0x321
- Many animation counters use 1-ms timing but include busy LVGL calls
- Several source files contain large sections of commented-out code
- Some variables are unprotected between interrupt and main context despite `volatile`

## 8. Recommended Future Improvements (from about.md section 17)

### CAN Improvements
- Define a CAN signal database or DBC parser
- Decode all speed, RPM, battery, temperature, and fuel signals
- Support multiple frame IDs
- Add byte and bit scaling
- Add endian conversion
- Add timeout handling
- Add message rate monitoring
- Add standard and extended CAN support
- Add CAN FD support where required

### UI Architecture
- Separate model, animation, and rendering layers
- Use a structured cluster data structure
- Update UI only after receiving fresh data
- Add data-quality state for stale or invalid frames

### Scheduling
- Enable an RTOS task if necessary
- Use dedicated display and CAN tasks
- Add thread-safe queues or ring buffers
- Replace busy animation counters with LVGL timers

### Reliability
- Move duplicate receive setup to a controlled receive state
- Configure interrupt priorities systematically
- Use atomic state handling
- Add watchdog behavior
- Add startup and CAN diagnostic logging

## 9. Implementation Priority Order

1. High Priority: CAN driver initialization and basic receive
2. High Priority: Signal decoding for speed and RPM
3. High Priority: GUI updates for speed and RPM gauges
4. Medium Priority: Fuel level and temperature signal decoding
5. Medium Priority: UI updates for fuel and temperature
6. Medium Priority: CAN timeout and data freshness detection
7. Low Priority: Full DBC parser and multi-frame ID support
8. Low Priority: RTOS task creation and scheduling
9. Low Priority: Complete UI architecture refactoring

## 10. Success Criteria

- [ ] CAN3 receives messages at expected baud rate
- [ ] Speed and RPM values updated from CAN data
- [ ] Fuel level displays correctly from CAN data
- [ ] Temperature displays correctly from CAN data
- [ ] Data freshness detection works (stale data shown appropriately)
- [ ] System remains stable under continuous CAN load
- [ ] No memory corruption or race conditions
- [ ] Build succeeds in both Debug and Release configurations

*Implementation Plan generated from MCUXpresso IDE LVGL Vehicle Cluster Project*
*Source: about.md documentation and evkbmimxrt1170_lvgl_guider_cm7 project structure*\n