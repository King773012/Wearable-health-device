
#ifndef WIFI_ESP_MQTT_H
#define WIFI_ESP_MQTT_H

#include "esp_wifi.h"
#include "esp_event.h"
#include "nvs_flash.h"
#include "esp_sntp.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include <time.h>
#include <string.h>
#include "esp_err.h"
#include "mqtt_client.h"

#define WIFI_SSID   "Nhat Nam"
#define WIFI_PASS   "12345671"

#define MQTT_BROKER_URI   "mqtt://192.168.1.9:1884"
#define MQTT_TOPIC_SENSOR  "device/sensor"
#define MQTT_TOPIC_FALL    "device/fall"
#define MQTT_USERNAME NULL
#define MQTT_PASSWORD NULL

extern QueueHandle_t text_queue;
extern QueueHandle_t text_queue_mqtt;
extern QueueHandle_t hr_spo2_queue_mqtt;
extern QueueHandle_t temp_queue_mqtt;

typedef enum {
    TEXT_SRC_MQTT,
    TEXT_SRC_SENSOR,
    TEXT_SRC_SYSTEM,
    TEXT_SRC_FALL,
    TEXT_SRC_MOTION
} text_source_t;

typedef struct {
    text_source_t src;  
    char text[128];      
} text_msg_t;


void wifi_sntp_init(void);
void mqtt_start(void);

esp_err_t mqtt_send_sensor_data(int heart, float temp, int spo2);
esp_err_t mqtt_send_fall_event(const char *severity);

#endif
