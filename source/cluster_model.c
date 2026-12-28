#include "cluster_model.h"

static cluster_data_t s_cluster;

static uint16_t compute_range_km(uint8_t battery_pct, scooter_ride_mode_t mode)
{
    /* Approximate full-charge range per ride mode: ECO=110 km, CITY=85 km, SPORT=65 km. */
    uint32_t full_range = 85U;
    if (mode == RIDE_MODE_ECO)
    {
        full_range = 110U;
    }
    else if (mode == RIDE_MODE_SPORT)
    {
        full_range = 65U;
    }
    return (uint16_t)((full_range * battery_pct + 50U) / 100U);
}

static bool s_rpm_override = false;

static void refresh_derived_metrics(void)
{
    uint16_t max_spd = cluster_model_mode_max_speed_kph(s_cluster.ride_mode);

    if (!s_cluster.ready_to_ride)
    {
        s_cluster.speed_kph = 0U;
        s_cluster.engine_rpm = 0U;
        s_cluster.power_dw = 0;
        s_rpm_override = false;
    }
    else
    {
        if (s_cluster.speed_kph > max_spd)
        {
            s_cluster.speed_kph = max_spd;
        }
        /* Keep RPM roughly proportional to speed unless manually overridden. */
        if (!s_rpm_override)
        {
            s_cluster.engine_rpm = (uint16_t)((uint32_t)s_cluster.speed_kph * 100U);
            if (s_cluster.engine_rpm > 18000U)
            {
                s_cluster.engine_rpm = 18000U;
            }
        }

        /* Compute estimated motor power in deci-kW (0.1 kW units). */
        if (s_cluster.speed_kph == 0U)
        {
            s_cluster.power_dw = 0;
        }
        else if (s_cluster.regen_enabled && s_cluster.speed_kph < 20U)
        {
            s_cluster.power_dw = -(int16_t)((s_cluster.speed_kph * 6U) / 10U);
        }
        else
        {
            uint32_t mode_factor = (s_cluster.ride_mode == RIDE_MODE_ECO) ? 45U :
                                   (s_cluster.ride_mode == RIDE_MODE_CITY) ? 65U : 95U;
            s_cluster.power_dw = (int16_t)(((uint32_t)s_cluster.speed_kph * mode_factor) / 100U);
        }
    }

    s_cluster.gear = (uint8_t)(s_cluster.ride_mode + 1U);
    s_cluster.fuel_percent = s_cluster.battery_percent;
    s_cluster.range_km = compute_range_km(s_cluster.battery_percent, s_cluster.ride_mode);
    s_cluster.engine_temp_c = (int16_t)(30 + (s_cluster.speed_kph / 4U) + (s_cluster.ride_mode * 3));
}

void cluster_model_init(void)
{
    s_cluster.speed_kph = 42U;
    s_cluster.engine_rpm = 4200U;
    s_cluster.gear = 2U;
    s_cluster.battery_percent = 84U;
    s_cluster.fuel_percent = 84U;
    s_cluster.engine_temp_c = 43;
    s_cluster.speed_in_mph = false;

    s_cluster.ride_mode = RIDE_MODE_CITY;
    s_cluster.light_mode = LIGHT_LOW;
    s_cluster.ready_to_ride = true;
    s_cluster.regen_enabled = true;
    s_cluster.turn_left = false;
    s_cluster.turn_right = false;
    s_cluster.hazard = false;
    s_cluster.odometer_dkm = 12486U; /* 1248.6 km */
    s_cluster.trip_dkm = 184U;       /* 18.4 km */

    refresh_derived_metrics();
}

const cluster_data_t *cluster_model_get(void)
{
    return &s_cluster;
}

uint16_t cluster_model_mode_max_speed_kph(scooter_ride_mode_t mode)
{
    switch (mode)
    {
        case RIDE_MODE_ECO:   return 45U;
        case RIDE_MODE_CITY:  return 75U;
        case RIDE_MODE_SPORT: return 110U;
        default:              return 75U;
    }
}

const char *cluster_model_mode_name(scooter_ride_mode_t mode)
{
    switch (mode)
    {
        case RIDE_MODE_ECO:   return "ECO";
        case RIDE_MODE_CITY:  return "CITY";
        case RIDE_MODE_SPORT: return "SPORT";
        default:              return "CITY";
    }
}

const char *cluster_model_light_name(scooter_light_mode_t mode)
{
    switch (mode)
    {
        case LIGHT_OFF:  return "OFF";
        case LIGHT_LOW:  return "LOW";
        case LIGHT_HIGH: return "HIGH";
        default:         return "OFF";
    }
}

void cluster_model_adjust_speed(int8_t delta)
{
    if (!s_cluster.ready_to_ride)
    {
        return;
    }

    int32_t step_kph = delta;
    int32_t speed = s_cluster.speed_kph;
    int32_t max_spd = (int32_t)cluster_model_mode_max_speed_kph(s_cluster.ride_mode);

    if (s_cluster.speed_in_mph)
    {
        /* Convert a mph step to approximately 1.61 km/h per mph. */
        step_kph = (delta * 161 + ((delta >= 0) ? 50 : -50)) / 100;
        if ((delta != 0) && (step_kph == 0))
        {
            step_kph = (delta > 0) ? 1 : -1;
        }
    }

    speed += step_kph;
    if (speed < 0) speed = 0;
    if (speed > max_spd) speed = max_spd;
    s_cluster.speed_kph = (uint16_t)speed;
    s_rpm_override = false;

    refresh_derived_metrics();
}

void cluster_model_adjust_rpm(int8_t delta_hundreds)
{
    if (!s_cluster.ready_to_ride)
    {
        return;
    }

    int32_t rpm = (int32_t)s_cluster.engine_rpm + ((int32_t)delta_hundreds * 100);
    if (rpm < 0) rpm = 0;
    if (rpm > 18000) rpm = 18000;
    s_cluster.engine_rpm = (uint16_t)rpm;
    s_rpm_override = true;
}

void cluster_model_adjust_battery(int8_t delta_percent)
{
    int32_t pct = (int32_t)s_cluster.battery_percent + (int32_t)delta_percent;
    if (pct < 0) pct = 0;
    if (pct > 100) pct = 100;
    s_cluster.battery_percent = (uint8_t)pct;
    refresh_derived_metrics();
}

void cluster_model_cycle_ride_mode(void)
{
    if (s_cluster.ride_mode == RIDE_MODE_ECO)
    {
        s_cluster.ride_mode = RIDE_MODE_CITY;
    }
    else if (s_cluster.ride_mode == RIDE_MODE_CITY)
    {
        s_cluster.ride_mode = RIDE_MODE_SPORT;
    }
    else
    {
        s_cluster.ride_mode = RIDE_MODE_ECO;
    }
    refresh_derived_metrics();
}

void cluster_model_cycle_light_mode(void)
{
    if (s_cluster.light_mode == LIGHT_OFF)
    {
        s_cluster.light_mode = LIGHT_LOW;
    }
    else if (s_cluster.light_mode == LIGHT_LOW)
    {
        s_cluster.light_mode = LIGHT_HIGH;
    }
    else
    {
        s_cluster.light_mode = LIGHT_OFF;
    }
}

void cluster_model_toggle_ready(void)
{
    s_cluster.ready_to_ride = !s_cluster.ready_to_ride;
    refresh_derived_metrics();
}

void cluster_model_toggle_regen(void)
{
    s_cluster.regen_enabled = !s_cluster.regen_enabled;
    refresh_derived_metrics();
}

void cluster_model_toggle_turn_left(void)
{
    s_cluster.hazard = false;
    s_cluster.turn_left = !s_cluster.turn_left;
    if (s_cluster.turn_left)
    {
        s_cluster.turn_right = false;
    }
}

void cluster_model_toggle_turn_right(void)
{
    s_cluster.hazard = false;
    s_cluster.turn_right = !s_cluster.turn_right;
    if (s_cluster.turn_right)
    {
        s_cluster.turn_left = false;
    }
}

void cluster_model_toggle_hazard(void)
{
    s_cluster.hazard = !s_cluster.hazard;
    if (s_cluster.hazard)
    {
        s_cluster.turn_left = false;
        s_cluster.turn_right = false;
    }
}

void cluster_model_toggle_speed_unit(void)
{
    s_cluster.speed_in_mph = !s_cluster.speed_in_mph;
}

void cluster_model_reset_trip(void)
{
    s_cluster.trip_dkm = 0U;
}

void cluster_model_reset_gauges(void)
{
    s_cluster.ride_mode = RIDE_MODE_CITY;
    s_cluster.ready_to_ride = true;
    s_cluster.speed_kph = 42U;
    s_cluster.battery_percent = 84U;
    s_cluster.regen_enabled = true;
    s_cluster.hazard = false;
    s_cluster.turn_left = false;
    s_cluster.turn_right = false;
    refresh_derived_metrics();
}
