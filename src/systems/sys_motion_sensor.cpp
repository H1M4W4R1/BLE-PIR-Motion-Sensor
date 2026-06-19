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
static bool sys_motion_sensor_digital_pir_detected(void);
static bool sys_motion_sensor_tmos_pir_detected(sys_motion_sensor_t *sensor);

void sys_motion_sensor_init(sys_motion_sensor_t *sensor, int16_t tmos_motion_threshold)
{
    if (sensor == NULL)
    {
        return;
    }

    sensor->_backend = sys_motion_sensor_digital_pir;
    sensor->_tmos_ready = false;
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
        return sys_motion_sensor_tmos_pir_detected(sensor);
    }

    return sys_motion_sensor_digital_pir_detected();
}

static bool sys_motion_sensor_i2c_device_exists(uint8_t address)
{
    Wire.beginTransmission(address);
    return Wire.endTransmission() == 0U;
}

static bool sys_motion_sensor_digital_pir_detected(void)
{
    const int value = digitalRead(pir_signal_pin);
    return value == HIGH;
}

static bool sys_motion_sensor_tmos_pir_detected(sys_motion_sensor_t *sensor)
{
    int16_t motion = 0;
    const int32_t result = tmos.getMotionValue(&motion);
    return sensor->_tmos_ready && result == 0 && motion >= sensor->_tmos_motion_threshold;
}
