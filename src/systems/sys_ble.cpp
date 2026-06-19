/* Author: H1M4W4R1 */

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wconversion"
#pragma GCC diagnostic ignored "-Wshadow"
#pragma GCC diagnostic ignored "-Wundef"
#include <Arduino.h>
#include <BLE2902.h>
#include <BLEDevice.h>
#include <BLEDescriptor.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#pragma GCC diagnostic pop

#include "systems/sys_ble.h"

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

static const char *device_name = "OST-PIR";
static const char *statistics_service_name = "OST-PIR Statistics";
static const char *configuration_service_name = "OST-PIR Configuration";

static const char *statistics_service_uuid = "ae615001-0000-4000-8000-0f670255caf5";
static const char *current_sensor_uuid = "ae615001-0001-4000-8000-0f670255caf5";
static const char *sensor_status_uuid = "ae615001-0002-4000-8000-0f670255caf5";
static const char *movement_detected_uuid = "ae615001-0003-4000-8000-0f670255caf5";
static const char *movement_count_uuid = "ae615001-0004-4000-8000-0f670255caf5";
static const char *statistics_service_name_uuid = "ae615001-00ff-4000-8000-0f670255caf5";

static const char *configuration_service_uuid = "ae615002-0000-4000-8000-0f670255caf5";
static const char *device_mode_uuid = "ae615002-0001-4000-8000-0f670255caf5";
static const char *safe_time_min_uuid = "ae615002-0002-4000-8000-0f670255caf5";
static const char *safe_time_max_uuid = "ae615002-0003-4000-8000-0f670255caf5";
static const char *unsafe_time_min_uuid = "ae615002-0004-4000-8000-0f670255caf5";
static const char *unsafe_time_max_uuid = "ae615002-0005-4000-8000-0f670255caf5";
static const char *current_mode_uuid = "ae615002-0006-4000-8000-0f670255caf5";
static const char *tmos_sensitivity_uuid = "ae615002-0007-4000-8000-0f670255caf5";
static const char *reset_movement_count_uuid = "ae615002-0008-4000-8000-0f670255caf5";
static const char *require_sensor_reset_uuid = "ae615002-0009-4000-8000-0f670255caf5";
static const char *configuration_service_name_uuid = "ae615002-00ff-4000-8000-0f670255caf5";

static const uint32_t statistics_service_handles = 24UL;
static const uint32_t configuration_service_handles = 38UL;
static const uint32_t ascii_buffer_size = 16UL;
static const uint32_t write_buffer_size = 32UL;
static const uint32_t minimum_state_time_ms = 100UL;

static sys_ble_t *active_ble = NULL;
static BLECharacteristic *current_sensor_characteristic = NULL;
static BLECharacteristic *sensor_status_characteristic = NULL;
static BLECharacteristic *movement_detected_characteristic = NULL;
static BLECharacteristic *movement_count_characteristic = NULL;
static BLECharacteristic *device_mode_characteristic = NULL;
static BLECharacteristic *safe_time_min_characteristic = NULL;
static BLECharacteristic *safe_time_max_characteristic = NULL;
static BLECharacteristic *unsafe_time_min_characteristic = NULL;
static BLECharacteristic *unsafe_time_max_characteristic = NULL;
static BLECharacteristic *current_mode_characteristic = NULL;
static BLECharacteristic *tmos_sensitivity_characteristic = NULL;
static BLECharacteristic *reset_movement_count_characteristic = NULL;
static BLECharacteristic *require_sensor_reset_characteristic = NULL;

static BLECharacteristic *sys_ble_create_characteristic(
    BLEService *service,
    const char *uuid,
    uint32_t properties,
    bool notify,
    const char *description);
static void sys_ble_add_user_description(BLECharacteristic *characteristic, const char *description);
static void sys_ble_set_value(BLECharacteristic *characteristic, const char *value);
static void sys_ble_set_u32(BLECharacteristic *characteristic, uint32_t value);
static void sys_ble_set_i16(BLECharacteristic *characteristic, int16_t value);
static void sys_ble_set_bool(BLECharacteristic *characteristic, bool value);
static void sys_ble_notify(BLECharacteristic *characteristic);
static bool sys_ble_read_ascii(BLECharacteristic *characteristic, char *buffer, size_t buffer_size);
static bool sys_ble_parse_u32(const char *value, uint32_t *parsed_value);
static bool sys_ble_parse_i16(const char *value, int16_t *parsed_value);
static void sys_ble_apply_config_values(sys_ble_t *ble);
static const char *sys_ble_device_mode_name(sys_ble_device_mode_t mode);
static const char *sys_ble_current_mode_name(sys_ble_current_mode_t mode);

class sys_ble_server_callbacks_t : public BLEServerCallbacks
{
public:
    void onConnect(BLEServer *server)
    {
        (void)server;
        if (active_ble != NULL)
        {
            active_ble->_is_connected = true;
        }
    }

    void onDisconnect(BLEServer *server)
    {
        if (active_ble != NULL)
        {
            active_ble->_is_connected = false;
        }

        server->startAdvertising();
    }
};

class sys_ble_write_callbacks_t : public BLECharacteristicCallbacks
{
public:
    void onWrite(BLECharacteristic *characteristic)
    {
        uint32_t parsed_u32 = 0UL;
        int16_t parsed_i16 = 0;
        char value[write_buffer_size];

        if (active_ble == NULL)
        {
            return;
        }

        if (!sys_ble_read_ascii(characteristic, value, sizeof(value)))
        {
            return;
        }

        if (characteristic == device_mode_characteristic)
        {
            if (strcmp(value, "manual") == 0)
            {
                active_ble->_config.device_mode = sys_ble_device_mode_manual;
            }
            else if (strcmp(value, "automatic") == 0)
            {
                active_ble->_config.device_mode = sys_ble_device_mode_automatic;
            }
        }
        else if (characteristic == current_mode_characteristic)
        {
            if (strcmp(value, "safe") == 0)
            {
                active_ble->_config.current_mode = sys_ble_current_mode_safe;
            }
            else if (strcmp(value, "unsafe") == 0)
            {
                active_ble->_config.current_mode = sys_ble_current_mode_unsafe;
            }
        }
        else if (characteristic == safe_time_min_characteristic && sys_ble_parse_u32(value, &parsed_u32))
        {
            active_ble->_config.safe_min_ms = parsed_u32;
        }
        else if (characteristic == safe_time_max_characteristic && sys_ble_parse_u32(value, &parsed_u32))
        {
            active_ble->_config.safe_max_ms = parsed_u32;
        }
        else if (characteristic == unsafe_time_min_characteristic && sys_ble_parse_u32(value, &parsed_u32))
        {
            active_ble->_config.unsafe_min_ms = parsed_u32;
        }
        else if (characteristic == unsafe_time_max_characteristic && sys_ble_parse_u32(value, &parsed_u32))
        {
            active_ble->_config.unsafe_max_ms = parsed_u32;
        }
        else if (characteristic == tmos_sensitivity_characteristic && sys_ble_parse_i16(value, &parsed_i16))
        {
            active_ble->_config.tmos_motion_threshold = parsed_i16;
        }
        else if (characteristic == require_sensor_reset_characteristic)
        {
            if (strcmp(value, "1") == 0)
            {
                active_ble->_config.require_sensor_reset = true;
            }
            else if (strcmp(value, "0") == 0)
            {
                active_ble->_config.require_sensor_reset = false;
            }
        }
        else if (characteristic == reset_movement_count_characteristic && strcmp(value, "1") == 0)
        {
            active_ble->_config.reset_movement_count_requested = true;
        }

        sys_ble_apply_config_values(active_ble);
    }
};

static sys_ble_server_callbacks_t server_callbacks;
static sys_ble_write_callbacks_t write_callbacks;

void sys_ble_init(sys_ble_t *ble, const sys_ble_config_t *config)
{
    BLEServer *server = NULL;
    BLEService *statistics_service = NULL;
    BLEService *configuration_service = NULL;

    if (ble == NULL || config == NULL)
    {
        return;
    }

    ble->_config = *config;
    ble->_is_connected = false;
    active_ble = ble;

    BLEDevice::init(device_name);
    server = BLEDevice::createServer();
    server->setCallbacks(&server_callbacks);

    statistics_service = server->createService(BLEUUID(statistics_service_uuid), statistics_service_handles);
    current_sensor_characteristic = sys_ble_create_characteristic(
        statistics_service,
        current_sensor_uuid,
        BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_NOTIFY,
        true,
        "Current Sensor");
    sensor_status_characteristic = sys_ble_create_characteristic(
        statistics_service,
        sensor_status_uuid,
        BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_NOTIFY,
        true,
        "Sensor Status");
    movement_detected_characteristic = sys_ble_create_characteristic(
        statistics_service,
        movement_detected_uuid,
        BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_NOTIFY,
        true,
        "Movement Detected");
    movement_count_characteristic = sys_ble_create_characteristic(
        statistics_service,
        movement_count_uuid,
        BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_NOTIFY,
        true,
        "Movement Count");
    sys_ble_set_value(
        sys_ble_create_characteristic(
            statistics_service,
            statistics_service_name_uuid,
            BLECharacteristic::PROPERTY_READ,
            false,
            "Service Name"),
        statistics_service_name);

    configuration_service = server->createService(BLEUUID(configuration_service_uuid), configuration_service_handles);
    device_mode_characteristic = sys_ble_create_characteristic(
        configuration_service,
        device_mode_uuid,
        BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_WRITE,
        false,
        "Device Mode");
    safe_time_min_characteristic = sys_ble_create_characteristic(
        configuration_service,
        safe_time_min_uuid,
        BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_WRITE,
        false,
        "Min Time Safe");
    safe_time_max_characteristic = sys_ble_create_characteristic(
        configuration_service,
        safe_time_max_uuid,
        BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_WRITE,
        false,
        "Max Time Safe");
    unsafe_time_min_characteristic = sys_ble_create_characteristic(
        configuration_service,
        unsafe_time_min_uuid,
        BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_WRITE,
        false,
        "Min Time Unsafe");
    unsafe_time_max_characteristic = sys_ble_create_characteristic(
        configuration_service,
        unsafe_time_max_uuid,
        BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_WRITE,
        false,
        "Max Time Unsafe");
    current_mode_characteristic = sys_ble_create_characteristic(
        configuration_service,
        current_mode_uuid,
        BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_WRITE | BLECharacteristic::PROPERTY_NOTIFY,
        true,
        "Current Mode");
    tmos_sensitivity_characteristic = sys_ble_create_characteristic(
        configuration_service,
        tmos_sensitivity_uuid,
        BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_WRITE,
        false,
        "TMOS PIR Sensitivity");
    require_sensor_reset_characteristic = sys_ble_create_characteristic(
        configuration_service,
        require_sensor_reset_uuid,
        BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_WRITE,
        false,
        "Require Sensor Reset");
    reset_movement_count_characteristic = sys_ble_create_characteristic(
        configuration_service,
        reset_movement_count_uuid,
        BLECharacteristic::PROPERTY_WRITE,
        false,
        "Reset Movement Count");
    sys_ble_set_value(
        sys_ble_create_characteristic(
            configuration_service,
            configuration_service_name_uuid,
            BLECharacteristic::PROPERTY_READ,
            false,
            "Service Name"),
        configuration_service_name);

    sys_ble_apply_config_values(ble);
    sys_ble_set_value(current_sensor_characteristic, "pir");
    sys_ble_set_value(sensor_status_characteristic, "0");
    sys_ble_set_value(movement_detected_characteristic, "0");
    sys_ble_set_value(movement_count_characteristic, "0");
    sys_ble_set_value(reset_movement_count_characteristic, "0");

    statistics_service->start();
    configuration_service->start();
    BLEDevice::getAdvertising()->addServiceUUID(statistics_service_uuid);
    BLEDevice::getAdvertising()->addServiceUUID(configuration_service_uuid);
    server->startAdvertising();
}

void sys_ble_update(sys_ble_t *ble, const sys_ble_statistics_t *statistics)
{
    if (ble == NULL || statistics == NULL)
    {
        return;
    }

    sys_ble_set_value(current_sensor_characteristic, statistics->current_sensor);
    sys_ble_set_i16(sensor_status_characteristic, statistics->sensor_status);
    sys_ble_set_bool(movement_detected_characteristic, statistics->movement_detected);
    sys_ble_set_u32(movement_count_characteristic, statistics->movement_count);
    sys_ble_apply_config_values(ble);

    if (ble->_is_connected)
    {
        sys_ble_notify(current_sensor_characteristic);
        sys_ble_notify(sensor_status_characteristic);
        sys_ble_notify(movement_detected_characteristic);
        sys_ble_notify(movement_count_characteristic);
        sys_ble_notify(current_mode_characteristic);
    }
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
    sys_ble_set_value(reset_movement_count_characteristic, "0");
}

void sys_ble_set_current_mode(sys_ble_t *ble, sys_ble_current_mode_t current_mode)
{
    if (ble == NULL)
    {
        return;
    }

    ble->_config.current_mode = current_mode;
    sys_ble_set_value(current_mode_characteristic, sys_ble_current_mode_name(current_mode));
}

static BLECharacteristic *sys_ble_create_characteristic(
    BLEService *service,
    const char *uuid,
    uint32_t properties,
    bool notify,
    const char *description)
{
    BLECharacteristic *characteristic = service->createCharacteristic(uuid, properties);

    sys_ble_add_user_description(characteristic, description);

    if (notify)
    {
        characteristic->addDescriptor(new BLE2902());
    }

    if ((properties & BLECharacteristic::PROPERTY_WRITE) != 0UL)
    {
        characteristic->setCallbacks(&write_callbacks);
    }

    return characteristic;
}

static void sys_ble_add_user_description(BLECharacteristic *characteristic, const char *description)
{
    BLEDescriptor *descriptor = NULL;

    if (characteristic == NULL || description == NULL)
    {
        return;
    }

    descriptor = new BLEDescriptor("2901");
    descriptor->setValue(
        reinterpret_cast<uint8_t *>(const_cast<char *>(description)),
        strlen(description));
    characteristic->addDescriptor(descriptor);
}

static void sys_ble_set_value(BLECharacteristic *characteristic, const char *value)
{
    if (characteristic == NULL || value == NULL)
    {
        return;
    }

    characteristic->setValue(
        reinterpret_cast<uint8_t *>(const_cast<char *>(value)),
        strlen(value));
}

static void sys_ble_set_u32(BLECharacteristic *characteristic, uint32_t value)
{
    char buffer[ascii_buffer_size];
    const int result = snprintf(buffer, sizeof(buffer), "%lu", static_cast<unsigned long>(value));

    if (result > 0 && static_cast<size_t>(result) < sizeof(buffer))
    {
        sys_ble_set_value(characteristic, buffer);
    }
}

static void sys_ble_set_i16(BLECharacteristic *characteristic, int16_t value)
{
    char buffer[ascii_buffer_size];
    const int result = snprintf(buffer, sizeof(buffer), "%d", static_cast<int>(value));

    if (result > 0 && static_cast<size_t>(result) < sizeof(buffer))
    {
        sys_ble_set_value(characteristic, buffer);
    }
}

static void sys_ble_set_bool(BLECharacteristic *characteristic, bool value)
{
    sys_ble_set_value(characteristic, value ? "1" : "0");
}

static void sys_ble_notify(BLECharacteristic *characteristic)
{
    if (characteristic != NULL)
    {
        characteristic->notify();
    }
}

static bool sys_ble_read_ascii(BLECharacteristic *characteristic, char *buffer, size_t buffer_size)
{
    size_t length = 0UL;
    const uint8_t *data = NULL;

    if (characteristic == NULL || buffer == NULL || buffer_size == 0UL)
    {
        return false;
    }

    length = characteristic->getLength();
    data = characteristic->getData();
    if (data == NULL || length >= buffer_size)
    {
        return false;
    }

    for (size_t index = 0UL; index < length; ++index)
    {
        const uint8_t byte_value = data[index];
        if (byte_value < 32U || byte_value > 126U)
        {
            return false;
        }

        buffer[index] = static_cast<char>(byte_value);
    }

    buffer[length] = '\0';
    return true;
}

static bool sys_ble_parse_u32(const char *value, uint32_t *parsed_value)
{
    char *end_pointer = NULL;
    const unsigned long parsed = strtoul(value, &end_pointer, 10);

    if (parsed_value == NULL || end_pointer == value || *end_pointer != '\0')
    {
        return false;
    }

    if (parsed < minimum_state_time_ms)
    {
        return false;
    }

    *parsed_value = static_cast<uint32_t>(parsed);
    return true;
}

static bool sys_ble_parse_i16(const char *value, int16_t *parsed_value)
{
    char *end_pointer = NULL;
    const long parsed = strtol(value, &end_pointer, 10);

    if (parsed_value == NULL || end_pointer == value || *end_pointer != '\0')
    {
        return false;
    }

    if (parsed < 0L || parsed > 32767L)
    {
        return false;
    }

    *parsed_value = static_cast<int16_t>(parsed);
    return true;
}

static void sys_ble_apply_config_values(sys_ble_t *ble)
{
    uint32_t temporary_ms = 0UL;

    if (ble == NULL)
    {
        return;
    }

    if (ble->_config.safe_max_ms < ble->_config.safe_min_ms)
    {
        temporary_ms = ble->_config.safe_min_ms;
        ble->_config.safe_min_ms = ble->_config.safe_max_ms;
        ble->_config.safe_max_ms = temporary_ms;
    }

    if (ble->_config.unsafe_max_ms < ble->_config.unsafe_min_ms)
    {
        temporary_ms = ble->_config.unsafe_min_ms;
        ble->_config.unsafe_min_ms = ble->_config.unsafe_max_ms;
        ble->_config.unsafe_max_ms = temporary_ms;
    }

    sys_ble_set_value(device_mode_characteristic, sys_ble_device_mode_name(ble->_config.device_mode));
    sys_ble_set_u32(safe_time_min_characteristic, ble->_config.safe_min_ms);
    sys_ble_set_u32(safe_time_max_characteristic, ble->_config.safe_max_ms);
    sys_ble_set_u32(unsafe_time_min_characteristic, ble->_config.unsafe_min_ms);
    sys_ble_set_u32(unsafe_time_max_characteristic, ble->_config.unsafe_max_ms);
    sys_ble_set_value(current_mode_characteristic, sys_ble_current_mode_name(ble->_config.current_mode));
    sys_ble_set_i16(tmos_sensitivity_characteristic, ble->_config.tmos_motion_threshold);
    sys_ble_set_bool(require_sensor_reset_characteristic, ble->_config.require_sensor_reset);
}

static const char *sys_ble_device_mode_name(sys_ble_device_mode_t mode)
{
    if (mode == sys_ble_device_mode_manual)
    {
        return "manual";
    }

    return "automatic";
}

static const char *sys_ble_current_mode_name(sys_ble_current_mode_t mode)
{
    if (mode == sys_ble_current_mode_unsafe)
    {
        return "unsafe";
    }

    return "safe";
}
