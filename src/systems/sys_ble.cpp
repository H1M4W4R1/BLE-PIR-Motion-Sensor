/* Author: H1M4W4R1 */

#include "systems/sys_ble.h"

#include <BluetoothCommandAPI.h>

#include <limits.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *const device_name = "OST-PIR";
static const uint32_t minimum_state_time_ms = 100UL;
static const size_t ascii_buffer_size = 16U;

static sys_ble_t *active_ble = NULL;

static bool sys_ble_register_command(const char *name, bluetooth_command_handler_t handler);
static bool sys_ble_has_no_data(const char *const *data);
static bool sys_ble_has_single_data(const char *const *data);
static bool sys_ble_parse_u32(const char *value, uint32_t *parsed_value);
static bool sys_ble_parse_i16(const char *value, int16_t *parsed_value);
static bool sys_ble_parse_bool(const char *value, bool *parsed_value);
static void sys_ble_send_ok(void);
static void sys_ble_send_error(const char *error_type);
static void sys_ble_send_value(const char *command, const char *value);
static void sys_ble_send_u32(const char *command, uint32_t value);
static void sys_ble_send_i16(const char *command, int16_t value);
static void sys_ble_send_bool(const char *command, bool value);
static void sys_ble_notify_value(const char *command, const char *value);
static void sys_ble_notify_u32(const char *command, uint32_t value);
static void sys_ble_notify_i16(const char *command, int16_t value);
static void sys_ble_notify_bool(const char *command, bool value);
static const char *sys_ble_device_mode_name(sys_ble_device_mode_t mode);
static const char *sys_ble_current_mode_name(sys_ble_current_mode_t mode);
static void sys_ble_handle_mode(const char *const *data);
static void sys_ble_handle_current_mode(const char *const *data);
static void sys_ble_handle_safe_min(const char *const *data);
static void sys_ble_handle_safe_max(const char *const *data);
static void sys_ble_handle_unsafe_min(const char *const *data);
static void sys_ble_handle_unsafe_max(const char *const *data);
static void sys_ble_handle_tmos_threshold(const char *const *data);
static void sys_ble_handle_require_sensor_reset(const char *const *data);
static void sys_ble_handle_reset_movement_count(const char *const *data);
static void sys_ble_handle_sensor(const char *const *data);
static void sys_ble_handle_sensor_status(const char *const *data);
static void sys_ble_handle_movement_detected(const char *const *data);
static void sys_ble_handle_movement_count(const char *const *data);

void sys_ble_init(sys_ble_t *ble, const sys_ble_config_t *config)
{
    if ((ble == NULL) || (config == NULL))
    {
        return;
    }

    ble->_config = *config;
    ble->_current_sensor = "unknown";
    ble->_sensor_status = 0;
    ble->_movement_detected = false;
    ble->_movement_count = 0UL;
    ble->_has_statistics = false;
    ble->_is_connected = false;
    active_ble = ble;

    if (BluetoothCommandAPI::begin(device_name) != bluetooth_command_result_ok)
    {
        return;
    }

    if (!sys_ble_register_command("Mode", sys_ble_handle_mode) ||
        !sys_ble_register_command("CurrentMode", sys_ble_handle_current_mode) ||
        !sys_ble_register_command("SafeMin", sys_ble_handle_safe_min) ||
        !sys_ble_register_command("SafeMax", sys_ble_handle_safe_max) ||
        !sys_ble_register_command("UnsafeMin", sys_ble_handle_unsafe_min) ||
        !sys_ble_register_command("UnsafeMax", sys_ble_handle_unsafe_max) ||
        !sys_ble_register_command("TmosThreshold", sys_ble_handle_tmos_threshold) ||
        !sys_ble_register_command("RequireSensorReset", sys_ble_handle_require_sensor_reset) ||
        !sys_ble_register_command("ResetMovementCount", sys_ble_handle_reset_movement_count) ||
        !sys_ble_register_command("Sensor", sys_ble_handle_sensor) ||
        !sys_ble_register_command("SensorStatus", sys_ble_handle_sensor_status) ||
        !sys_ble_register_command("MovementDetected", sys_ble_handle_movement_detected) ||
        !sys_ble_register_command("MovementCount", sys_ble_handle_movement_count))
    {
        return;
    }
}

void sys_ble_update(sys_ble_t *ble, const sys_ble_statistics_t *statistics)
{
    if ((ble == NULL) || (statistics == NULL))
    {
        return;
    }

    ble->_is_connected = BluetoothCommandAPI::is_connected();

    if (!ble->_has_statistics || (strcmp(ble->_current_sensor, statistics->current_sensor) != 0))
    {
        ble->_current_sensor = statistics->current_sensor;
        sys_ble_notify_value("Sensor", ble->_current_sensor);
    }

    if (!ble->_has_statistics || (ble->_sensor_status != statistics->sensor_status))
    {
        ble->_sensor_status = statistics->sensor_status;
        sys_ble_notify_i16("SensorStatus", ble->_sensor_status);
    }

    if (!ble->_has_statistics || (ble->_movement_detected != statistics->movement_detected))
    {
        ble->_movement_detected = statistics->movement_detected;
        sys_ble_notify_bool("MovementDetected", ble->_movement_detected);
    }

    if (!ble->_has_statistics || (ble->_movement_count != statistics->movement_count))
    {
        ble->_movement_count = statistics->movement_count;
        sys_ble_notify_u32("MovementCount", ble->_movement_count);
    }

    ble->_has_statistics = true;
    BluetoothCommandAPI::loop();
}

sys_ble_config_t sys_ble_config(const sys_ble_t *ble)
{
    sys_ble_config_t config = {
        sys_ble_device_mode_automatic,
        sys_ble_current_mode_safe,
        0UL,
        0UL,
        0UL,
        0UL,
        0,
        false,
        false};

    if (ble != NULL)
    {
        config = ble->_config;
    }

    return config;
}

void sys_ble_clear_reset_movement_count(sys_ble_t *ble)
{
    if (ble == NULL)
    {
        return;
    }

    ble->_config.reset_movement_count_requested = false;
}

void sys_ble_set_current_mode(sys_ble_t *ble, sys_ble_current_mode_t current_mode)
{
    if (ble == NULL)
    {
        return;
    }

    if (ble->_config.current_mode != current_mode)
    {
        ble->_config.current_mode = current_mode;
        sys_ble_notify_value("CurrentMode", sys_ble_current_mode_name(current_mode));
    }
}

static bool sys_ble_register_command(const char *name, bluetooth_command_handler_t handler)
{
    return BluetoothCommandAPI::register_command(name, handler) == bluetooth_command_result_ok;
}

static bool sys_ble_has_no_data(const char *const *data)
{
    return (data != NULL) && (data[0] == NULL);
}

static bool sys_ble_has_single_data(const char *const *data)
{
    return (data != NULL) && (data[0] != NULL) && (data[1] == NULL);
}

static bool sys_ble_parse_u32(const char *value, uint32_t *parsed_value)
{
    char *end_pointer = NULL;
    unsigned long parsed_value_ul = 0UL;

    if ((value == NULL) || (parsed_value == NULL) || (*value == '\0'))
    {
        return false;
    }

    parsed_value_ul = strtoul(value, &end_pointer, 10);
    if ((end_pointer == value) || (*end_pointer != '\0') || (parsed_value_ul > UINT32_MAX) ||
        (parsed_value_ul < minimum_state_time_ms))
    {
        return false;
    }

    *parsed_value = static_cast<uint32_t>(parsed_value_ul);
    return true;
}

static bool sys_ble_parse_i16(const char *value, int16_t *parsed_value)
{
    char *end_pointer = NULL;
    long parsed_value_long = 0L;

    if ((value == NULL) || (parsed_value == NULL) || (*value == '\0'))
    {
        return false;
    }

    parsed_value_long = strtol(value, &end_pointer, 10);
    if ((end_pointer == value) || (*end_pointer != '\0') || (parsed_value_long < 0L) ||
        (parsed_value_long > INT16_MAX))
    {
        return false;
    }

    *parsed_value = static_cast<int16_t>(parsed_value_long);
    return true;
}

static bool sys_ble_parse_bool(const char *value, bool *parsed_value)
{
    if ((value == NULL) || (parsed_value == NULL))
    {
        return false;
    }

    if (strcmp(value, "1") == 0)
    {
        *parsed_value = true;
        return true;
    }

    if (strcmp(value, "0") == 0)
    {
        *parsed_value = false;
        return true;
    }

    return false;
}

static void sys_ble_send_ok(void)
{
    (void)BluetoothCommandAPI::send("OK");
}

static void sys_ble_send_error(const char *error_type)
{
    const char *const data[] = {error_type};
    (void)BluetoothCommandAPI::send("ERR", data, 1U);
}

static void sys_ble_send_value(const char *command, const char *value)
{
    const char *const data[] = {value};
    (void)BluetoothCommandAPI::send(command, data, 1U);
}

static void sys_ble_send_u32(const char *command, uint32_t value)
{
    char buffer[ascii_buffer_size];
    const int result = snprintf(buffer, sizeof(buffer), "%lu", static_cast<unsigned long>(value));

    if ((result > 0) && (static_cast<size_t>(result) < sizeof(buffer)))
    {
        sys_ble_send_value(command, buffer);
    }
}

static void sys_ble_send_i16(const char *command, int16_t value)
{
    char buffer[ascii_buffer_size];
    const int result = snprintf(buffer, sizeof(buffer), "%d", static_cast<int>(value));

    if ((result > 0) && (static_cast<size_t>(result) < sizeof(buffer)))
    {
        sys_ble_send_value(command, buffer);
    }
}

static void sys_ble_send_bool(const char *command, bool value)
{
    sys_ble_send_value(command, value ? "1" : "0");
}

static void sys_ble_notify_value(const char *command, const char *value)
{
    const char *const data[] = {value};
    (void)BluetoothCommandAPI::notify(command, data, 1U);
}

static void sys_ble_notify_u32(const char *command, uint32_t value)
{
    char buffer[ascii_buffer_size];
    const int result = snprintf(buffer, sizeof(buffer), "%lu", static_cast<unsigned long>(value));

    if ((result > 0) && (static_cast<size_t>(result) < sizeof(buffer)))
    {
        sys_ble_notify_value(command, buffer);
    }
}

static void sys_ble_notify_i16(const char *command, int16_t value)
{
    char buffer[ascii_buffer_size];
    const int result = snprintf(buffer, sizeof(buffer), "%d", static_cast<int>(value));

    if ((result > 0) && (static_cast<size_t>(result) < sizeof(buffer)))
    {
        sys_ble_notify_value(command, buffer);
    }
}

static void sys_ble_notify_bool(const char *command, bool value)
{
    sys_ble_notify_value(command, value ? "1" : "0");
}

static const char *sys_ble_device_mode_name(sys_ble_device_mode_t mode)
{
    return (mode == sys_ble_device_mode_manual) ? "manual" : "automatic";
}

static const char *sys_ble_current_mode_name(sys_ble_current_mode_t mode)
{
    return (mode == sys_ble_current_mode_unsafe) ? "unsafe" : "safe";
}

static void sys_ble_handle_mode(const char *const *data)
{
    if (active_ble == NULL)
    {
        return;
    }

    if (sys_ble_has_no_data(data))
    {
        sys_ble_send_value("Mode", sys_ble_device_mode_name(active_ble->_config.device_mode));
    }
    else if (!sys_ble_has_single_data(data))
    {
        sys_ble_send_error("invalid_argument");
    }
    else if (strcmp(data[0], "automatic") == 0)
    {
        active_ble->_config.device_mode = sys_ble_device_mode_automatic;
        sys_ble_send_ok();
    }
    else if (strcmp(data[0], "manual") == 0)
    {
        active_ble->_config.device_mode = sys_ble_device_mode_manual;
        sys_ble_send_ok();
    }
    else
    {
        sys_ble_send_error("invalid_value");
    }
}

static void sys_ble_handle_current_mode(const char *const *data)
{
    if (active_ble == NULL)
    {
        return;
    }

    if (sys_ble_has_no_data(data))
    {
        sys_ble_send_value("CurrentMode", sys_ble_current_mode_name(active_ble->_config.current_mode));
    }
    else if (!sys_ble_has_single_data(data))
    {
        sys_ble_send_error("invalid_argument");
    }
    else if (strcmp(data[0], "safe") == 0)
    {
        sys_ble_set_current_mode(active_ble, sys_ble_current_mode_safe);
        sys_ble_send_ok();
    }
    else if (strcmp(data[0], "unsafe") == 0)
    {
        sys_ble_set_current_mode(active_ble, sys_ble_current_mode_unsafe);
        sys_ble_send_ok();
    }
    else
    {
        sys_ble_send_error("invalid_value");
    }
}

static void sys_ble_handle_safe_min(const char *const *data)
{
    uint32_t value = 0UL;
    if (active_ble == NULL)
    {
        return;
    }

    if (sys_ble_has_no_data(data))
    {
        sys_ble_send_u32("SafeMin", active_ble->_config.safe_min_ms);
    }
    else if (!sys_ble_has_single_data(data))
    {
        sys_ble_send_error("invalid_argument");
    }
    else if (!sys_ble_parse_u32(data[0], &value))
    {
        sys_ble_send_error("invalid_value");
    }
    else
    {
        active_ble->_config.safe_min_ms = value;
        sys_ble_send_ok();
    }
}

static void sys_ble_handle_safe_max(const char *const *data)
{
    uint32_t value = 0UL;
    if (active_ble == NULL)
    {
        return;
    }

    if (sys_ble_has_no_data(data))
    {
        sys_ble_send_u32("SafeMax", active_ble->_config.safe_max_ms);
    }
    else if (!sys_ble_has_single_data(data))
    {
        sys_ble_send_error("invalid_argument");
    }
    else if (!sys_ble_parse_u32(data[0], &value))
    {
        sys_ble_send_error("invalid_value");
    }
    else
    {
        active_ble->_config.safe_max_ms = value;
        sys_ble_send_ok();
    }
}

static void sys_ble_handle_unsafe_min(const char *const *data)
{
    uint32_t value = 0UL;
    if (active_ble == NULL)
    {
        return;
    }

    if (sys_ble_has_no_data(data))
    {
        sys_ble_send_u32("UnsafeMin", active_ble->_config.unsafe_min_ms);
    }
    else if (!sys_ble_has_single_data(data))
    {
        sys_ble_send_error("invalid_argument");
    }
    else if (!sys_ble_parse_u32(data[0], &value))
    {
        sys_ble_send_error("invalid_value");
    }
    else
    {
        active_ble->_config.unsafe_min_ms = value;
        sys_ble_send_ok();
    }
}

static void sys_ble_handle_unsafe_max(const char *const *data)
{
    uint32_t value = 0UL;
    if (active_ble == NULL)
    {
        return;
    }

    if (sys_ble_has_no_data(data))
    {
        sys_ble_send_u32("UnsafeMax", active_ble->_config.unsafe_max_ms);
    }
    else if (!sys_ble_has_single_data(data))
    {
        sys_ble_send_error("invalid_argument");
    }
    else if (!sys_ble_parse_u32(data[0], &value))
    {
        sys_ble_send_error("invalid_value");
    }
    else
    {
        active_ble->_config.unsafe_max_ms = value;
        sys_ble_send_ok();
    }
}

static void sys_ble_handle_tmos_threshold(const char *const *data)
{
    int16_t value = 0;
    if (active_ble == NULL)
    {
        return;
    }

    if (sys_ble_has_no_data(data))
    {
        sys_ble_send_i16("TmosThreshold", active_ble->_config.tmos_motion_threshold);
    }
    else if (!sys_ble_has_single_data(data))
    {
        sys_ble_send_error("invalid_argument");
    }
    else if (!sys_ble_parse_i16(data[0], &value))
    {
        sys_ble_send_error("invalid_value");
    }
    else
    {
        active_ble->_config.tmos_motion_threshold = value;
        sys_ble_send_ok();
    }
}

static void sys_ble_handle_require_sensor_reset(const char *const *data)
{
    bool value = false;
    if (active_ble == NULL)
    {
        return;
    }

    if (sys_ble_has_no_data(data))
    {
        sys_ble_send_bool("RequireSensorReset", active_ble->_config.require_sensor_reset);
    }
    else if (!sys_ble_has_single_data(data))
    {
        sys_ble_send_error("invalid_argument");
    }
    else if (!sys_ble_parse_bool(data[0], &value))
    {
        sys_ble_send_error("invalid_value");
    }
    else
    {
        active_ble->_config.require_sensor_reset = value;
        sys_ble_send_ok();
    }
}

static void sys_ble_handle_reset_movement_count(const char *const *data)
{
    if (active_ble == NULL)
    {
        return;
    }

    if (sys_ble_has_no_data(data))
    {
        active_ble->_config.reset_movement_count_requested = true;
        sys_ble_send_ok();
    }
    else
    {
        sys_ble_send_error("invalid_argument");
    }
}

static void sys_ble_handle_sensor(const char *const *data)
{
    if ((active_ble == NULL) || !sys_ble_has_no_data(data))
    {
        sys_ble_send_error("invalid_argument");
        return;
    }

    sys_ble_send_value("Sensor", active_ble->_current_sensor);
}

static void sys_ble_handle_sensor_status(const char *const *data)
{
    if ((active_ble == NULL) || !sys_ble_has_no_data(data))
    {
        sys_ble_send_error("invalid_argument");
        return;
    }

    sys_ble_send_i16("SensorStatus", active_ble->_sensor_status);
}

static void sys_ble_handle_movement_detected(const char *const *data)
{
    if ((active_ble == NULL) || !sys_ble_has_no_data(data))
    {
        sys_ble_send_error("invalid_argument");
        return;
    }

    sys_ble_send_bool("MovementDetected", active_ble->_movement_detected);
}

static void sys_ble_handle_movement_count(const char *const *data)
{
    if ((active_ble == NULL) || !sys_ble_has_no_data(data))
    {
        sys_ble_send_error("invalid_argument");
        return;
    }

    sys_ble_send_u32("MovementCount", active_ble->_movement_count);
}
