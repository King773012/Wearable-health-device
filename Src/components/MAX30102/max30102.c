#include "max30102.h"

static const char *TAG = "MAX30102";
QueueHandle_t temp_queue = NULL;

static esp_err_t max30102_write_reg(uint8_t reg, uint8_t val)
{
    uint8_t data[2] = {reg, val};
    return i2c_master_transmit(max30102_handle, data, 2, -1);
}

static esp_err_t max30102_read_reg(uint8_t reg, uint8_t *val)
{
    return i2c_master_transmit_receive(max30102_handle, &reg, 1, val, 1, -1);
}

static esp_err_t max30102_read_multi(uint8_t reg, uint8_t *buf, size_t len)
{
    return i2c_master_transmit_receive(max30102_handle, &reg, 1, buf, len, -1);
}

esp_err_t max30102_init(void)
{
    uint8_t part_id = 0;
    max30102_read_reg(REG_PART_ID, &part_id);
    if (part_id != EXPECTED_PARTID) {
        ESP_LOGE(TAG, "Unexpected PART ID: 0x%02X", part_id);
        return ESP_FAIL;
    }
    ESP_LOGI(TAG, "MAX30102 detected with PART ID: 0x%02X", part_id);
    max30102_write_reg(REG_MODE_CONFIG, 0x40);
    vTaskDelay(pdMS_TO_TICKS(500));

     // Enable interrupt: FIFO almost full + new data ready
    max30102_write_reg(REG_INTR_ENABLE_1, 0xC0);  // A_FULL_EN=1, PPG_RDY_EN=1   0xC0
    max30102_write_reg(REG_INTR_ENABLE_2, 0x00);

    // FIFO config: sample average = 4, no rollover, A_FULL=15 --> 0b011.0.1111
    max30102_write_reg(REG_FIFO_CONFIG, 0x0F);// 0x4F

    // Mode config: SpO2 mode (RED + IR)
    max30102_write_reg(REG_MODE_CONFIG, 0x03);

    // SPO2 config: ADC range=4096nA, sample rate=100Hz, pulse width=411us, ADC 18 bits
    max30102_write_reg(REG_SPO2_CONFIG, 0x27); //2B

    // LED pulse amplitude (can tuning to optimize), 0x24=36d->36*0.2mA=7.2mA
    max30102_write_reg(REG_LED1_PA, 0x37); // IR LED    0x10    16
    max30102_write_reg(REG_LED2_PA, 0x37); // RED LED   0x10    16

    // Max30102 only uses SLOT_2 and SLOT_1 for multi-LED mode ->Turn on Red and IR LED
    max30102_write_reg(REG_MULTI_LED_CTRL1, 0x21);//on SLOT_1:RED, SLOT_2:IR
    max30102_write_reg(REG_MULTI_LED_CTRL2, 0x00);//off SLOT_3, SLOT_4

    ESP_LOGI(TAG, "MAX30102 initialization complete");
    return ESP_OK;
}


esp_err_t max30102_read_temperature(float *temp_c)
{
    esp_err_t ret;
    uint8_t t_int = 0, t_frac = 0;

    ret = max30102_write_reg(REG_TEMP_CONFIG, 0x01);
    if (ret != ESP_OK) return ret;
    vTaskDelay(pdMS_TO_TICKS(30));

    ret = max30102_read_reg(REG_TEMP_INTEGER, &t_int);
    if (ret != ESP_OK) return ret;

    ret = max30102_read_reg(REG_TEMP_FRACTION, &t_frac);
    if (ret != ESP_OK) return ret;

    float fractional = (float)t_frac * 0.0625f;

    *temp_c = (float)t_int + fractional;
    return ESP_OK;
}




esp_err_t max30102_read_sample(max30102_sample_t *sample)
{
    uint8_t data[6]; //6 bytes for one sample (3 bytes for IR, 3 bytes for RED)
    esp_err_t ret = max30102_read_multi(REG_FIFO_DATA, data, 6);
    if (ret != ESP_OK) return ret;

    sample->ir  = ((uint32_t)data[0] << 16) | ((uint32_t)data[1] << 8) | data[2];
    sample->ir &= 0x3FFFF; // Mask to 18 bits

    sample->red = ((uint32_t)data[3] << 16) | ((uint32_t)data[4] << 8) | data[5];
    sample->red &= 0x3FFFF;

    return ESP_OK;
}
int max30102_read_fifo(max30102_sample_t *buf, int max_samples)
{
    uint8_t wr_ptr, rd_ptr;
    i2c_master_transmit_receive(max30102_handle, (uint8_t[]){REG_FIFO_WR_PTR}, 1, &wr_ptr, 1, -1);
    i2c_master_transmit_receive(max30102_handle, (uint8_t[]){REG_FIFO_RD_PTR}, 1, &rd_ptr, 1, -1);

    uint8_t num_samples = (wr_ptr - rd_ptr) & 0x1F; // modulo 32
    if (num_samples > max_samples) num_samples = max_samples;

    for (int i = 0; i < num_samples; i++) {
        max30102_read_sample(&buf[i]);
    }
    return num_samples;
}

void max_temp_task(void *pvParam)
{
    float temperature = 0.0f;
    while (1)
    {
        if (max30102_read_temperature(&temperature) == ESP_OK)
        {
            if(temp_queue != NULL)
            {
                xQueueOverwrite(temp_queue, &temperature);
            }
            if(temp_queue_mqtt != NULL)
            {
                xQueueOverwrite(temp_queue_mqtt, &temperature);
            }
            ESP_LOGI(TAG, "MAX30102 Temperature: %.2f C", temperature);
        }
        else
        {
            ESP_LOGE(TAG, "Failed to read temperature from MAX30102");
        }
        vTaskDelay(pdMS_TO_TICKS(2000));
    }
}
