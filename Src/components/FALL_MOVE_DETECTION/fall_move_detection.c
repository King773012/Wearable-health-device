#include "fall_move_detection.h"

static const char *TAG = "FALL_MOVED";

#define READ_INTERVAL_MS        100

#define FREEFALL_THRESHOLD      0.4f
#define IMPACT_THRESHOLD        1.0f
#define ROTATION_MIN            20.0f
#define ROTATION_MAX            500.0f
#define LIE_DOWN_MAX            15.0f
#define TRIGGER_TIMEOUT_MS      800
#define LIE_DOWN_TIME_MS        800
#define POST_FALL_HOLD_MS       3000

#define MOTION_THRESHOLD        0.7f
#define STILL_TIMEOUT_MS        4000       

typedef enum {
    STATE_IDLE,
    STATE_FREEFALL,
    STATE_IMPACT,
    STATE_WAIT_LIE_DOWN
} fall_state_t;

static struct {
    fall_state_t state;
    uint64_t trigger_time_us;
    uint64_t last_fall_us;
} fall_detector = {0};

static float prev_accel_x = 0.0f;
static float prev_accel_y = 0.0f;
static float prev_accel_z = 0.0f;

static uint64_t last_movement_us = 0;
static bool showing_health_data = false;  // true = đang hiện HR/SpO2/Temp, false = hiện giờ

static inline float vec_mag(float x, float y, float z) {
    return sqrtf(x*x + y*y + z*z);
}

void fall_init(void) {
    fall_detector.state = STATE_IDLE;
    fall_detector.trigger_time_us = 0;
    fall_detector.last_fall_us = 0;

    last_movement_us = esp_timer_get_time();
    showing_health_data = false;
}

void fall_detected_result_task(void *pvParameters)
{
    TickType_t last_wake = xTaskGetTickCount();
    fall_init();
    for (;;)
    {
        uint64_t now_us = esp_timer_get_time();

        mpu6050_gyro_data_axes_t gyro;
        mpu6050_accel_data_axes_t accel;
        float temp;

        if (mpu6050_get_motion(mpu6050_handle, &gyro, &accel, &temp) != ESP_OK) {
            ESP_LOGE(TAG, "Failed to read MPU6050");
            vTaskDelayUntil(&last_wake, pdMS_TO_TICKS(200));
            continue;
        }

        float acc_mag = vec_mag(accel.x_axis, accel.y_axis, accel.z_axis);
        float gyro_mag = vec_mag(gyro.x_axis, gyro.y_axis, gyro.z_axis);

        bool fall_detected_this_cycle = false;

        switch (fall_detector.state) {
            case STATE_IDLE:
                if (acc_mag <= FREEFALL_THRESHOLD) {
                    fall_detector.state = STATE_FREEFALL;
                    fall_detector.trigger_time_us = now_us;
                    ESP_LOGI(TAG, "Free fall detected (%.2fg)", acc_mag);
                }
                break;

            case STATE_FREEFALL:
                if (now_us - fall_detector.trigger_time_us > TRIGGER_TIMEOUT_MS * 1000ULL) {
                    fall_detector.state = STATE_IDLE;
                    ESP_LOGW(TAG, "Free fall timeout");
                } else if (acc_mag >= IMPACT_THRESHOLD) {
                    fall_detector.state = STATE_IMPACT;
                    fall_detector.trigger_time_us = now_us;
                    ESP_LOGI(TAG, "Impact detected (%.2fg)", acc_mag);
                }
                break;

            case STATE_IMPACT:
                if (now_us - fall_detector.trigger_time_us > TRIGGER_TIMEOUT_MS * 1000ULL) {
                    fall_detector.state = STATE_IDLE;
                } else if (gyro_mag >= ROTATION_MIN && gyro_mag <= ROTATION_MAX) {
                    fall_detector.state = STATE_WAIT_LIE_DOWN;
                    fall_detector.trigger_time_us = now_us;
                    ESP_LOGI(TAG, "Rotation detected (%.1f °/s)", gyro_mag);
                }
                break;

            case STATE_WAIT_LIE_DOWN:
                if (now_us - fall_detector.trigger_time_us >= LIE_DOWN_TIME_MS * 1000ULL) {
                    if (gyro_mag <= LIE_DOWN_MAX) {
                        if (now_us - fall_detector.last_fall_us >= POST_FALL_HOLD_MS * 1000ULL) {
                            fall_detected_this_cycle = true;
                            fall_detector.last_fall_us = now_us;
                            ESP_LOGE(TAG, "FALL DETECTED!");
                        }
                    }
                    fall_detector.state = STATE_IDLE;
                }
                break;
        }
        
        if (fall_detected_this_cycle && result.bpm > 80) {
            text_msg_t msg = { .src = TEXT_SRC_FALL };
            strcpy(msg.text, "FALL");
            xQueueSend(text_queue, &msg, pdMS_TO_TICKS(10));
            xQueueSend(text_queue_mqtt, &msg, pdMS_TO_TICKS(10));
        }

//
        float delta_g = fabsf(accel.x_axis - prev_accel_x) +
                        fabsf(accel.y_axis - prev_accel_y) +
                        fabsf(accel.z_axis - prev_accel_z);

        prev_accel_x = accel.x_axis;
        prev_accel_y = accel.y_axis;
        prev_accel_z = accel.z_axis;

        text_msg_t motion_msg = { .src = TEXT_SRC_MOTION };

        if (delta_g > MOTION_THRESHOLD) 
        {
            last_movement_us = now_us;
            if (showing_health_data) {
                strcpy(motion_msg.text, "SHOW_TIME"); 
                xQueueSend(text_queue, &motion_msg, pdMS_TO_TICKS(10));
                showing_health_data = false;
                ESP_LOGI(TAG, "Movement detected -> switch to TIME display");
            }
        } 
        else 
        {
            if ((now_us - last_movement_us >= STILL_TIMEOUT_MS * 1000ULL) && !showing_health_data) 
            {
                strcpy(motion_msg.text, "STILL");
                xQueueSend(text_queue, &motion_msg, pdMS_TO_TICKS(10));
                showing_health_data = true;
                ESP_LOGI(TAG, "Still for 10s -> switch to HEALTH DATA");
            }
        }
        vTaskDelayUntil(&last_wake, pdMS_TO_TICKS(READ_INTERVAL_MS));
    }
}