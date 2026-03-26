#ifndef MCP9808_H
#define MCP9808_H

#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "driver/i2c_master.h"
#include "SSD1306.h"
#include "wifi_esp_mqtt.h"
#include "esp_log.h"
#include "esp_timer.h"

#define MCP9808_ADDR           0x1
#define REG_CONFIG             0x01
#define RED_UPPER_TEMP         0x02
#define REG_LOWER_TEMP         0x03
#define REG_CRIT_TEMP          0x04
#define REG_TEMP               0x05
#define REG_MANUF_ID           0x06
#define REG_DEVICE_ID          0x07
#define REG_RESOLUTION         0x08

extern i2c_master_dev_handle_t mcp9808_handle;
// extern QueueHandle_t temp_queue;

esp_err_t mcp9808_init(void);
esp_err_t mcp9808_read_temperature(float *temp_c);
void mcp9808_task(void *pvParam);

#endif 