#ifndef MAX30102_H
#define MAX30102_H

#include <stdbool.h>
#include <stdint.h>
#include "driver/i2c_master.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "wifi_esp_mqtt.h"
#include "esp_log.h"

#define MAX30102_ADDR       0x57

#define REG_INTR_STATUS_1       0x00
#define REG_INTR_STATUS_2       0x01
#define REG_INTR_ENABLE_1       0x02
#define REG_INTR_ENABLE_2       0x03
#define REG_FIFO_WR_PTR         0x04
#define REG_FIFO_OVF_COUNTER    0x05
#define REG_FIFO_RD_PTR         0x06
#define REG_FIFO_DATA           0x07
#define REG_FIFO_CONFIG         0x08
#define REG_MODE_CONFIG         0x09
#define REG_PILOT_PA            0x10
#define REG_SPO2_CONFIG         0x0A
#define REG_LED1_PA             0x0C
#define REG_LED2_PA             0x0D
#define REG_MULTI_LED_CTRL1     0x11
#define REG_MULTI_LED_CTRL2     0x12
#define REG_TEMP_INTEGER        0x1F
#define REG_TEMP_FRACTION       0x20
#define REG_TEMP_CONFIG         0x21
#define REG_REV_ID              0xFE
#define REG_PART_ID             0xFF
#define EXPECTED_PARTID         0x15  

#define SAMPLE_AVERAGE        4

extern i2c_master_dev_handle_t max30102_handle;
extern QueueHandle_t temp_queue;

typedef enum {
    MAX30102_MODE_HR_ONLY = 0x02,
    MAX30102_MODE_SPO2_EN = 0x03,
    MAX30102_MODE_MULTI_EN = 0x07
} max30102_mode_t;

typedef struct{
    uint32_t red;
    uint32_t ir;
}max30102_sample_t;

esp_err_t max30102_init(void);
esp_err_t max30102_read_temperature(float *temp_c);///
esp_err_t max30102_read_sample(max30102_sample_t *sample);
int max30102_read_fifo(max30102_sample_t *buf, int max_samples);
void max_temp_task(void *pvParam);

#endif