idf_component_register(SRCS "SSD1306.c"
                    INCLUDE_DIRS "include"
                    REQUIRES esp_timer esp_driver_i2c WIFI HEART_RATE MCP9808)