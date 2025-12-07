set(SOURCES ./src/main.cpp) # set SOURCES var
idf_component_register(SRCS ${SOURCES}
                        INCLUDE_DIRS . inc
                        REQUIRES freertos 
                        esp_common 
                        Gpio
                        esp_event
                        Wifi
                        nvs_flash) # those components are already compiled