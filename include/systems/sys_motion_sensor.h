#ifndef SYSTEMS_SYS_MOTION_SENSOR_H
#define SYSTEMS_SYS_MOTION_SENSOR_H

/* Author: H1M4W4R1 */

#include <stdbool.h>
#include <stdint.h>

typedef enum
{
    sys_motion_sensor_digital_pir = 0,
    sys_motion_sensor_tmos_pir
} sys_motion_sensor_backend_t;

typedef struct
{
    sys_motion_sensor_backend_t _backend;
    bool _tmos_ready;
    int16_t _tmos_motion_threshold;
} sys_motion_sensor_t;

void sys_motion_sensor_init(sys_motion_sensor_t *sensor, int16_t tmos_motion_threshold);
bool sys_motion_sensor_detected(sys_motion_sensor_t *sensor);

#endif /* SYSTEMS_SYS_MOTION_SENSOR_H */
