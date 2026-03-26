#ifndef FALL_MOVE_DETECTION_H
#define FALL_MOVE_DETECTION_H

#include <stdbool.h>
#include <stdint.h>
#include <math.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "mpu6050.h"
#include "heart_rate.h"
#include "SSD1306.h"
#include "wifi_esp_mqtt.h"
#include "esp_timer.h"
#include "esp_log.h"



typedef struct {
    float acc_magnitude_g;
    float gyro_magnitude_dps;
    bool fall_detected;
    uint32_t timestamp_ms;
} fall_result_t;

extern mpu6050_handle_t mpu6050_handle;
void fall_init(void);
fall_result_t fall_update(void);
void fall_detected_result_task(void*pvParam);

#endif