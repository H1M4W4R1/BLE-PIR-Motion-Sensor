#ifndef UI_UI_STATUS_LIGHT_H
#define UI_UI_STATUS_LIGHT_H

/* Author: H1M4W4R1 */

#include <stdint.h>

typedef enum
{
    ui_status_light_color_black = 0,
    ui_status_light_color_green,
    ui_status_light_color_red,
    ui_status_light_color_yellow
} ui_status_light_color_t;

typedef struct
{
    uint8_t _brightness;
} ui_status_light_t;

void ui_status_light_init(ui_status_light_t *light, uint8_t brightness);
void ui_status_light_show_all(ui_status_light_t *light, ui_status_light_color_t color);
void ui_status_light_show_blend(
    ui_status_light_t *light,
    ui_status_light_color_t from_color,
    ui_status_light_color_t to_color,
    uint8_t amount);

#endif /* UI_UI_STATUS_LIGHT_H */
