#include "esp_wifi.h"
#include "esp_netif.h"
#include "esp_event.h"
#include "nvs_flash.h"
#include "services/C6Maintenance.h"
static_assert(CONFIG_ESP_HOSTED_CP_TARGET_ESP32C6 && CONFIG_ESP_HOSTED_SDIO_SLOT==1 &&
    CONFIG_ESP_HOSTED_SDIO_PIN_CLK==18 && CONFIG_ESP_HOSTED_SDIO_PIN_CMD==19 &&
    CONFIG_ESP_HOSTED_SDIO_PIN_D0==14 && CONFIG_ESP_HOSTED_SDIO_PIN_D1==15 &&
    CONFIG_ESP_HOSTED_SDIO_PIN_D2==16 && CONFIG_ESP_HOSTED_SDIO_PIN_D3==17 &&
    CONFIG_ESP_HOSTED_SDIO_GPIO_RESET_SLAVE==54,"Updater must match the Waveshare P4 4.3 wiring");
extern "C" void app_main() {
    ESP_LOGI("petey","Isolated C6 maintenance; P4 application-only flash, existing NVS retained");
    ESP_ERROR_CHECK(nvs_flash_init());
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    wifi_init_config_t cfg=WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));
    char version[24];desktop::inspectC6(version,sizeof(version));
    ESP_LOGI("petey","C6 maintenance finished; running version %s. Restore the normal P4 application now.",version);
}
