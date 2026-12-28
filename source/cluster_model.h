#ifndef CLUSTER_MODEL_H
#define CLUSTER_MODEL_H

#include <stdbool.h>
#include <stdint.h>

typedef enum
{
    RIDE_MODE_ECO = 0,
    RIDE_MODE_CITY,
    RIDE_MODE_SPORT
} scooter_ride_mode_t;

typedef enum
{
    LIGHT_OFF = 0,
    LIGHT_LOW,
    LIGHT_HIGH
} scooter_light_mode_t;

typedef struct
{
    /* Core telemetry */
    uint16_t speed_kph;
    uint16_t engine_rpm;
    uint8_t gear;
    uint8_t fuel_percent;
    uint8_t battery_percent;
    int16_t engine_temp_c;
    bool speed_in_mph;

    /* Electric scooter state */
    scooter_ride_mode_t ride_mode;
    scooter_light_mode_t light_mode;
    bool ready_to_ride;
    bool regen_enabled;
    bool turn_left;
    bool turn_right;
    bool hazard;
    uint16_t range_km;
    int16_t power_dw;        /* Power in deci-kW (e.g. 24 = 2.4 kW, -12 = -1.2 kW regen) */
    uint32_t odometer_dkm;   /* Odometer in tenths of km (e.g. 12456 = 1245.6 km) */
    uint32_t trip_dkm;       /* Trip in tenths of km (e.g. 184 = 18.4 km) */
} cluster_data_t;

void cluster_model_init(void);
const cluster_data_t *cluster_model_get(void);

uint16_t cluster_model_mode_max_speed_kph(scooter_ride_mode_t mode);
const char *cluster_model_mode_name(scooter_ride_mode_t mode);
const char *cluster_model_light_name(scooter_light_mode_t mode);

void cluster_model_adjust_speed(int8_t delta);
void cluster_model_adjust_rpm(int8_t delta_hundreds);
void cluster_model_adjust_battery(int8_t delta_percent);
void cluster_model_cycle_ride_mode(void);
void cluster_model_cycle_light_mode(void);
void cluster_model_toggle_ready(void);
void cluster_model_toggle_regen(void);
void cluster_model_toggle_turn_left(void);
void cluster_model_toggle_turn_right(void);
void cluster_model_toggle_hazard(void);
void cluster_model_toggle_speed_unit(void);
void cluster_model_reset_trip(void);
void cluster_model_reset_gauges(void);

#endif
