idf_component_register(SRCS "mcp9808.c"
                    INCLUDE_DIRS "include"
                    PRIV_REQUIRES esp_timer SSD1306 WIFI)