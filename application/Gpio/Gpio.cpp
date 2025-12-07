#include "gpio.h"

namespace Gpio {

[[nodiscard]] esp_err_t GpioBase::init(void) {
    esp_err_t status{ESP_OK}; // cleaner way of initializing status int var
    status |= gpio_config(&_cfg); // address of cfg, OR is easier than checking each time
    return status;
}

[[nodiscard]] esp_err_t GpioOutput::init(void) {
    esp_err_t status{GpioBase::init()}; // do not reuse code, call base method

    if (ESP_OK == status) // avoids bug with status == ESP_OK 
        status |= set(_inverted_logic);

    return status;
}

esp_err_t GpioOutput::set(const bool state) {
    _state = state;
    return gpio_set_level(_pin, _inverted_logic ? !_state : _state); // if inverted logic on, set opposite, or else as is
}

}