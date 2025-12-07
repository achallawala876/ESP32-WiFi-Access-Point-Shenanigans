#pragma once // alternative to include guards in cpp?

#include <esp_err.h>
#include <esp_event_base.h>
#include <esp_wifi.h>
#include <mutex>
// we want STATION  to connect to routers
// scan seems to be just function call

namespace Wifi {

class Wifi {
    public:
        enum class state_e // strongly typed enum, so you must do state_e::<value> and then static cast it to an integer if you wanna print
        {
            NOT_INITIALIZED,
            INITIALIZED,
            READY_TO_CONNECT,
            CONNECTING,
            WAITING_FOR_IP,
            CONNECTED,
            DISCONNECTED,
            ERROR
        };

        Wifi(void);
        ~Wifi(void);
        Wifi(const Wifi& other);
        Wifi& operator=(const Wifi &other);
        Wifi(Wifi&& other) noexcept;
        Wifi& operator=(Wifi&& other) noexcept;

        esp_err_t init(void); // not void, return error - general philosophy of Simon's design
        esp_err_t begin(void);

        // const functions (return_type func_name(param) const { ... }) can:
        // 1. Be called on const instances of the class
        // 2. Does not modify any member variables of class (unless they are marked as mutable)
        // 3. Can only call other const member functions

        // the above differs from a const RETURN value (const return_type& func_name(param)  { ... })

        // (const return_type func_name(param)  { ... }) is REDUNDANT - return value is copied, so const has no effect

        // for a function to be constexpr, everything it uses must be evaluable at compile time

        const state_e& get_state(void) { // no static - unique to each wifi class instance
            return _state; // why does Simon make this constexpr?
        } // GPT says _state is STATIC, so const will be ignored... WHAT THE FUCK IS GPT SAYING

        constexpr static const char* get_mac(void) { // static as hardware is shared across all class instances - NO ORDER NEEDED FOR constexpr, static (and non-char attached const)
            return mac_addr_str;
        }
        
    private:
        // constexpr moves work from runtime to compile time - speed, smaller runtime footprint - say that this variable can be evaluated at compile time
        constexpr static const char* _ssid{"DeanBashir"}; // () is normal constructor, = is copy initialization (overloaded), and {} is uniform initialization (prevents narrowing - losing info casting from type to type)
        constexpr static const char* _password{"RibnanO206"};

        constexpr static const char* _log_tag{"WiFi"};

        // making these static and then defining memory in cpp file means same across all instances of Wifi class
        
        static char mac_addr_str[13]; // 12 for MAC w hex padding + 1 for null terminator, NOT CONST AS WE NEED TO COPY INTO THIS
        static state_e _state;
        static wifi_init_config_t wifi_init_config;
        static wifi_config_t wifi_config;

        // for when multiple cores can try to instantiate a Wifi object at the same time
        static std::mutex init_mutex;
        // for when multiple valid instances try to change state at the same time (it's a static private? what?)
        static std::mutex state_mutex;
        // how is this determined? why mutex on connect? should init not be enough to protect connect? needed for when user code reconnects the same time as handler due to disconnection
        static std::mutex connect_mutex;

        static esp_err_t _init(void);
        static esp_err_t _get_mac(void); // static method, so this can be called without a class instance (though it is private here)

        static void _wifi_event_handler(void* arg, esp_event_base_t event_base, int32_t event_id, void* event_data);
        static void _ip_event_handler(void* arg, esp_event_base_t event_base, int32_t event_id, void* event_data);
    };

}