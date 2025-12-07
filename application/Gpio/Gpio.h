#ifndef GPIO_H
#define GPIO_H

#include "driver/gpio.h"

namespace Gpio {

class GpioBase {

    protected:
    const gpio_num_t _pin;
    const gpio_config_t _cfg;
    const bool _inverted_logic;

    public:
    constexpr GpioBase(const gpio_num_t pin, const gpio_config_t& cfg, const bool inverted_logic = false) :
                _pin{pin}, 
                _cfg{cfg}, // passed as reference to not trigger the move constructor, we'd rather copy
                _inverted_logic{inverted_logic}

    {
        // constexpr makes stuff happen at compile time?
    }

    virtual bool state(void) = 0; // virtual fns allow you to pass around base class ptrs better
    virtual esp_err_t set(const bool state) = 0;
    [[nodiscard]] esp_err_t init(void); // gives warning if you don't do anything with return var of init
};

class GpioOutput : public GpioBase {

    bool _state = false; // map user wish, not what pin is doing?

    public:
    constexpr GpioOutput(const gpio_num_t pin, const bool inverted_logic = false) :
                GpioBase{pin, 
                        gpio_config_t{.pin_bit_mask = static_cast<uint64_t>(1) << pin,
                                      .mode = GPIO_MODE_OUTPUT,
                                      .pull_up_en = GPIO_PULLUP_DISABLE,
                                      .pull_down_en = GPIO_PULLDOWN_ENABLE,
                                      .intr_type = GPIO_INTR_DISABLE}, // user should not have to generate cfg structure
                        inverted_logic}
    {
        
    }
    
    esp_err_t init(void); // has its own implementation
    esp_err_t set(const bool state);
    // esp_err_t toggle(void);
    bool state(void) {return _state; } // easier to define here
};

} // namespace Gpio

#endif