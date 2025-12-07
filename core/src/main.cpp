#include "main.h"

#include "esp_event.h"
#include "nvs_flash.h"
#include "esp_log.h"

#define LOG_LEVEL_LOCAL ESP_LOG_V
#define LOG_TAG "MAIN"

static Main my_main; // make this static to limit Main scope to this file

extern "C" void app_main(void)
{
    ESP_ERROR_CHECK(esp_event_loop_create_default()); // default event loop for esp event library, it all starts from here (event queue formed and dispatched to handlers)
    ESP_ERROR_CHECK(nvs_flash_init()); // needed for wifi driver to read stuff from flash from factory burn
    ESP_ERROR_CHECK(my_main.setup()); // abort if not okay

    while (1) {
        my_main.toggle_led();
    }
}

esp_err_t Main::setup(void) {
    esp_err_t status{ESP_OK};

    // so if you dont wanna quit on first error and do a cascade of inits, use OR to carry the error status forward
    status |= led.init();
    status |= wifi.init();
    
    if (ESP_OK == status) {
        status |= wifi.begin();
    }

    return status;
}

void Main::toggle_led(void) {
    ESP_LOGI(LOG_TAG, "Hello World"); // information log appears as green in ascii terminal
    ESP_LOGD(LOG_TAG, "LED on");
    led.set(true);
    vTaskDelay(pdSECOND);
    ESP_LOGD(LOG_TAG, "LED off");
    led.set(false);
    vTaskDelay(pdSECOND);
}
