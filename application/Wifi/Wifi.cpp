#include "WiFi.h"
#include <mutex>
#include "esp_check.h"
#include "esp_err.h"
#include <string.h> // so <string.h> searches system directories, while "string.h" searches local directories first
#include "esp_mac.h"
#include <algorithm> // for std::min

/////////////////////////////////////////////// NOTES ///////////////////////////////////////////////

// we want mutexes to protect stuff from the other core
// ESP_ERROR_CHECK will abort if not ESP_OK, but we wanna propagate errors up 
// THE ESP32 IS A STATION POINT (STA) AT THE MOMENT!

// how do we get tthe parameters to constructor? I know connstructor called from main, I guess we hardcode for now
// ESP_ERROR_CHECK triggers fatal error if not ESP_OK
// esp_wifi_connect() is a kickoff signal to the Wifi driver meant to not block app_main

// we need init method (constructor)
// figure out what ESP API calls to make
// static variable and organization is advanced, leave for now

// use WIFI_INIT_CONFIG_DEFAULT for esp_wifi_init, override some values such as ssid and password

// esp_wifi_connect to connect to AP (router)
// use handler to drive state machine rather than directly calling functions

// wifi_config_t
// WIFI_INIT_CONFIG_DEFAULT // what is this vs wifi_config_t? this is default macro for wifi_init_config_t, which is used by esp_wifi_init

// LOOKS LIKE ESP IDF API HAS CHANGED - REFACTOR AFTER COPYING OVER SIMON'S EXAMPLE

// memcpy(_password, password, strlen(password)+1): // +1 for null terminator ??? memcpy does not add null terminator?

/////////////////////////////////////////////////////////////////////////////////////////////////////

namespace Wifi { // just a general namespace in both .h and .cpp

// will need SCOPE qualifiers (Wifi::) for static members from priv in header up here too
// you just allocate storage in cpp file, so no need to say static again - also static here would make this var local to this file, defeating purpose of static as class instance

std::mutex Wifi::init_mutex;
std::mutex Wifi::connect_mutex;
std::mutex Wifi::state_mutex;
char Wifi::mac_addr_str[]{}; // {} will zero initialize the array
Wifi::state_e Wifi::_state{state_e::NOT_INITIALIZED};
wifi_init_config_t Wifi::wifi_init_config = WIFI_INIT_CONFIG_DEFAULT(); // wifi driver init config
wifi_config_t Wifi::wifi_config{}; // AP, STA, or NAN 0 initialized union

/////////////////////////////////////////////////////// PRIVATE, STATIC API METHODS //////////////////////////////////////////////////
// ESP_ERROR_CHECK(esp_event_loop_create_default()); // FreeRTOS task to manage default event loop - has message queue - drivers publish events to this - and your Wifi app registers a handler with this queue
// what about nvs flash init?

// you should have this private static init method called by public init method for safety/modularity
esp_err_t Wifi::_init() {
    ESP_LOGI(_log_tag, "%s:%d Waiting for init_mutx", __func__, __LINE__);
    std::lock_guard<std::mutex> init_guard(init_mutex);

    esp_err_t status{ESP_OK};

    // idk about deadlocking, but don't we want to keep the critical section small?
    // ESP_LOGI(_log_tag, "%s:%d Waiting for state_mutx", __func__, __LINE__);
    // std::lock_guard<std::mutex> state_guard(state_mutex);

    if (state_e::NOT_INITIALIZED == _state) { // if we haven't initialized yet, proceed (duh)
        
        ESP_LOGI(_log_tag, "%s:%d Calling esp_netif_init", __func__, __LINE__);
        status = esp_netif_init(); // 1) boots up network stack layer (LwIP - lightweight embedded TCP/IP stack - I don't need to know more rn)
        ESP_LOGI(_log_tag, "%s:%d esp_netif_init:%s", __func__, __LINE__, esp_err_to_name(status));

        if (ESP_OK == status) {
            ESP_LOGI(_log_tag, "%s:%d Calling esp_netif_create_default_wifi_sta", __func__, __LINE__);
            // very important semantics from a long time ago - const esp_netif_t* p means you cannot change object being pointed to, and esp_netif_t* const p means you cannot change pointer itself
            const esp_netif_t* const p_netif = esp_netif_create_default_wifi_sta(); // 2) sets up the default station network for WiFi
            ESP_LOGI(_log_tag, "%s:%d esp_netif_create_default_wifi_sta:%p", __func__, __LINE__, p_netif);

            if (nullptr == p_netif) {
                status = ESP_FAIL;
            }
        }

        if (ESP_OK == status) { // I find this control flow weird... still depending on esp_netif_init success?
            ESP_LOGI(_log_tag, "%s:%d Calling esp_wifi_init", __func__, __LINE__);
            status = esp_wifi_init(&wifi_init_config); // 3) this sets up the WiFi driver
            ESP_LOGI(_log_tag, "%s:%d esp_wifi_init:%s", __func__, __LINE__, esp_err_to_name(status));
        }
        
        // 4) Set up event handlers for WiFi and IP events
        if (ESP_OK == status) {
            ESP_LOGI(_log_tag, "%s:%d Calling esp_event_handler_instance_register for wifi", __func__, __LINE__);
            status = esp_event_handler_instance_register(WIFI_EVENT,
                                                        ESP_EVENT_ANY_ID,
                                                        &_wifi_event_handler, // &fn or fn doesn't matter for passing as argument?
                                                        nullptr,
                                                        nullptr);
            ESP_LOGI(_log_tag, "%s:%d esp_event_handler_instance_register for wifi:%s", __func__, __LINE__, esp_err_to_name(status));
        }

        if (ESP_OK == status) {
            ESP_LOGI(_log_tag, "%s:%d Calling esp_event_handler_instance_register for ip", __func__, __LINE__);
            status = esp_event_handler_instance_register(IP_EVENT,
                                                        ESP_EVENT_ANY_ID,
                                                        &_ip_event_handler,
                                                        nullptr,
                                                        nullptr);
            ESP_LOGI(_log_tag, "%s:%d esp_event_handler_instance_register for ip:%s", __func__, __LINE__, esp_err_to_name(status));
        }

        if (ESP_OK == status) {
            ESP_LOGI(_log_tag, "%s:%d Calling esp_wifi_set_mode", __func__, __LINE__);
            status = esp_wifi_set_mode(WIFI_MODE_STA); // 5) Set WiFi mode to station
            ESP_LOGI(_log_tag, "%s:%d esp_wifi_set_mode:%s", __func__, __LINE__, esp_err_to_name(status));
        }

        if (ESP_OK == status) { // 6) Set WiFi station point (STA) configuration - ssid, password, etc.

            // std::min is a templated function so it needs both arguments of the same type
            const size_t ssid_len_to_copy = std::min(strlen(_ssid), static_cast<size_t>(sizeof(wifi_config.sta.ssid))); // cap to size of ssid array in wifi_config, unchangeable (const)
            memcpy(wifi_config.sta.ssid, _ssid, ssid_len_to_copy); // strlcpy might be safter than memcpy

            const size_t password_len_to_copy = std::min(strlen(_password), static_cast<size_t>(sizeof(wifi_config.sta.password)));
            memcpy(wifi_config.sta.password, _password, password_len_to_copy);

            wifi_config.sta.threshold.authmode = WIFI_AUTH_WPA2_PSK; // every access point advertises an auth mode level, look for min WPA2 (wifi protected access) PSK (passkey) - prevent downgrade attacks?

            // DEPRECATED 
            // wifi_config.sta.pmf.cfg_capable = true;
            // wifi_config.sta.pmf.cfg_required = false;
            ESP_LOGI(_log_tag, "%s:%d Calling esp_wifi_set_config", __func__, __LINE__);
            status = esp_wifi_set_config(WIFI_IF_STA, &wifi_config);
            ESP_LOGI(_log_tag, "%s:%d esp_wifi_set_config:%s", __func__, __LINE__, esp_err_to_name(status));
        }

        if (ESP_OK == status) { // 7) Start wifi driver?
            ESP_LOGI(_log_tag, "%s:%d Calling esp_wifi_start", __func__, __LINE__);
            status = esp_wifi_start();
            ESP_LOGI(_log_tag, "%s:%d esp_wifi_start:%s", __func__, __LINE__,
                                                        esp_err_to_name(status));
        }

        if (ESP_OK == status) {
            ESP_LOGI(_log_tag, "%s:%d Waiting for state_mutx", __func__, __LINE__);
            std::lock_guard<std::mutex> state_guard(state_mutex);
            _state = state_e::INITIALIZED;
            ESP_LOGI(_log_tag, "%s:%d INITIALIZED", __func__, __LINE__);
        }
    }

    else if (state_e::ERROR == _state) {
        status = ESP_FAIL;
    }

    if (ESP_OK == status) {
        ESP_LOGI(_log_tag, "%s:%d Waiting for handler to post READY_TO_CONNECT before leaving _init", __func__, __LINE__);
        while (_state != state_e::READY_TO_CONNECT) {
            vTaskDelay(pdMS_TO_TICKS(10));
        }
    }

    return status;
}

// all handlers follow the same function pointer type as defined in esp_event.h
void Wifi::_wifi_event_handler(void* arg, esp_event_base_t event_base, int32_t event_id, void* event_data) {

    if (WIFI_EVENT == event_base) { // we wanna check if this is a WIFI EVENT in the first place
        const wifi_event_t event_type{static_cast<wifi_event_t>(event_id)}; // making instance of static_cast (safe, known at runtime, upcasting - base to derived)
        
        switch (event_type) {
            case WIFI_EVENT_STA_START: { // Interesting - you need {} to enforce variable scope for destructors of lock guards to be called at end of case
                ESP_LOGI(_log_tag, "%s:%d STA_START, waiting for state_mutx", __func__, __LINE__);
                std::lock_guard<std::mutex> lock(state_mutex); // lock inside here to keep the critical section small
                _state = state_e::READY_TO_CONNECT;
                ESP_LOGI(_log_tag, "%s:%d READY_TO_CONNECT", __func__, __LINE__);
                break;
            } 
            
            case WIFI_EVENT_STA_DISCONNECTED: {
                ESP_LOGI(_log_tag, "%s:%d STA_CONNECTED, waiting for state_mutx", __func__, __LINE__);
                std::lock_guard<std::mutex> lock(state_mutex);
                _state = state_e::WAITING_FOR_IP;
                ESP_LOGI(_log_tag, "%s:%d WAITING_FOR_IP", __func__, __LINE__);
                break;
            }
               
            default:
                // ESP_LOGW(_log_tag, "%s:%d Default switch case (%d)", __func__, __LINE__, event_id);
                break;
        }
    }
}

void Wifi::_ip_event_handler(void* arg, esp_event_base_t event_base, int32_t event_id, void* event_data) {

    if (IP_EVENT == event_base) {
        const ip_event_t event_type{static_cast<ip_event_t>(event_id)}; // making instance of static_cast (safe, known at runtime, upcasting - base to derived)
        
        switch (event_type) {
            case IP_EVENT_STA_GOT_IP: {
                ESP_LOGI(_log_tag, "%s:%d STA_GOT_IP, waiting for state_mutx", __func__, __LINE__);
                std::lock_guard<std::mutex> lock(state_mutex); // lock inside here to keep the critical section small
                _state = state_e::CONNECTED;
                ESP_LOGI(_log_tag, "%s:%d CONNECTED!", __func__, __LINE__);
                break;
            }
            
            case IP_EVENT_STA_LOST_IP: {
                ESP_LOGI(_log_tag, "%s:%d STA_LOST_IP, waiting for state_mutx", __func__, __LINE__);
                std::lock_guard<std::mutex> lock(state_mutex);
                _state = state_e::WAITING_FOR_IP;
                ESP_LOGI(_log_tag, "%s:%d WAITING_FOR_IP", __func__, __LINE__);
                break;
            }

            default: // everything else is for ethernet and access point
                // ESP_LOGW(_log_tag, "%s:%d Default switch case (%d)", __func__, __LINE__, event_id);
                break;
        }
    }

}

esp_err_t Wifi::_get_mac(void) {

    uint8_t mac_byte_buffer[6]{}; // {} zero initializes buffer of 6 otherwise garbage (RAM content), {} works with scalars and classes too 
    
    const esp_err_t status = esp_efuse_mac_get_default(mac_byte_buffer); // efuse memory (one time programmable) gets MAC burned in at factory

    // Simon's advice - handle return at end - Andrii's advice is handle in if conditions that exit early
    if (status == ESP_OK) {
        snprintf(mac_addr_str,
                sizeof(mac_addr_str),
                "%02X%02X%02X%02X%02X%02X", // 0 for pad, 2 for num digits, X for UPPERCASE hex
                mac_byte_buffer[0],
                mac_byte_buffer[1],
                mac_byte_buffer[2],
                mac_byte_buffer[3],
                mac_byte_buffer[4],
                mac_byte_buffer[5]); // snprintf always null terminates
    }

    return status;
}

/////////////////////////////////////////////////////// PUBLIC METHODS //////////////////////////////////////////////////

Wifi::Wifi(void) {
    // what is the point of the constructor if init method does all the heavy lifting?

    std::lock_guard<std::mutex> init_guard(init_mutex); // so lock_guard is a RAII wrapper (unlocks out of scope), and it takes a mutex type as it's template parameter (class<template> instance(constructor args))

    if (!get_mac()[0]) {
        if (ESP_OK != _get_mac()) {
            esp_restart(); // fatal error if we can't get MAC address
        }

    }
}

esp_err_t Wifi::init(void) {
    // do something?
    ESP_LOGI(_log_tag, "Wifi init called");
    return _init();
}

esp_err_t Wifi::begin(void) {
    ESP_LOGI(_log_tag, "%s:%d Waiting for connect_mutx", __func__, __LINE__);
    std::lock_guard<std::mutex> connect_guard(connect_mutex);

    esp_err_t status{ESP_OK}; // initialize status to ESP_OK, get used to this cpp {} syntax

    // idk about deadlocking, but don't we want to keep the critical section small?
    // ESP_LOGI(_log_tag, "%s:%d Waiting for state_mutx", __func__, __LINE__);
    // std::lock_guard<std::mutex> state_guard(state_mutex);

    switch(_state) {
        case state_e::READY_TO_CONNECT: // I guess handler will get us ready before begin is called
            ESP_LOGI(_log_tag, "%s:%d Calling esp_wifi_connect", __func__, __LINE__);
            status = esp_wifi_connect();
            ESP_LOGI(_log_tag, "%s:%d esp_wifi_connect:%s", __func__, __LINE__, esp_err_to_name(status));

            if (ESP_OK == status) {
                _state = state_e::CONNECTING;
            }
            
            break;

        // are there multiple instance implications for these?
        case state_e::CONNECTED:
        case state_e::WAITING_FOR_IP:
        case state_e::CONNECTING:
            break; // when would begin ever be called if this is done?
        
        // handle premature error state
        case state_e::DISCONNECTED: // I don't like this...

        case state_e::NOT_INITIALIZED: // who uninitialized?
        case state_e::INITIALIZED: // who initialized?
        case state_e::ERROR: // how error already?
            ESP_LOGE(_log_tag, "%s:%d Error state", __func__, __LINE__);
            status = ESP_FAIL; // why generic ESP_FAIL?
            break;

        // why no default in Simon's code?
    }

    return status;
}

} // namespace Wifi