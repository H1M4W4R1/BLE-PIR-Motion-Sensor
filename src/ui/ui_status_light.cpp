/* Author: H1M4W4R1 */

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wconversion"
#pragma GCC diagnostic ignored "-Wfloat-conversion"
#pragma GCC diagnostic ignored "-Wshadow"
#pragma GCC diagnostic ignored "-Wundef"
#include <Arduino.h>
#include <FastLED.h>
#pragma GCC diagnostic pop

#include "ui/ui_status_light.h"

#include <stddef.h>
#include <stdint.h>

static const uint8_t led_pin = 27U;
static const size_t led_count = 25U;
static CRGB leds[25];

static CRGB ui_status_light_to_crgb(ui_status_light_color_t color);

void ui_status_light_init(ui_status_light_t *light, uint8_t brightness)
{
    if (light == NULL)
    {
        return;
    }

    light->_brightness = brightness;
    FastLED.addLeds<WS2812, led_pin, GRB>(leds, led_count);
    FastLED.setBrightness(light->_brightness);
}

void ui_status_light_show_all(ui_status_light_t *light, ui_status_light_color_t color)
{
    if (light == NULL)
    {
        return;
    }

    fill_solid(leds, led_count, ui_status_light_to_crgb(color));
    FastLED.show();
}

void ui_status_light_show_blend(
    ui_status_light_t *light,
    ui_status_light_color_t from_color,
    ui_status_light_color_t to_color,
    uint8_t amount)
{
    if (light == NULL)
    {
        return;
    }

    fill_solid(
        leds,
        led_count,
        blend(ui_status_light_to_crgb(from_color), ui_status_light_to_crgb(to_color), amount));
    FastLED.show();
}

static CRGB ui_status_light_to_crgb(ui_status_light_color_t color)
{
    if (color == ui_status_light_color_green)
    {
        return CRGB::Green;
    }

    if (color == ui_status_light_color_red)
    {
        return CRGB::Red;
    }

    if (color == ui_status_light_color_yellow)
    {
        return CRGB::Yellow;
    }

    return CRGB::Black;
}
