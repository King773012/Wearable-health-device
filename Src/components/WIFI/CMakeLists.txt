idf_component_register(SRCS "wifi_esp_mqtt.c"
                    INCLUDE_DIRS "include"
                    REQUIRES driver esp_wifi nvs_flash esp_event mqtt) 