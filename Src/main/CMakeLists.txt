idf_component_register(SRCS "sensor.c"
                       INCLUDE_DIRS "."
                       REQUIRES esp_timer spi_flash MAX30102 HEART_RATE SPO2_ALGORITHM MPU6050 FALL_MOVE_DETECTION SSD1306 WIFI MCP9808)
                        