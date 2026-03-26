idf_component_register(SRCS "fall_move_detection.c"
                    INCLUDE_DIRS "include"
                    REQUIRES esp_timer MPU6050 HEART_RATE SSD1306 WIFI)