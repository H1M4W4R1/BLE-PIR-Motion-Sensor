/* Author: H1M4W4R1 */

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wconversion"
#pragma GCC diagnostic ignored "-Wundef"
#include <Arduino.h>
#include <esp_system.h>
#pragma GCC diagnostic pop

#include "operation/fw_traffic_light.h"

/* Arduino entry points require this context to persist between loop calls. */
static fw_traffic_light_t traffic_light;

void setup()
{
    Serial.begin(115200);
    randomSeed(esp_random());
    fw_traffic_light_init(&traffic_light);
}

void loop()
{
    fw_traffic_light_update(&traffic_light);
    delay(20U);
}
