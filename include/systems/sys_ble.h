#ifndef SYSTEMS_SYS_BLE_H
#define SYSTEMS_SYS_BLE_H

/* Author: H1M4W4R1 */

#include <stdbool.h>
#include <stdint.h>

typedef enum
{
    sys_ble_device_mode_automatic = 0,
    sys_ble_device_mode_manual
} sys_ble_device_mode_t;

typedef enum
{
    sys_ble_current_mode_safe = 0,
    sys_ble_current_mode_unsafe
} sys_ble_current_mode_t;

typedef struct
{
    sys_ble_device_mode_t device_mode;
    sys_ble_current_mode_t current_mode;
    uint32_t safe_min_ms;
    uint32_t safe_max_ms;
    uint32_t unsafe_min_ms;
    uint32_t unsafe_max_ms;
    int16_t tmos_motion_threshold;
    bool require_sensor_reset;
    bool reset_movement_count_requested;
} sys_ble_config_t;

typedef struct
{
    const char *current_sensor;
    int16_t sensor_status;
    bool movement_detected;
    uint32_t movement_count;
} sys_ble_statistics_t;

typedef struct
{
    sys_ble_config_t _config;
    const char *_current_sensor;
    int16_t _sensor_status;
    bool _movement_detected;
    uint32_t _movement_count;
    bool _has_statistics;
    bool _is_connected;
} sys_ble_t;

void sys_ble_init(sys_ble_t *ble, const sys_ble_config_t *config);
void sys_ble_update(sys_ble_t *ble, const sys_ble_statistics_t *statistics);
sys_ble_config_t sys_ble_config(const sys_ble_t *ble);
void sys_ble_set_current_mode(sys_ble_t *ble, sys_ble_current_mode_t current_mode);
void sys_ble_clear_reset_movement_count(sys_ble_t *ble);

#endif /* SYSTEMS_SYS_BLE_H */
