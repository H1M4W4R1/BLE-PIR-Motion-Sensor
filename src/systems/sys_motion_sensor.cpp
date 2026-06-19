/* Author: H1M4W4R1 */

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wconversion"
#pragma GCC diagnostic ignored "-Wundef"
#include <Arduino.h>
#include <M5_STHS34PF80.h>
#include <Wire.h>
#pragma GCC diagnostic pop

#include "systems/sys_motion_sensor.h"

#include <stdbool.h>
#include <stdint.h>

static const uint8_t pir_signal_pin = 32U;
static const uint8_t grove_sda_pin = 26U;
static const uint8_t grove_scl_pin = 32U;
static M5_STHS34PF80 tmos;

static bool sys_motion_sensor_i2c_device_exists(uint8_t address);
static bool sys_motion_sensor_digital_pir_detected(sys_motion_sensor_t *sensor);
static bool sys_motion_sensor_tmos_pir_detected(sys_motion_sensor_t *sensor);
static int16_t sys_motion_sensor_read_digital_pir(void);

void sys_motion_sensor_init(sys_motion_sensor_t *sensor, int16_t tmos_motion_threshold)
{
    if (sensor == NULL)
    {
        return;
    }

    sensor->_backend = sys_motion_sensor_digital_pir;
    sensor->_tmos_ready = false;
    sensor->_movement_detected = false;
    sensor->_sensor_value = 0;
    sensor->_tmos_motion_threshold = tmos_motion_threshold;

    Wire.begin(grove_sda_pin, grove_scl_pin);
    if (sys_motion_sensor_i2c_device_exists(STHS34PF80_I2C_ADDRESS))
    {
        sensor->_tmos_ready = tmos.begin(&Wire, STHS34PF80_I2C_ADDRESS, grove_sda_pin, grove_scl_pin);
        if (sensor->_tmos_ready)
        {
            const int32_t init_result = tmos.init();
            sensor->_tmos_ready = init_result == 0;
        }
    }

    if (sensor->_tmos_ready)
    {
        sensor->_backend = sys_motion_sensor_tmos_pir;
    }
    else
    {
        pinMode(pir_signal_pin, INPUT);
    }
}

bool sys_motion_sensor_detected(sys_motion_sensor_t *sensor)
{
    if (sensor == NULL)
    {
        return false;
    }

    if (sensor->_backend == sys_motion_sensor_tmos_pir)
    {
        sensor->_movement_detected = sys_motion_sensor_tmos_pir_detected(sensor);
        return sensor->_movement_detected;
    }

    sensor->_movement_detected = sys_motion_sensor_digital_pir_detected(sensor);
    return sensor->_movement_detected;
}

const char *sys_motion_sensor_backend_name(const sys_motion_sensor_t *sensor)
{
    if (sensor == NULL)
    {
        return "pir";
    }

    if (sensor->_backend == sys_motion_sensor_tmos_pir)
    {
        return "tmos";
    }

    return "pir";
}

int16_t sys_motion_sensor_value(const sys_motion_sensor_t *sensor)
{
    if (sensor == NULL)
    {
        return 0;
    }

    return sensor->_sensor_value;
}

int16_t sys_motion_sensor_tmos_threshold(const sys_motion_sensor_t *sensor)
{
    if (sensor == NULL)
    {
        return 0;
    }

    return sensor->_tmos_motion_threshold;
}

void sys_motion_sensor_set_tmos_threshold(sys_motion_sensor_t *sensor, int16_t tmos_motion_threshold)
{
    if (sensor == NULL)
    {
        return;
    }

    sensor->_tmos_motion_threshold = tmos_motion_threshold;
}

static bool sys_motion_sensor_i2c_device_exists(uint8_t address)
{
    Wire.beginTransmission(address);
    return Wire.endTransmission() == 0U;
}

static bool sys_motion_sensor_digital_pir_detected(sys_motion_sensor_t *sensor)
{
    sensor->_sensor_value = sys_motion_sensor_read_digital_pir();
    return sensor->_sensor_value != 0;
}

static bool sys_motion_sensor_tmos_pir_detected(sys_motion_sensor_t *sensor)
{
    int16_t motion = 0;
    const int32_t result = tmos.getMotionValue(&motion);
    sensor->_sensor_value = motion;
    return sensor->_tmos_ready && result == 0 && motion >= sensor->_tmos_motion_threshold;
}

static int16_t sys_motion_sensor_read_digital_pir(void)
{
    const int value = digitalRead(pir_signal_pin);
    return (value == HIGH) ? 1 : 0;
}
