#ifndef OPERATION_FW_TRAFFIC_LIGHT_H
#define OPERATION_FW_TRAFFIC_LIGHT_H

/* Author: H1M4W4R1 */

#include "systems/sys_motion_sensor.h"
#include "ui/ui_status_light.h"

#include <stdint.h>

#ifndef RG_GREEN_MIN_MS
#define RG_GREEN_MIN_MS 4000UL
#endif

#ifndef RG_GREEN_MAX_MS
#define RG_GREEN_MAX_MS 9000UL
#endif

#ifndef RG_RED_MIN_MS
#define RG_RED_MIN_MS 4000UL
#endif

#ifndef RG_RED_MAX_MS
#define RG_RED_MAX_MS 9000UL
#endif

#ifndef RG_TRANSITION_MS
#define RG_TRANSITION_MS 500UL
#endif

#ifndef RG_PENALTY_GREEN_MS
#define RG_PENALTY_GREEN_MS 3000UL
#endif

#ifndef RG_TMOS_MOTION_THRESHOLD
#define RG_TMOS_MOTION_THRESHOLD 60
#endif

typedef enum
{
    fw_traffic_light_state_green = 0,
    fw_traffic_light_state_red,
    fw_traffic_light_state_transition
} fw_traffic_light_state_t;

typedef struct
{
    ui_status_light_t _status_light;
    sys_motion_sensor_t _motion_sensor;
    fw_traffic_light_state_t _state;
    fw_traffic_light_state_t _next_state;
    uint32_t _state_started_ms;
    uint32_t _state_duration_ms;
    uint32_t _after_transition_duration_ms;
    ui_status_light_color_t _from_color;
    ui_status_light_color_t _to_color;
} fw_traffic_light_t;

void fw_traffic_light_init(fw_traffic_light_t *traffic_light);
void fw_traffic_light_update(fw_traffic_light_t *traffic_light);

#endif /* OPERATION_FW_TRAFFIC_LIGHT_H */
