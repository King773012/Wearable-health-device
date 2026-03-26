
#include "wifi_esp_mqtt.h"

static const char *TAG = "MQTT_CLIENT";

QueueHandle_t text_queue_mqtt = NULL;
QueueHandle_t text_queue = NULL;
QueueHandle_t hr_spo2_queue_mqtt = NULL;
QueueHandle_t temp_queue_mqtt = NULL;

static esp_mqtt_client_handle_t mqtt_client = NULL;

static void wifi_init(void)
{
    ESP_ERROR_CHECK(nvs_flash_init());
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_sta();

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));

    wifi_config_t wifi_config = {0};
    strcpy((char *)wifi_config.sta.ssid, WIFI_SSID);
    strcpy((char *)wifi_config.sta.password, WIFI_PASS);

    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wifi_config));
    ESP_ERROR_CHECK(esp_wifi_start());
    ESP_ERROR_CHECK(esp_wifi_connect());

    ESP_LOGI(TAG, "Connecting to WiFi: %s...", WIFI_SSID);
    vTaskDelay(pdMS_TO_TICKS(10000));
}

static void sntp_init_time(void)
{
    sntp_setoperatingmode(SNTP_OPMODE_POLL);
    sntp_setservername(0, "pool.ntp.org");
    sntp_init();

    time_t now = 0;
    struct tm timeinfo = {0};
    while (timeinfo.tm_year < (2024 - 1900)) {
        time(&now);
        localtime_r(&now, &timeinfo);
        vTaskDelay(pdMS_TO_TICKS(500));
    }

    setenv("TZ", "ICT-7", 1);
    tzset();

    time(&now);
    localtime_r(&now, &timeinfo);
    ESP_LOGI(TAG, "Time synced: %s", asctime(&timeinfo));
}

void wifi_sntp_init(void)
{
    wifi_init();
    sntp_init_time();
}

static void mqtt_event_handler(void *handler_args,
                               esp_event_base_t base,
                               int32_t event_id,
                               void *event_data)
{
    esp_mqtt_event_handle_t event = event_data;
    text_msg_t msg;
    switch (event_id) {

    case MQTT_EVENT_CONNECTED:
        ESP_LOGI(TAG, "MQTT CONNECTED");
        msg.src = TEXT_SRC_MQTT;
        strcpy(msg.text, "CONNECTED");
        xQueueSend(text_queue, &msg, pdMS_TO_TICKS(100));
        break;

    case MQTT_EVENT_DISCONNECTED:
        ESP_LOGI(TAG, "MQTT DISCONNECTED");
        msg.src = TEXT_SRC_MQTT;
        strcpy(msg.text, "DISCONNECTED");
        xQueueSend(text_queue, &msg, pdMS_TO_TICKS(100));
        break;

    default:
        break;
    }
}

void mqtt_start(void)
{
    esp_mqtt_client_config_t mqtt_cfg = {
        .broker = {
            .address = {
                .uri = MQTT_BROKER_URI,
            },
        },
        .credentials = {
            .username = MQTT_USERNAME,
            .authentication = {
                .password = MQTT_PASSWORD
            },
        },
    };

    mqtt_client = esp_mqtt_client_init(&mqtt_cfg);

    esp_mqtt_client_register_event(
        mqtt_client,
        ESP_EVENT_ANY_ID,
        mqtt_event_handler,
        NULL
    );

    esp_mqtt_client_start(mqtt_client);
    ESP_LOGI(TAG, "MQTT STARTED");
}

esp_err_t mqtt_send_sensor_data(int heart, float temp, int spo2)
{
    if (mqtt_client == NULL)
        return ESP_FAIL;

    char json[200];
    snprintf(json, sizeof(json),
             "{\"heart_rate\":%d, \"temperature\":%.2f, \"spo2\":%d}",
             heart, temp, spo2);

    int msg_id = esp_mqtt_client_publish(
        mqtt_client,
        MQTT_TOPIC_SENSOR,
        json,
        0,
        1,
        0
    );

    if (msg_id >= 0) {
        ESP_LOGI(TAG, "MQTT SENT: %s", json);
        return ESP_OK;
    } else {
        ESP_LOGE(TAG, "MQTT SEND FAILED");
        return ESP_FAIL;
    }
}

esp_err_t mqtt_send_fall_event(const char *severity)
{
    if (mqtt_client == NULL)
        return ESP_FAIL;

    char json[200];
    snprintf(json, sizeof(json),
             "{\"fall_detected\":true, \"severity\":\"%s\"}",
             severity);

    int msg_id = esp_mqtt_client_publish(
        mqtt_client,
        MQTT_TOPIC_FALL,
        json,
        0,
        1,
        0
    );

    if (msg_id >= 0) {
        ESP_LOGI(TAG, "MQTT FALL SENT: %s", json);
        return ESP_OK;
    } else {
        ESP_LOGE(TAG, "MQTT FALL FAILED");
        return ESP_FAIL;
    }
}
