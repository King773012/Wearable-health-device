    #include <stdio.h>
    #include <math.h>
    #include <assert.h>
    #include "freertos/FreeRTOS.h"
    #include "freertos/task.h"
    #include "driver/i2c_master.h"
    #include "esp_log.h"
    #include "esp_timer.h"
    #include "max30102.h"
    #include "heart_rate.h"
    #include "mpu6050.h"
    #include "fall_move_detection.h"
    #include "SSD1306.h"
    #include "wifi_esp_mqtt.h"
    #include "mcp9808.h"

    #define I2C_MASTER_SCL_IO   9
    #define I2C_MASTER_SDA_IO   8
    #define I2C_MASTER_NUM      I2C_NUM_0
    #define I2C_MASTER_FREQ_HZ  100000


    static i2c_master_bus_handle_t i2c_bus_handle = NULL;

    mpu6050_handle_t mpu6050_handle = NULL;
    i2c_master_dev_handle_t max30102_handle = NULL;
    i2c_master_dev_handle_t ssd1306_handle = NULL;
    i2c_master_dev_handle_t mcp9808_handle = NULL;
    #define TAG "I2C"

    static void I2C_Config(void) 
    {
        i2c_master_bus_config_t bus_config = {
            .clk_source = I2C_CLK_SRC_DEFAULT,
            .i2c_port = I2C_MASTER_NUM,
            .scl_io_num = I2C_MASTER_SCL_IO,
            .sda_io_num = I2C_MASTER_SDA_IO,
            .glitch_ignore_cnt = 7,
            .flags.enable_internal_pullup = true,
        };

        ESP_ERROR_CHECK(i2c_new_master_bus(&bus_config, &i2c_bus_handle));
        ESP_LOGI(TAG, "I2C bus initialized");

        i2c_device_config_t max_cfg = {
            .dev_addr_length = I2C_ADDR_BIT_LEN_7,
            .device_address = MAX30102_ADDR,
            .scl_speed_hz = I2C_MASTER_FREQ_HZ,
        };
        ESP_ERROR_CHECK(i2c_master_bus_add_device(i2c_bus_handle, &max_cfg, &max30102_handle));
        
        i2c_device_config_t ssd_cfg = {
            .dev_addr_length = I2C_ADDR_BIT_LEN_7,
            .device_address = SSD1306_ADDR,
            .scl_speed_hz = I2C_MASTER_FREQ_HZ,
        };
        ESP_ERROR_CHECK(i2c_master_bus_add_device(i2c_bus_handle, &ssd_cfg, &ssd1306_handle));
        i2c_device_config_t mcp_cfg = {
            .dev_addr_length = I2C_ADDR_BIT_LEN_7,
            .device_address = MCP9808_ADDR,
            .scl_speed_hz = I2C_MASTER_FREQ_HZ,
        };
        ESP_ERROR_CHECK(i2c_master_bus_add_device(i2c_bus_handle, &mcp_cfg, &mcp9808_handle));
        
        mpu6050_config_t mpu_cfg = I2C_MPU6050_CONFIG_DEFAULT;
       ESP_ERROR_CHECK(mpu6050_init(i2c_bus_handle, &mpu_cfg, &mpu6050_handle));
    }

    void mqtt_task(void *pvParameters)
    {
        wifi_sntp_init();
        mqtt_start();
        heart_rate_spo2_result_t hr_spo2;
        text_msg_t msg;
        float temperature = 0.0f;

        for (;;)
        {

            while (xQueueReceive(text_queue_mqtt, &msg, 0) == pdTRUE)
            {
                if((msg.src==TEXT_SRC_FALL)&&(strcmp(msg.text, "FALL")==0))
                {
                    mqtt_send_fall_event("fall");          
                }
            }

            if ((xQueueReceive(hr_spo2_queue_mqtt, &hr_spo2, 0) == pdTRUE) && (xQueueReceive(temp_queue_mqtt, &temperature, 0) == pdTRUE))
            {
                mqtt_send_sensor_data(hr_spo2.bpm, temperature, hr_spo2.spo2);
            }

            vTaskDelay(pdMS_TO_TICKS(200));
        }
    }


    void app_main(void)
    {
        text_queue = xQueueCreate(5, sizeof( text_msg_t));
        hr_spo2_queue = xQueueCreate(1, sizeof(heart_rate_spo2_result_t));
        temp_queue = xQueueCreate(1, sizeof(float));

        text_queue_mqtt = xQueueCreate(5, sizeof( text_msg_t));
        hr_spo2_queue_mqtt = xQueueCreate(1, sizeof(heart_rate_spo2_result_t));
        temp_queue_mqtt = xQueueCreate(1, sizeof(float));
        I2C_Config();
        max30102_init();
        //mcp9808_init();
        ssd1306_init();
        //xTaskCreate(mcp9808_task, "mcp9808_task", 4096, NULL, 4, NULL);
        xTaskCreate(heart_rate_spo2_task, "heart_rate_spo2_task", 8192, NULL, 5, NULL);
        xTaskCreate(fall_detected_result_task, "fall_detected_result_task", 4096, NULL, 5, NULL);
        xTaskCreate(max_temp_task, "max_temp_task", 4096, NULL, 4, NULL);
        xTaskCreate(ssd1306_task, "ssd1306_task", 6144, NULL, 4, NULL);
        xTaskCreate(mqtt_task, "mqtt_task", 6144, NULL,3, NULL);
    }

