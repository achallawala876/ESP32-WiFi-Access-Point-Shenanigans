#ifndef MAIN_H
#define MAIN_H

// I don't like putting headers here unless needed
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "Gpio.h"
#include "Wifi.h"

#define pdSECOND pdMS_TO_TICKS(1000)

class Main final{ // final prevents inheritance
    public:
        esp_err_t setup(void);
        void toggle_led(void);
        Gpio::GpioOutput led{GPIO_NUM_2, true};
        Wifi::Wifi wifi;
};

#endif