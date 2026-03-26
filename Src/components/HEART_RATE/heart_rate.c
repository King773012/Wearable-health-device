#include "heart_rate.h"

QueueHandle_t hr_spo2_queue = NULL;
bool finger_present = false;

static const char *TAG = "HEART_RATE";
static const char *TAG1 = "SPO2";

static int16_t IR_AC_Max = 20;
static int16_t IR_AC_Min = -20;
static int16_t IR_AC_Signal_Current = 0;
static int16_t IR_AC_Signal_Previous = 0;
static int16_t IR_AC_Signal_min = 0;
static int16_t IR_AC_Signal_max = 0;
static int16_t IR_Average_Estimated = 0;
static int16_t positiveEdge = 0;
static int16_t negativeEdge = 0;
static int32_t ir_avg_reg = 0;
static int16_t cbuf[32];
static uint8_t offset = 0;

heart_rate_spo2_result_t result = {0};

static const uint16_t FIRCoeffs[12] = {
    172, 321, 579, 927, 1360, 1858,
    2390, 2916, 3391, 3768, 4012, 4096
};

static uint32_t ir_buffer[MAXIM_BUFFER_SIZE];
static uint32_t red_buffer[MAXIM_BUFFER_SIZE];
static uint8_t maxim_idx = 0;
static bool maxim_ready = false;

int16_t averageDCEstimator(int32_t *p, uint32_t x)
{
    *p += ((((int32_t)x << 15) - *p) >> 4);
    return (*p >> 15);
}

int32_t mul16(int16_t x, int16_t y)
{
    return ((int32_t)x * (int32_t)y);
}

int16_t lowPassFIRFilter(int16_t din)
{
    cbuf[offset] = din;
    int32_t z = mul16(FIRCoeffs[11], cbuf[(offset - 11) & 0x1F]);

    for (uint8_t i = 0; i < 11; i++)
        z += mul16(FIRCoeffs[i],
                   cbuf[(offset - i) & 0x1F] +
                   cbuf[(offset - 22 + i) & 0x1F]);

    offset = (offset + 1) & 0x1F;
    return (z >> 15);
}

bool heart_rate_check_for_beat(int32_t sample)
{
    bool beatDetected = false;

    IR_AC_Signal_Previous = IR_AC_Signal_Current;
    IR_Average_Estimated = averageDCEstimator(&ir_avg_reg, sample);
    IR_AC_Signal_Current = lowPassFIRFilter((int16_t)(sample - IR_Average_Estimated));

    if ((IR_AC_Signal_Previous < 0) && (IR_AC_Signal_Current >= 0))
    {
        IR_AC_Max = IR_AC_Signal_max;
        IR_AC_Min = IR_AC_Signal_min;
        positiveEdge = 1;
        negativeEdge = 0;
        IR_AC_Signal_max = 0;

        if ((IR_AC_Max - IR_AC_Min) > 20 && (IR_AC_Max - IR_AC_Min) < 1000)
            beatDetected = true;
    }

    if ((IR_AC_Signal_Previous > 0) && (IR_AC_Signal_Current <= 0))
    {
        positiveEdge = 0;
        negativeEdge = 1;
        IR_AC_Signal_min = 0;
    }

    if (positiveEdge && (IR_AC_Signal_Current > IR_AC_Signal_Previous))
        IR_AC_Signal_max = IR_AC_Signal_Current;

    if (negativeEdge && (IR_AC_Signal_Current < IR_AC_Signal_Previous))
        IR_AC_Signal_min = IR_AC_Signal_Current;

    return beatDetected;
}

void heart_rate_reset(void)
{
    IR_AC_Max = 20;
    IR_AC_Min = -20;
    IR_AC_Signal_Current = 0;
    IR_AC_Signal_Previous = 0;
    IR_AC_Signal_min = 0;
    IR_AC_Signal_max = 0;
    IR_Average_Estimated = 0;
    positiveEdge = 0;
    negativeEdge = 0;
    ir_avg_reg = 0;
    offset = 0;
    maxim_idx = 0;
    maxim_ready = false;
    memset(cbuf, 0, sizeof(cbuf));
    memset(ir_buffer, 0, sizeof(ir_buffer));
    memset(red_buffer, 0, sizeof(red_buffer));
}


void heart_rate_spo2_task(void *pvParam)
{
    max30102_sample_t sample[32];
    heart_rate_reset();

    uint32_t last_beat_time = 0;

    uint8_t bpm_buf[HR_AVG_WINDOW] = {0};
    int bpm_idx = 0;

    uint32_t finger_start_time = 0;
    uint32_t last_send_time = 0;
    bool send_enabled = false;

    ESP_LOGI(TAG, "Heart rate and spo2 task started");

    while (1)
    {
        uint8_t num_samples = max30102_read_fifo(sample, 32);
        if (num_samples == 0)
        {
            vTaskDelay(pdMS_TO_TICKS(10));
            continue;
        }

        uint32_t now_ms = esp_timer_get_time() / 1000;

        for (int i = 0; i < num_samples; i++)
        {
            ir_buffer[maxim_idx]  = sample[i].ir;
            red_buffer[maxim_idx] = sample[i].red;
            maxim_idx = (maxim_idx + 1) % MAXIM_BUFFER_SIZE;
            if (maxim_idx == 0) maxim_ready = true;

            if (sample[i].ir < FINGER_DETECT_THRESHOLD)
            {
                if (finger_present)
                {
                    finger_present = false;
                    send_enabled = false;
                    ESP_LOGI(TAG, "Finger removed");
                    heart_rate_reset();

                    maxim_idx = 0;
                    maxim_ready = false;
                    memset(ir_buffer, 0, sizeof(ir_buffer));
                    memset(red_buffer, 0, sizeof(red_buffer));

                    text_msg_t msg;
                    msg.src = TEXT_SRC_SENSOR;
                    strcpy(msg.text, "REMOVED");
                    xQueueSend(text_queue, &msg, pdMS_TO_TICKS(100));
                }
                continue;
            }

            if (!finger_present)
            {
                finger_present = true;
                ESP_LOGI(TAG, "Finger detected");
                finger_start_time = now_ms;    
                send_enabled = false;
                last_send_time = now_ms; 

                heart_rate_reset();
                maxim_idx = 0;
                maxim_ready = false;
            }

            if (heart_rate_check_for_beat(sample[i].ir))
            {
                uint32_t dt = now_ms - last_beat_time;
                last_beat_time = now_ms;

                if (dt >= MIN_DT_MS && dt <= MAX_DT_MS)
                {
                    int32_t bpm = 60000 / dt;
                    bpm_buf[bpm_idx] = bpm;
                    bpm_idx = (bpm_idx + 1) % HR_AVG_WINDOW;

                    int32_t sum = 0;
                    for (int k = 0; k < HR_AVG_WINDOW; k++) sum += bpm_buf[k];
                    result.bpm = sum / HR_AVG_WINDOW;
                    ESP_LOGI(TAG, "HR: %d BPM", result.bpm);
                }
            }
            
        }

        if (maxim_ready && finger_present)
        {
            maxim_ready = false; 

            //
            // ESP_LOGI(TAG1, "=== BUFFER FULL - Ready to calculate ===");
            // for (int j = 0; j < 10; j++)   // chỉ log 10 mẫu cuối, đủ để xem xu hướng
            // {
            //     int idx = (maxim_idx - 1 - j + MAXIM_BUFFER_SIZE) % MAXIM_BUFFER_SIZE;
            //     ESP_LOGI(TAG1, "Buffer[%d]: IR = %lu | Red = %lu", idx, ir_buffer[idx], red_buffer[idx]);
            // }
            //
            int32_t spo2, heart_rate;
            int8_t spo2_valid, hr_valid;

            maxim_heart_rate_and_oxygen_saturation(
                ir_buffer, MAXIM_BUFFER_SIZE,
                red_buffer,
                &spo2, &spo2_valid,
                &heart_rate, &hr_valid
            );
            
            //
        //     ESP_LOGI("SPO2", "RESULT: valid=%d | SpO2=%ld%% | HR_from_maxim=%ld | AC_amp=%d",
        //  spo2_valid, spo2, heart_rate, (IR_AC_Max - IR_AC_Min));
            //
            if (spo2_valid)
            {
                result.spo2 = (uint8_t)spo2;
                ESP_LOGI(TAG1, "SpO2: %ld%%", result.spo2);
            }
            else
            {
                //ESP_LOGW(TAG1, "SpO2: INVALID");
            }
            xQueueOverwrite(hr_spo2_queue, &result);
        }

        if (finger_present)
        {
            if (!send_enabled && (now_ms - finger_start_time >= 15000))
            {
                send_enabled = true;
                last_send_time = now_ms;
            }
            if (send_enabled && (now_ms - last_send_time >= 2000))
            {
                last_send_time = now_ms;
                xQueueOverwrite(hr_spo2_queue_mqtt,&result);

            }
        }
        vTaskDelay(pdMS_TO_TICKS(100));
    }
}

