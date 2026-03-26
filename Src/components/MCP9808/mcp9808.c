#include "mcp9808.h"

// QueueHandle_t temp_queue = NULL;
static const char *TAG = "TEMP_SENSOR";

static esp_err_t mcp9808_write_reg(uint8_t reg, uint8_t val)
{
    uint8_t data[2]= {reg, val};
    return i2c_master_transmit(mcp9808_handle, data, 2, -1);
}

static esp_err_t mcp9808_read_regs(uint8_t reg, uint8_t *buf, size_t len)
{
    return i2c_master_transmit_receive(mcp9808_handle, &reg, 1, buf, len, -1);
}


esp_err_t mcp9808_init(void)
{
    uint8_t buf[2];
    uint16_t manuf_id, device_id;
    mcp9808_read_regs(REG_MANUF_ID, buf, 2);
    manuf_id = (buf[0] << 8) | buf[1];   
    mcp9808_read_regs(REG_DEVICE_ID, buf, 2);
    device_id = (buf[0] << 8) | buf[1];  
    if(manuf_id != 0x0054 || device_id != 0x0400) {
        ESP_LOGE(TAG, "MCP9808 not detected (MANUF_ID=0x%04X, DEVICE_ID=0x%04X)", manuf_id, device_id);
        return ESP_FAIL;
    }
    ESP_LOGI(TAG, "MCP9808 detected (MANUF_ID=0x%04X, DEVICE_ID=0x%04X)", manuf_id, device_id);

    mcp9808_write_reg(REG_CONFIG, 0x00);
    mcp9808_write_reg(REG_RESOLUTION, 0x03); 
    ESP_LOGI(TAG, "MCP9808 initialization complete");
    return ESP_OK;
}

esp_err_t mcp9808_read_temperature(float *temp_c)
{
    esp_err_t ret;
    uint8_t data[2];

    ret = mcp9808_read_regs(REG_TEMP, data, 2);
    if (ret != ESP_OK) return ret;

    int16_t temp_raw = ((int16_t)(data[0] & 0x1F) << 8) | data[1];
    if (data[0] & 0x10) {
        temp_raw |= 0xE000; // Sign extend for negative temperatures
    }
    *temp_c = (float)temp_raw * 0.0625f;
    return ESP_OK;
}

void mcp9808_task(void *pvParam)
{
    float temperature = 0.0f;

    ESP_LOGI(TAG, "MCP9808 temperature task started");

    while (1)
    {
        if (mcp9808_read_temperature(&temperature) == ESP_OK)
        {
            if(temp_queue != NULL)
            {
                xQueueSend(temp_queue, &temperature, 0);
            }
            if(temp_queue_mqtt != NULL)
            {
                xQueueSend(temp_queue_mqtt, &temperature,0);
            }

            // char buf[16];
            // snprintf(buf, sizeof(buf), "%.2f", temperature);
            // ssd1306_draw_string(68, 48, buf);
            // ssd1306_update();
            // ESP_LOGI(TAG, "Temperature: %.2f °C", temperature);
        }
        else
        {
            ESP_LOGE(TAG, "Failed to read temperature from MCP9808");
        }
        vTaskDelay(pdMS_TO_TICKS(1000)); 
    }
}