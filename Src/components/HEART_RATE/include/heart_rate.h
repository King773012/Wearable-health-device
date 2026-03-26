#ifndef HEART_RATE_H
#define HEART_RATE_H
#include <stdint.h>
#include <stdbool.h>
#include "max30102.h"
#include "spo2_algorithm.h"     
#include "SSD1306.h"
#include "wifi_esp_mqtt.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_timer.h"
#include "wifi_esp_mqtt.h"

#define HR_AVG_WINDOW           4
#define FINGER_DETECT_THRESHOLD 50000
#define MIN_DT_MS               300   // ~200 BPM
#define MAX_DT_MS               2000  // ~30 BPM
#define MAXIM_BUFFER_SIZE       100   // 4s @ 25Hz

extern QueueHandle_t hr_spo2_queue;
extern bool finger_present;

typedef struct {
    uint8_t bpm;
    uint8_t spo2;
    
} heart_rate_spo2_result_t;

extern heart_rate_spo2_result_t result;
void heart_rate_reset(void);
bool heart_rate_check_for_beat(int32_t sample);
void heart_rate_spo2_task(void* pvParam);


#endif
