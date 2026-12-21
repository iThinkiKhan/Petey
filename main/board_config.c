#include "bsp/esp-bsp.h"

static esp_err_t read_landscape_touch(esp_lcd_touch_handle_t touch, esp_lcd_touch_point_data_t *points,
                                      uint8_t *count, uint8_t capacity, void *context) {
    (void)context;
    esp_err_t err = esp_lcd_touch_read_data(touch);
    if (err != ESP_OK) return err;
    err = esp_lcd_touch_get_data(touch, points, count, capacity);
    if (err != ESP_OK) return err;
    // Invert the display bridge's ROTATE_90 mapping (panel_x = 479 - y, panel_y = x).
    for (unsigned i = 0; i < *count; ++i) {
        const uint16_t panel_x = points[i].x;
        if (panel_x >= BSP_LCD_H_RES || points[i].y >= BSP_LCD_V_RES) return ESP_ERR_INVALID_SIZE;
        points[i].x = points[i].y;
        points[i].y = BSP_LCD_H_RES - 1 - panel_x;
    }
    return ESP_OK;
}

// The board package registers one pointer by default. Preserve its display,
// touch handle and rotation, and use the adapter's tracked multitouch slots.
lv_indev_t *__real_esp_lv_adapter_register_touch(const esp_lv_adapter_touch_config_t *);
lv_indev_t *__wrap_esp_lv_adapter_register_touch(const esp_lv_adapter_touch_config_t *original) {
    esp_lv_adapter_touch_config_t config = *original;
    config.multi_touch.mode = ESP_LV_ADAPTER_TOUCH_MODE_MULTI_CONTROL;
    config.multi_touch.pointers = 3;
    config.callbacks.custom_touch_read = read_landscape_touch;
    return __real_esp_lv_adapter_register_touch(&config);
}

// Expand the vendor's C initializer in C: its nested callbacks intentionally
// default to zero, which C++ -Wmissing-field-initializers rejects.
bsp_display_cfg_t desktop_board_config(void) {
    bsp_display_cfg_t cfg = {
        .lv_adapter_cfg = ESP_LV_ADAPTER_DEFAULT_CONFIG(),
        .rotation = ESP_LV_ADAPTER_ROTATE_90,
        .tear_avoid_mode = ESP_LV_ADAPTER_TEAR_AVOID_MODE_TRIPLE_PARTIAL,
        .touch_flags = { .swap_xy = 0, .mirror_x = 0, .mirror_y = 0 }
    };
    return cfg;
}
