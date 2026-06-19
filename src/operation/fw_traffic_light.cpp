/* Author: H1M4W4R1 */

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wconversion"
#pragma GCC diagnostic ignored "-Wundef"
#include <Arduino.h>
#pragma GCC diagnostic pop

#include "operation/fw_traffic_light.h"
#include "systems/sys_ble.h"
#include "systems/sys_motion_sensor.h"
#include "ui/ui_status_light.h"

#include <stdint.h>

static const uint32_t transition_ms = RG_TRANSITION_MS;
static const uint32_t penalty_green_ms = RG_PENALTY_GREEN_MS;
static const uint32_t yellow_blink_total_ms = RG_WARNING_BLINK_TOTAL_MS;
static const uint8_t yellow_blink_count = 3U;
static const uint8_t brightness = 20U;
static const int16_t tmos_motion_threshold = RG_TMOS_MOTION_THRESHOLD;

static uint32_t fw_traffic_light_random_duration(uint32_t min_ms, uint32_t max_ms);
static void fw_traffic_light_apply_ble_config(fw_traffic_light_t *traffic_light);
static void fw_traffic_light_publish_ble_statistics(fw_traffic_light_t *traffic_light);
static void fw_traffic_light_set_current_mode(
    fw_traffic_light_t *traffic_light,
    sys_ble_current_mode_t current_mode);
static sys_ble_current_mode_t fw_traffic_light_current_mode(const fw_traffic_light_t *traffic_light);
static void fw_traffic_light_set_state(
    fw_traffic_light_t *traffic_light,
    fw_traffic_light_state_t state,
    uint32_t duration_ms);
static void fw_traffic_light_start_transition(
    fw_traffic_light_t *traffic_light,
    fw_traffic_light_state_t target_state,
    uint32_t target_duration_ms);
static void fw_traffic_light_start_green(fw_traffic_light_t *traffic_light, uint32_t min_duration_ms);
static void fw_traffic_light_start_red(fw_traffic_light_t *traffic_light);
static void fw_traffic_light_start_warning(fw_traffic_light_t *traffic_light);
static void fw_traffic_light_handle_warning(fw_traffic_light_t *traffic_light, uint32_t elapsed_ms);
static void fw_traffic_light_handle_transition(fw_traffic_light_t *traffic_light, uint32_t elapsed_ms);
static void fw_traffic_light_handle_green(fw_traffic_light_t *traffic_light, uint32_t elapsed_ms);
static void fw_traffic_light_handle_red(fw_traffic_light_t *traffic_light, uint32_t elapsed_ms);

void fw_traffic_light_init(fw_traffic_light_t *traffic_light)
{
    if (traffic_light == NULL)
    {
        return;
    }

    ui_status_light_init(&traffic_light->_status_light, brightness);
    sys_motion_sensor_init(&traffic_light->_motion_sensor, tmos_motion_threshold);

    traffic_light->_safe_min_ms = RG_GREEN_MIN_MS;
    traffic_light->_safe_max_ms = RG_GREEN_MAX_MS;
    traffic_light->_unsafe_min_ms = RG_RED_MIN_MS;
    traffic_light->_unsafe_max_ms = RG_RED_MAX_MS;
    traffic_light->_movement_count = 0UL;
    traffic_light->_device_mode = sys_ble_device_mode_automatic;
    traffic_light->_movement_detected = false;
    traffic_light->_movement_armed = true;
    traffic_light->_require_sensor_reset = false;
    traffic_light->_state = fw_traffic_light_state_green;
    traffic_light->_next_state = fw_traffic_light_state_red;
    traffic_light->_after_transition_duration_ms = 0UL;
    traffic_light->_from_color = ui_status_light_color_black;
    traffic_light->_to_color = ui_status_light_color_green;

    const sys_ble_config_t ble_config = {
        sys_ble_device_mode_automatic,
        sys_ble_current_mode_safe,
        traffic_light->_safe_min_ms,
        traffic_light->_safe_max_ms,
        traffic_light->_unsafe_min_ms,
        traffic_light->_unsafe_max_ms,
        tmos_motion_threshold,
        false,
        false};
    sys_ble_init(&traffic_light->_ble, &ble_config);

    fw_traffic_light_set_state(
        traffic_light,
        fw_traffic_light_state_green,
        fw_traffic_light_random_duration(traffic_light->_safe_min_ms, traffic_light->_safe_max_ms));
    ui_status_light_show_all(&traffic_light->_status_light, ui_status_light_color_green);
    fw_traffic_light_publish_ble_statistics(traffic_light);
}

void fw_traffic_light_update(fw_traffic_light_t *traffic_light)
{
    if (traffic_light == NULL)
    {
        return;
    }

    fw_traffic_light_apply_ble_config(traffic_light);
    traffic_light->_movement_detected = sys_motion_sensor_detected(&traffic_light->_motion_sensor);
    if (!traffic_light->_movement_detected)
    {
        traffic_light->_movement_armed = true;
    }

    const uint32_t now_ms = millis();
    const uint32_t elapsed_ms = now_ms - traffic_light->_state_started_ms;

    if (traffic_light->_device_mode == sys_ble_device_mode_manual)
    {
        if (traffic_light->_state == fw_traffic_light_state_green)
        {
            fw_traffic_light_handle_green(traffic_light, 0UL);
        }
        else if (traffic_light->_state == fw_traffic_light_state_red)
        {
            fw_traffic_light_handle_red(traffic_light, 0UL);
        }
        else if (traffic_light->_state == fw_traffic_light_state_warning)
        {
            fw_traffic_light_handle_warning(traffic_light, elapsed_ms);
        }
        else
        {
            fw_traffic_light_handle_transition(traffic_light, elapsed_ms);
        }
    }
    else if (traffic_light->_state == fw_traffic_light_state_warning)
    {
        fw_traffic_light_handle_warning(traffic_light, elapsed_ms);
    }
    else if (traffic_light->_state == fw_traffic_light_state_transition)
    {
        fw_traffic_light_handle_transition(traffic_light, elapsed_ms);
    }
    else if (traffic_light->_state == fw_traffic_light_state_green)
    {
        fw_traffic_light_handle_green(traffic_light, elapsed_ms);
    }
    else
    {
        fw_traffic_light_handle_red(traffic_light, elapsed_ms);
    }

    fw_traffic_light_publish_ble_statistics(traffic_light);
}

static uint32_t fw_traffic_light_random_duration(uint32_t min_ms, uint32_t max_ms)
{
    if (max_ms < min_ms)
    {
        return min_ms;
    }

    return static_cast<uint32_t>(random(min_ms, max_ms + 1UL));
}

static void fw_traffic_light_apply_ble_config(fw_traffic_light_t *traffic_light)
{
    const sys_ble_config_t config = sys_ble_config(&traffic_light->_ble);

    traffic_light->_safe_min_ms = config.safe_min_ms;
    traffic_light->_safe_max_ms = config.safe_max_ms;
    traffic_light->_unsafe_min_ms = config.unsafe_min_ms;
    traffic_light->_unsafe_max_ms = config.unsafe_max_ms;
    traffic_light->_device_mode = config.device_mode;
    traffic_light->_require_sensor_reset = config.require_sensor_reset;
    sys_motion_sensor_set_tmos_threshold(&traffic_light->_motion_sensor, config.tmos_motion_threshold);

    if (config.reset_movement_count_requested)
    {
        traffic_light->_movement_count = 0UL;
        sys_ble_clear_reset_movement_count(&traffic_light->_ble);
    }

    if (config.current_mode != fw_traffic_light_current_mode(traffic_light))
    {
        fw_traffic_light_set_current_mode(traffic_light, config.current_mode);
    }
}

static void fw_traffic_light_publish_ble_statistics(fw_traffic_light_t *traffic_light)
{
    const sys_ble_statistics_t statistics = {
        sys_motion_sensor_backend_name(&traffic_light->_motion_sensor),
        sys_motion_sensor_value(&traffic_light->_motion_sensor),
        traffic_light->_movement_detected,
        traffic_light->_movement_count};
    sys_ble_update(&traffic_light->_ble, &statistics);
}

static void fw_traffic_light_set_current_mode(
    fw_traffic_light_t *traffic_light,
    sys_ble_current_mode_t current_mode)
{
    if (current_mode == sys_ble_current_mode_safe)
    {
        fw_traffic_light_set_state(traffic_light, fw_traffic_light_state_green, traffic_light->_safe_max_ms);
        ui_status_light_show_all(&traffic_light->_status_light, ui_status_light_color_green);
    }
    else
    {
        fw_traffic_light_set_state(traffic_light, fw_traffic_light_state_red, traffic_light->_unsafe_max_ms);
        ui_status_light_show_all(&traffic_light->_status_light, ui_status_light_color_red);
    }

    traffic_light->_movement_armed = true;
    sys_ble_set_current_mode(&traffic_light->_ble, current_mode);
}

static sys_ble_current_mode_t fw_traffic_light_current_mode(const fw_traffic_light_t *traffic_light)
{
    if (traffic_light->_state == fw_traffic_light_state_warning)
    {
        return sys_ble_current_mode_unsafe;
    }

    if (traffic_light->_state == fw_traffic_light_state_transition)
    {
        return (traffic_light->_next_state == fw_traffic_light_state_red)
                   ? sys_ble_current_mode_unsafe
                   : sys_ble_current_mode_safe;
    }

    if (traffic_light->_state == fw_traffic_light_state_red)
    {
        return sys_ble_current_mode_unsafe;
    }

    return sys_ble_current_mode_safe;
}

static void fw_traffic_light_set_state(
    fw_traffic_light_t *traffic_light,
    fw_traffic_light_state_t state,
    uint32_t duration_ms)
{
    traffic_light->_state = state;
    traffic_light->_state_started_ms = millis();
    traffic_light->_state_duration_ms = duration_ms;
}

static void fw_traffic_light_start_transition(
    fw_traffic_light_t *traffic_light,
    fw_traffic_light_state_t target_state,
    uint32_t target_duration_ms)
{
    traffic_light->_from_color = (traffic_light->_state == fw_traffic_light_state_green)
                                     ? ui_status_light_color_green
                                     : ui_status_light_color_red;
    traffic_light->_to_color = (target_state == fw_traffic_light_state_green)
                                   ? ui_status_light_color_green
                                   : ui_status_light_color_red;
    traffic_light->_next_state = target_state;
    traffic_light->_after_transition_duration_ms = target_duration_ms;
    fw_traffic_light_set_state(traffic_light, fw_traffic_light_state_transition, transition_ms);
}

static void fw_traffic_light_start_green(fw_traffic_light_t *traffic_light, uint32_t min_duration_ms)
{
    const uint32_t random_ms =
        fw_traffic_light_random_duration(traffic_light->_safe_min_ms, traffic_light->_safe_max_ms);
    const uint32_t duration_ms = (random_ms < min_duration_ms) ? min_duration_ms : random_ms;
    fw_traffic_light_start_transition(traffic_light, fw_traffic_light_state_green, duration_ms);
    sys_ble_set_current_mode(&traffic_light->_ble, sys_ble_current_mode_safe);
}

static void fw_traffic_light_start_red(fw_traffic_light_t *traffic_light)
{
    const uint32_t duration_ms =
        fw_traffic_light_random_duration(traffic_light->_unsafe_min_ms, traffic_light->_unsafe_max_ms);
    fw_traffic_light_start_transition(traffic_light, fw_traffic_light_state_red, duration_ms);
    traffic_light->_movement_armed = true;
    sys_ble_set_current_mode(&traffic_light->_ble, sys_ble_current_mode_unsafe);
}

static void fw_traffic_light_start_warning(fw_traffic_light_t *traffic_light)
{
    fw_traffic_light_set_state(traffic_light, fw_traffic_light_state_warning, yellow_blink_total_ms);
    ui_status_light_show_all(&traffic_light->_status_light, ui_status_light_color_yellow);
}

static void fw_traffic_light_handle_warning(fw_traffic_light_t *traffic_light, uint32_t elapsed_ms)
{
    const uint32_t segment_count = static_cast<uint32_t>(yellow_blink_count) * 2UL;
    const uint32_t segment_ms = yellow_blink_total_ms / segment_count;
    const uint32_t segment_index = elapsed_ms / segment_ms;

    if (elapsed_ms >= yellow_blink_total_ms)
    {
        if (traffic_light->_device_mode == sys_ble_device_mode_manual)
        {
            fw_traffic_light_set_current_mode(traffic_light, sys_ble_current_mode_unsafe);
            traffic_light->_movement_armed =
                traffic_light->_require_sensor_reset ? !traffic_light->_movement_detected : true;
        }
        else
        {
            fw_traffic_light_start_green(traffic_light, penalty_green_ms);
        }
        return;
    }

    if ((segment_index % 2UL) == 0UL)
    {
        ui_status_light_show_all(&traffic_light->_status_light, ui_status_light_color_yellow);
    }
    else
    {
        ui_status_light_show_all(&traffic_light->_status_light, ui_status_light_color_black);
    }
}

static void fw_traffic_light_handle_transition(fw_traffic_light_t *traffic_light, uint32_t elapsed_ms)
{
    if (elapsed_ms >= transition_ms)
    {
        fw_traffic_light_set_state(
            traffic_light,
            traffic_light->_next_state,
            traffic_light->_after_transition_duration_ms);
        ui_status_light_show_all(&traffic_light->_status_light, traffic_light->_to_color);
        return;
    }

    const uint8_t amount = static_cast<uint8_t>((elapsed_ms * 255UL) / transition_ms);
    ui_status_light_show_blend(
        &traffic_light->_status_light,
        traffic_light->_from_color,
        traffic_light->_to_color,
        amount);
}

static void fw_traffic_light_handle_green(fw_traffic_light_t *traffic_light, uint32_t elapsed_ms)
{
    ui_status_light_show_all(&traffic_light->_status_light, ui_status_light_color_green);
    if (traffic_light->_device_mode == sys_ble_device_mode_automatic && elapsed_ms >= traffic_light->_state_duration_ms)
    {
        fw_traffic_light_start_red(traffic_light);
    }
}

static void fw_traffic_light_handle_red(fw_traffic_light_t *traffic_light, uint32_t elapsed_ms)
{
    ui_status_light_show_all(&traffic_light->_status_light, ui_status_light_color_red);
    if (traffic_light->_movement_detected && traffic_light->_movement_armed)
    {
        traffic_light->_movement_armed = false;
        traffic_light->_movement_count++;
        fw_traffic_light_start_warning(traffic_light);
    }
    else if (traffic_light->_device_mode == sys_ble_device_mode_automatic && elapsed_ms >= traffic_light->_state_duration_ms)
    {
        fw_traffic_light_start_green(traffic_light, traffic_light->_safe_min_ms);
    }
}
