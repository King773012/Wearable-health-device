#include "SSD1306.h"

const uint8_t heart_icon[8] = {
    0x00,  // ........
    0x66,  // .##..##.
    0xFF,  // ########
    0xFF,  // ########
    0xFF,  // ########
    0x7E,  // .######.
    0x3C,  // ..####..
    0x18   // ...##...
};

typedef enum {
    SCREEN_CONNECTING,
    SCREEN_CONNECTED,
    SCREEN_FALL,
    SCREEN_REMOVE,
    SCREEN_DATA,
    SCREEN_TIME
} screen_state_t;

uint32_t screen_hold_until = 0;

static screen_state_t c_state = SCREEN_CONNECTING;
uint8_t ssd1306_buffer[SSD1306_BUFFER_SIZE];

static void ssd1306_write_cmd(uint8_t cmd)
{
    uint8_t data[2] = {0x00, cmd};
    i2c_master_transmit(ssd1306_handle, data, 2, -1);
}

static uint8_t i2c_tx_buf[SSD1306_WIDTH + 1];

static void ssd1306_write_data(uint8_t *data, size_t len)
{
    i2c_tx_buf[0] = 0x40;
    memcpy(&i2c_tx_buf[1], data, len);
    i2c_master_transmit(ssd1306_handle, i2c_tx_buf, len + 1, -1);
}

void ssd1306_clear()
{
    memset(ssd1306_buffer, 0x00, sizeof(ssd1306_buffer));
}

void ssd1306_update()
{
    for (int page = 0; page < 8; page++) {
        ssd1306_write_cmd(0xB0 + page); // set page
        ssd1306_write_cmd(0x00);        // low column
        ssd1306_write_cmd(0x10);        // high column
        ssd1306_write_data(&ssd1306_buffer[page * SSD1306_WIDTH], SSD1306_WIDTH);
    }
}

void ssd1306_draw_pixel(int x, int y, int color)
{
    if (x < 0 || x >= SSD1306_WIDTH || y < 0 || y >= SSD1306_HEIGHT)
        return;

    uint16_t index = x + (y / 8) * SSD1306_WIDTH;
    uint8_t bit = 1 << (y % 8);

    if (color)
        ssd1306_buffer[index] |= bit;
    else
        ssd1306_buffer[index] &= ~bit;
}

extern const uint8_t font8x8[][8];

void ssd1306_draw_char(int x, int y, char c)
{

    for (int i = 0; i < 8; i++) {
        uint8_t line = font8x8[(uint8_t)c][i];
        for (int j = 0; j < 8; j++) {
            if (line & (1 << j))
                ssd1306_draw_pixel(x + i, y + j, 1);
            else
                ssd1306_draw_pixel(x + i, y + j, 0);
        }
    }
}

void ssd1306_draw_string(int x, int y, const char *str)
{
    while (*str) {
        ssd1306_draw_char(x, y, *str);
        x += 8; 
        if (x + 8 > SSD1306_WIDTH) {
            x = 0;
            y += 8;
            if (y + 8 > SSD1306_HEIGHT)
                break;
        }
        str++;
    }
}

void ssd1306_draw_numeric(int x, int y, int num)
{
    char buffer[12]; 
    snprintf(buffer, sizeof(buffer), "%d", num);
    ssd1306_draw_string(x, y, buffer);
}

void ssd1306_draw_icon(int x, int y, const uint8_t *icon)
{
    for (int i = 0; i < 8; i++) {
        uint8_t line = icon[i];
        for (int j = 0; j < 8; j++) {
            if (line & (1 << j))
                ssd1306_draw_pixel(x + j, y + i, 1);
            else
                ssd1306_draw_pixel(x + j, y + i, 0);
        }
    }
}

void ssd1306_init()
{
    vTaskDelay(pdMS_TO_TICKS(100));

    ssd1306_write_cmd(0xAE);
    ssd1306_write_cmd(0x20); ssd1306_write_cmd(0x00);
    ssd1306_write_cmd(0x40);

    ssd1306_write_cmd(0xB0);
    ssd1306_write_cmd(0xC8);
    ssd1306_write_cmd(0x00);
    ssd1306_write_cmd(0x10);

    ssd1306_write_cmd(0x81); ssd1306_write_cmd(0x7F);
    ssd1306_write_cmd(0xA1);
    ssd1306_write_cmd(0xA6);
    ssd1306_write_cmd(0xA8); ssd1306_write_cmd(0x3F);
    ssd1306_write_cmd(0xD3); ssd1306_write_cmd(0x00);
    ssd1306_write_cmd(0xD5); ssd1306_write_cmd(0x80);
    ssd1306_write_cmd(0xD9); ssd1306_write_cmd(0xF1);
    ssd1306_write_cmd(0xDA); ssd1306_write_cmd(0x12);
    ssd1306_write_cmd(0xDB); ssd1306_write_cmd(0x40);
    ssd1306_write_cmd(0x8D); ssd1306_write_cmd(0x14);
    ssd1306_write_cmd(0xAF);

    ssd1306_clear();
    ssd1306_update();
}

void show_full_text(uint8_t x, uint8_t y, const char *text)
{
    ssd1306_clear();
    ssd1306_draw_string(x, y, text);
    ssd1306_update();
}

void data_layout(void)
{
    ssd1306_clear();
    ssd1306_draw_string(25, 16, "HR");  
    ssd1306_draw_icon(46, 16, heart_icon);
    ssd1306_draw_string(56, 16, ":"); 
    ssd1306_draw_string(93, 16, "bpm"); 

    ssd1306_draw_string(66, 16, "--");

    ssd1306_draw_string(25, 32, "SPO2:");   
    ssd1306_draw_string(90, 32, "%");

    ssd1306_draw_string(66, 32, "--");

    ssd1306_draw_string(25, 48, "TEMP:");   
    ssd1306_draw_char(108, 48, 0xF8);
    ssd1306_draw_char(112, 48, 'C');
    ssd1306_draw_string(66, 48, "--");

    ssd1306_update();
}

void show_time(void)
{
    time_t now = 0;
    struct tm timeinfo = {0};
    
    time(&now);
    localtime_r(&now, &timeinfo);

    const char *weekdays[] = {
        "Sun","Mon", "Tue", "Wed", "Thu", "Fri", "Sat"
    };


    char date_buf[16];
    snprintf(date_buf, sizeof(date_buf), "/%02d/%02d", 
             timeinfo.tm_mday, timeinfo.tm_mon + 1);

    char time_buf[9];
    snprintf(time_buf, sizeof(time_buf), "%02d:%02d:%02d", 
             timeinfo.tm_hour, timeinfo.tm_min, timeinfo.tm_sec);


    ssd1306_clear();

    ssd1306_draw_string(32, 48, weekdays[timeinfo.tm_wday]);
    ssd1306_draw_string(59, 48, date_buf); 

    ssd1306_draw_string(36, 32, time_buf);                   

    ssd1306_update();
}

void update_data_values(void)
{
    heart_rate_spo2_result_t hr_spo2;
    float temp;
    bool update = false;
    if(xQueueReceive(hr_spo2_queue, &hr_spo2, 0)==pdTRUE)
    {
        char buf1[16];
        char buf2[16];
        if(hr_spo2.bpm < 100)
        {
            snprintf(buf1, sizeof(buf1), "%d ", hr_spo2.bpm);
        }
        else
        {
            snprintf(buf1, sizeof(buf1), "%d", hr_spo2.bpm);
        }
        ssd1306_draw_string(66, 16, buf1);

        if(hr_spo2.spo2<100)
        {
            snprintf(buf2, sizeof(buf2), "%d ", hr_spo2.spo2);
        }
        else
        {
            snprintf(buf2, sizeof(buf2), "%d", hr_spo2.spo2);
        }
        ssd1306_draw_string(66, 32, buf2);
        update = true;
        
    }
    if(xQueueReceive(temp_queue, &temp, 0)==pdTRUE)
    {
        int t = (int)(temp * 100);
        char buf3[16];
        snprintf(buf3, sizeof(buf3), "%d.%02d", t / 100, t % 100);
        ssd1306_draw_string(66, 48, buf3);
        update = true;
    }
    if(update==true)
    {
        ssd1306_update();
    }
}

void handle_text_msg(text_msg_t *msg)
{
    uint32_t now = esp_timer_get_time() / 1000;

    if (msg->src == TEXT_SRC_MQTT)
    {
        if (strcmp(msg->text, "DISCONNECTED") == 0)
        {
            c_state = SCREEN_CONNECTING;
            show_full_text(20, 32, "Connecting...");
            screen_hold_until = 0;
        }
        else if (strcmp(msg->text, "CONNECTED") == 0)
        {
            c_state = SCREEN_CONNECTED;
            show_full_text(25, 32, "Connected!");
            screen_hold_until = now + 2500;
        }
    }

    else if (msg->src == TEXT_SRC_FALL && strcmp(msg->text, "FALL") == 0)
    {
        c_state = SCREEN_FALL;
        show_full_text(5, 32, "FALL DETECTED !");
        screen_hold_until = now + 7000;
    }

    else if (msg->src == TEXT_SRC_SENSOR && strcmp(msg->text, "REMOVED") == 0)
    {
        c_state = SCREEN_TIME;
    }

    else if (msg->src == TEXT_SRC_MOTION)
    {
        if (strcmp(msg->text, "STILL") == 0) 
        {
            if (c_state == SCREEN_TIME)
            {
                c_state = SCREEN_DATA;
                data_layout();
                screen_hold_until = 0;
                ESP_LOGI("OLED", "Still detected (4s) -> HEALTH DATA");
            }
        }
        else if (strcmp(msg->text, "SHOW_TIME") == 0 )
        {
            if (c_state == SCREEN_DATA)
            {
                c_state = SCREEN_TIME;
                show_time();
                screen_hold_until = 0;
                ESP_LOGI("OLED", "Movement detected -> TIME display");
            }
        }
    }

    if (screen_hold_until != 0 && now >= screen_hold_until)
    {
        if (c_state == SCREEN_CONNECTED || c_state == SCREEN_FALL)
        {
            c_state = SCREEN_TIME;
            screen_hold_until = 0;
        }
    }
}

void ssd1306_task(void *pvparams)
{
    ssd1306_clear();
    ssd1306_draw_string(20, 32, "Connecting...");
    ssd1306_update();  
    text_msg_t msg;
    for (;;)
    {
        if (xQueueReceive(text_queue, &msg, pdMS_TO_TICKS(50)) == pdTRUE)
        {
            handle_text_msg(&msg);
        }
        uint32_t now = esp_timer_get_time() / 1000;

        if (screen_hold_until != 0 && now >= screen_hold_until)
        {
            if (c_state == SCREEN_CONNECTED || c_state == SCREEN_FALL)
            {
                c_state = SCREEN_TIME;
                screen_hold_until = 0;
            }
        }
        if (c_state == SCREEN_DATA)
        {
            update_data_values();  
        }
        else if (c_state == SCREEN_TIME)
        {
            show_time();        
        }

        vTaskDelay(pdMS_TO_TICKS(100)); 
    }
}
























// void handle_text_msg(text_msg_t *msg)
// {
//     uint32_t now = esp_timer_get_time() / 1000;

//     if((msg->src==TEXT_SRC_MQTT)&&(strcmp(msg->text, "DISCONNECTED")==0))
//     {
//         c_state = SCREEN_CONNECTING;
//         show_full_text(20, 32, "Connecting...");
//         screen_hold_until = 0;   
//     }
//     else if ((msg->src==TEXT_SRC_MQTT)&&(strcmp(msg->text, "CONNECTED")==0))
//     {
//         c_state = SCREEN_CONNECTED;
//         show_full_text(25, 32, "Connected!");
//         screen_hold_until = now + 2500;
//     }
//     else if((msg->src==TEXT_SRC_FALL)&&(strcmp(msg->text, "FALL")==0))
//     {
//         c_state = SCREEN_FALL;
//         show_full_text(5, 32, "FALL DETECTED !");
//         screen_hold_until = now + 7000;
//     }
//     else if((msg->src==TEXT_SRC_SENSOR)&&(strcmp(msg->text, "REMOVED")==0))
//     {
//         c_state = SCREEN_DATA;
//         data_layout();
//     }
//     // else if((msg->src==TEXT_SRC_MOTION)&&(strcmp(msg->text, "STILL")==0))  // Added handling for STILL (no movement)
//     // {
//     //     if (c_state != SCREEN_TIME) {
//     //         c_state = SCREEN_TIME;
//     //         show_time();
//     //         screen_hold_until = 0;
//     //     }
//     // }
//     // else if((msg->src==TEXT_SRC_MOTION)&&(strcmp(msg->text, "MOVING")==0))  // Added handling for MOVING (movement detected)
//     // {
//     //     if (c_state == SCREEN_TIME) {
//     //         screen_hold_until = now + 3000;  // Delay 3 seconds before switching back to data
//     //     }
//     // }
//     else if (msg->src == TEXT_SRC_MOTION)
//     {
//         if (strcmp(msg->text, "STILL") == 0)  // Đứng yên 10 giây → chuyển sang sức khỏe (đo chính xác)
//         {
//             if (c_state != SCREEN_DATA)
//             {
//                 c_state = SCREEN_DATA;
//                 data_layout();
//                 screen_hold_until = 0;
//                 ESP_LOGI("OLED", "Still detected → switch to HEALTH DATA");
//             }
//         }
//         else if (strcmp(msg->text, "SHOW_TIME") == 0)  // Có chuyển động → chuyển về hiển thị giờ
//         {
//             if (c_state == SCREEN_DATA)
//             {
//                 // Chuyển về giờ ngay lập tức (hoặc delay nhẹ nếu muốn)
//                 // Nếu muốn delay 3 giây trước khi hiện giờ, uncomment dòng dưới
//                 // screen_hold_until = now + 3000;

//                 c_state = SCREEN_TIME;
//                 show_time();
//                 screen_hold_until = 0;  // Chuyển ngay
//                 ESP_LOGI("OLED", "Movement detected → switch to TIME");
//             }
//         }
//         // Nếu bạn dùng message "SHOW_DATA" hoặc "SHOW_TIME" từ task MPU, có thể xử lý thêm ở đây
//     }

//     // Xử lý chuyển trạng thái tự động sau hold time (giữ nguyên)
//     if (screen_hold_until != 0 && now >= screen_hold_until)
//     {
//         if (c_state == SCREEN_CONNECTED || c_state == SCREEN_FALL)
//         {
//             c_state = SCREEN_DATA;
//             data_layout();
//             screen_hold_until = 0;
//         }
//         else if (c_state == SCREEN_TIME)  // Nếu muốn tự động quay lại data sau một thời gian (tùy chọn)
//         {
//             // c_state = SCREEN_DATA;
//             // data_layout();
//             // screen_hold_until = 0;
//         }
//     }
// }

// void ssd1306_task(void *pvparams)
// {
//     ssd1306_clear();
//     ssd1306_draw_string(20, 32, "Connecting...");
//     ssd1306_update();  
//     text_msg_t msg;
//     for(;;)
//     {
//         if(xQueueReceive(text_queue, &msg, pdMS_TO_TICKS(50))== pdTRUE)
//         {
//             handle_text_msg(&msg);
//         }
//         uint32_t now = esp_timer_get_time()/1000;
//         if(((c_state == SCREEN_CONNECTED)||(c_state == SCREEN_FALL)) && screen_hold_until!=0 && now >= screen_hold_until)
//         {
//             c_state = SCREEN_DATA;
//             screen_hold_until = 0;
//             data_layout();
//         }
//         else if (c_state == SCREEN_TIME && screen_hold_until != 0 && now >= screen_hold_until)  // Added: Switch back after movement delay
//         {
//             c_state = SCREEN_DATA;
//             screen_hold_until = 0;
//             data_layout();
//         }
//         if(c_state == SCREEN_DATA)
//         {
//             update_data_values();
//         }
//         else if (c_state == SCREEN_TIME)  // Added: Continuously update time
//         {
//             show_time();
//         }
//         vTaskDelay(pdMS_TO_TICKS(100));
//     }
// }
