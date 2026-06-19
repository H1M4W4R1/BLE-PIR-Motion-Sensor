/* Author: H1M4W4R1 */

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wconversion"
#pragma GCC diagnostic ignored "-Wundef"
#include <Arduino.h>
#pragma GCC diagnostic pop

#include "operation/fw_traffic_light.h"
#include "systems/sys_motion_sensor.h"
#include "ui/ui_status_light.h"

#include <stdint.h>

static const uint32_t green_min_ms = RG_GREEN_MIN_MS;
static const uint32_t green_max_ms = RG_GREEN_MAX_MS;
static const uint32_t red_min_ms = RG_RED_MIN_MS;
static const uint32_t red_max_ms = RG_RED_MAX_MS;
static const uint32_t transition_ms = RG_TRANSITION_MS;
static const uint32_t penalty_green_ms = RG_PENALTY_GREEN_MS;
static const uint32_t yellow_blink_total_ms = 2000UL;
static const uint8_t yellow_blink_count = 3U;
static const uint8_t brightness = 20U;
static const int16_t tmos_motion_threshold = RG_TMOS_MOTION_THRESHOLD;

static uint32_t fw_traffic_light_random_duration(uint32_t min_ms, uint32_t max_ms);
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
static void fw_traffic_light_blink_penalty(fw_traffic_light_t *traffic_light);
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

    traffic_light->_state = fw_traffic_light_state_green;
    traffic_light->_next_state = fw_traffic_light_state_red;
    traffic_light->_after_transition_duration_ms = 0UL;
    traffic_light->_from_color = ui_status_light_color_black;
    traffic_light->_to_color = ui_status_light_color_green;

    fw_traffic_light_set_state(
        traffic_light,
        fw_traffic_light_state_green,
        fw_traffic_light_random_duration(green_min_ms, green_max_ms));
    ui_status_light_show_all(&traffic_light->_status_light, ui_status_light_color_green);
}

void fw_traffic_light_update(fw_traffic_light_t *traffic_light)
{
    if (traffic_light == NULL)
    {
        return;
    }

    const uint32_t now_ms = millis();
    const uint32_t elapsed_ms = now_ms - traffic_light->_state_started_ms;

    if (traffic_light->_state == fw_traffic_light_state_transition)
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
}

static uint32_t fw_traffic_light_random_duration(uint32_t min_ms, uint32_t max_ms)
{
    if (max_ms < min_ms)
    {
        return min_ms;
    }

    return static_cast<uint32_t>(random(min_ms, max_ms + 1UL));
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
    const uint32_t random_ms = fw_traffic_light_random_duration(green_min_ms, green_max_ms);
    const uint32_t duration_ms = (random_ms < min_duration_ms) ? min_duration_ms : random_ms;
    fw_traffic_light_start_transition(traffic_light, fw_traffic_light_state_green, duration_ms);
}

static void fw_traffic_light_start_red(fw_traffic_light_t *traffic_light)
{
    const uint32_t duration_ms = fw_traffic_light_random_duration(red_min_ms, red_max_ms);
    fw_traffic_light_start_transition(traffic_light, fw_traffic_light_state_red, duration_ms);
}

static void fw_traffic_light_blink_penalty(fw_traffic_light_t *traffic_light)
{
    const uint32_t segment_ms = yellow_blink_total_ms / (static_cast<uint32_t>(yellow_blink_count) * 2UL);

    for (uint8_t index = 0U; index < yellow_blink_count; ++index)
    {
        ui_status_light_show_all(&traffic_light->_status_light, ui_status_light_color_yellow);
        delay(segment_ms);
        ui_status_light_show_all(&traffic_light->_status_light, ui_status_light_color_black);
        delay(segment_ms);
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
    if (elapsed_ms >= traffic_light->_state_duration_ms)
    {
        fw_traffic_light_start_red(traffic_light);
    }
}

static void fw_traffic_light_handle_red(fw_traffic_light_t *traffic_light, uint32_t elapsed_ms)
{
    ui_status_light_show_all(&traffic_light->_status_light, ui_status_light_color_red);
    if (sys_motion_sensor_detected(&traffic_light->_motion_sensor))
    {
        fw_traffic_light_blink_penalty(traffic_light);
        fw_traffic_light_start_green(traffic_light, penalty_green_ms);
    }
    else if (elapsed_ms >= traffic_light->_state_duration_ms)
    {
        fw_traffic_light_start_green(traffic_light, green_min_ms);
    }
}
