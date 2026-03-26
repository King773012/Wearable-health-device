idf_component_register(SRCS "heart_rate.c"
                    INCLUDE_DIRS "include"
                    REQUIRES esp_timer MAX30102 SPO2_ALGORITHM SSD1306 WIFI)