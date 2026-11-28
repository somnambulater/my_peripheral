#include <string.h>

#include "driver/uart.h"
#include <stdbool.h> //Framebuffer
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_check.h"
#include "esp_err.h"
#include "esp_log.h"
#include "driver/i2c_master.h"
#include "sdkconfig.h"

#define I2C_SDA_GPIO GPIO_NUM_21
#define I2C_SCL_GPIO GPIO_NUM_22
#define I2C_PORT I2C_NUM_0

#define OLED_ADDRESS 0x3C
#define OLED_WIDTH 128
#define OLED_HEIGHT 64
#define OLED_PAGE_COUNT (OLED_HEIGHT / 8)

static const char *TAG = "OLED";

static i2c_master_dev_handle_t oled_handle;

static esp_err_t oled_write(const uint8_t *data, size_t length)
{
    return i2c_master_transmit(oled_handle, data, length, 1000);
}

static esp_err_t ssd1306_command(uint8_t command)
{
    uint8_t packet[2] = {0x00, command};
    return oled_write(packet, sizeof(packet));
}

static esp_err_t ssd1306_command_with_arg(uint8_t command, uint8_t argument)
{
    uint8_t packet[3] = {0x00, command, argument};
    return oled_write(packet, sizeof(packet));
}

static esp_err_t ssd1306_set_cursor(uint8_t page, uint8_t column)
{
    uint8_t packet[5] = {
        0x00,
        (uint8_t)(0xB0 | page),
        0x21,
        column,
        0x7F};

    return oled_write(packet, sizeof(packet));
}

static esp_err_t ssd1306_init(void)
{
    ESP_RETURN_ON_ERROR(ssd1306_command(0xAE), TAG, "display off failed");
    ESP_RETURN_ON_ERROR(ssd1306_command_with_arg(0x20, 0x02), TAG, "address mode failed");
    ESP_RETURN_ON_ERROR(ssd1306_command(0x40), TAG, "start line failed");
    ESP_RETURN_ON_ERROR(ssd1306_command_with_arg(0x81, 0xCF), TAG, "contrast failed");
    ESP_RETURN_ON_ERROR(ssd1306_command(0xA1), TAG, "segment remap failed");
    ESP_RETURN_ON_ERROR(ssd1306_command_with_arg(0xA8, 0x3F), TAG, "multiplex failed");
    ESP_RETURN_ON_ERROR(ssd1306_command(0xC8), TAG, "COM scan direction failed");
    ESP_RETURN_ON_ERROR(ssd1306_command_with_arg(0xD3, 0x00), TAG, "display offset failed");
    ESP_RETURN_ON_ERROR(ssd1306_command_with_arg(0xD5, 0x80), TAG, "clock failed");
    ESP_RETURN_ON_ERROR(ssd1306_command_with_arg(0xD9, 0xF1), TAG, "precharge failed");
    ESP_RETURN_ON_ERROR(ssd1306_command_with_arg(0xDA, 0x12), TAG, "COM pins failed");
    ESP_RETURN_ON_ERROR(ssd1306_command_with_arg(0xDB, 0x40), TAG, "VCOMH failed");
    ESP_RETURN_ON_ERROR(ssd1306_command_with_arg(0x8D, 0x14), TAG, "charge pump failed");
    ESP_RETURN_ON_ERROR(ssd1306_command(0xAF), TAG, "display on failed");

    return ESP_OK;
}
//--------------------------------------------------------
static uint8_t framebuffer[OLED_WIDTH * OLED_PAGE_COUNT];

static void buffer_clear(uint8_t value)
{
    memset(framebuffer, value, sizeof(framebuffer));
}
//转化点到真正的页/位---刷新framebuffer
static void draw_pixel(uint8_t x, uint8_t y, bool enabled)
{
    if (x >= OLED_WIDTH || y >= OLED_HEIGHT)
    {
        return;
    }

    size_t index = (y / 8) * OLED_WIDTH + x;
    uint8_t mask = (uint8_t)(1U << (y % 8));

    if (enabled)
    {
        framebuffer[index] |= mask;
    }
    else
    {
        framebuffer[index] &= (uint8_t)~mask;
    }
}
// 坐标逻辑绘制的所有点
static void draw_rectangle(uint8_t x,
                           uint8_t y,
                           uint8_t width,
                           uint8_t height,
                           bool enabled)
{
    for (uint8_t dy = 0; dy < height; dy++)
    {
        for (uint8_t dx = 0; dx < width; dx++)
        {
            draw_pixel(x + dx, y + dy, enabled);
        }
    }
}
//渲染宽度
#define FONT_WIDTH 5
#define FONT_HEIGHT 7
#define FONT_SPACING 1

typedef struct
{
    char character;
    uint8_t bitmap[FONT_WIDTH];
} glyph_t;
//点阵数组
static const glyph_t font_5x7[] = {
    {' ', {0x00, 0x00, 0x00, 0x00, 0x00}},
    {'?', {0x02, 0x01, 0x51, 0x09, 0x06}},

    {'0', {0x3E, 0x51, 0x49, 0x45, 0x3E}},
    {'1', {0x00, 0x42, 0x7F, 0x40, 0x00}},
    {'2', {0x42, 0x61, 0x51, 0x49, 0x46}},
    {'3', {0x21, 0x41, 0x45, 0x4B, 0x31}},
    {'4', {0x18, 0x14, 0x12, 0x7F, 0x10}},
    {'5', {0x27, 0x45, 0x45, 0x45, 0x39}},
    {'6', {0x3C, 0x4A, 0x49, 0x49, 0x30}},
    {'7', {0x01, 0x71, 0x09, 0x05, 0x03}},
    {'8', {0x36, 0x49, 0x49, 0x49, 0x36}},
    {'9', {0x06, 0x49, 0x49, 0x29, 0x1E}},

    {'A', {0x7E, 0x11, 0x11, 0x11, 0x7E}},
    {'B', {0x7F, 0x49, 0x49, 0x49, 0x36}},
    {'C', {0x3E, 0x41, 0x41, 0x41, 0x22}},
    {'D', {0x7F, 0x41, 0x41, 0x22, 0x1C}},
    {'E', {0x7F, 0x49, 0x49, 0x49, 0x41}},
    {'F', {0x7F, 0x09, 0x09, 0x09, 0x01}},
    {'G', {0x3E, 0x41, 0x49, 0x49, 0x7A}},
    {'H', {0x7F, 0x08, 0x08, 0x08, 0x7F}},
    {'I', {0x00, 0x41, 0x7F, 0x41, 0x00}},
    {'J', {0x20, 0x40, 0x41, 0x3F, 0x01}},
    {'K', {0x7F, 0x08, 0x14, 0x22, 0x41}},
    {'L', {0x7F, 0x40, 0x40, 0x40, 0x40}},
    {'M', {0x7F, 0x02, 0x0C, 0x02, 0x7F}},
    {'N', {0x7F, 0x04, 0x08, 0x10, 0x7F}},
    {'O', {0x3E, 0x41, 0x41, 0x41, 0x3E}},
    {'P', {0x7F, 0x09, 0x09, 0x09, 0x06}},
    {'Q', {0x3E, 0x41, 0x51, 0x21, 0x5E}},
    {'R', {0x7F, 0x09, 0x19, 0x29, 0x46}},
    {'S', {0x46, 0x49, 0x49, 0x49, 0x31}},
    {'T', {0x01, 0x01, 0x7F, 0x01, 0x01}},
    {'U', {0x3F, 0x40, 0x40, 0x40, 0x3F}},
    {'V', {0x1F, 0x20, 0x40, 0x20, 0x1F}},
    {'W', {0x3F, 0x40, 0x38, 0x40, 0x3F}},
    {'X', {0x63, 0x14, 0x08, 0x14, 0x63}},
    {'Y', {0x07, 0x08, 0x70, 0x08, 0x07}},
    {'Z', {0x61, 0x51, 0x49, 0x45, 0x43}},
};

static void draw_char(uint8_t x, uint8_t y, char character, bool enabled)
{
    if (character >= 'a' && character <= 'z')
    {
        character = character - 'a' + 'A';
    }

    const glyph_t *selected_glyph = NULL;

    for (size_t i = 0; i < sizeof(font_5x7) / sizeof(font_5x7[0]); i++)
    {
        if (font_5x7[i].character == character)
        {
            selected_glyph = &font_5x7[i];
            break;
        }
    }

    if (selected_glyph == NULL)
    {
        return;
    }

    for (uint8_t column = 0; column < FONT_WIDTH; column++)
    {
        for (uint8_t row = 0; row < FONT_HEIGHT; row++)
        {
            bool pixel_enabled =
                enabled &&
                ((selected_glyph->bitmap[column] >> row) & 0x01);

            draw_pixel(x + column, y + row, pixel_enabled);
        }
    }
}

static void draw_text(uint8_t x, uint8_t y, const char *text)
{
    uint8_t cursor_x = x;

    while (*text != '\0')
    {
        draw_char(cursor_x, y, *text, true);//绘制第一个字符
        cursor_x += FONT_WIDTH + FONT_SPACING; //字符间的宽度
        text++;
    }
}
//根据buffer绘制
static esp_err_t ssd1306_flush(void)
{
    uint8_t packet[OLED_WIDTH + 1];
    packet[0] = 0x40;

    for (uint8_t page = 0; page < OLED_PAGE_COUNT; page++)
    {
        memcpy(packet + 1,
               &framebuffer[page * OLED_WIDTH],
               OLED_WIDTH);

        ESP_RETURN_ON_ERROR(
            ssd1306_set_cursor(page, 0),
            TAG,
            "set cursor failed");

        ESP_RETURN_ON_ERROR(
            oled_write(packet, sizeof(packet)),
            TAG,
            "write page failed");
    }

    return ESP_OK;
}
//---------------------------------------------------------------
#define UART_LINE_MAX 128
#define OLED_TEXT_MAX 21

static void display_received_line(const char *text)
{
    char display_text[OLED_TEXT_MAX + 1];

    size_t length = strlen(text);
    if (length > OLED_TEXT_MAX)
    {
        length = OLED_TEXT_MAX;
    }

    memcpy(display_text, text, length);
    display_text[length] = '\0';

    ESP_LOGI(TAG, "Received: %s", display_text);

    size_t character_count = strlen(display_text);
    uint8_t text_width = 0;

    if (character_count > 0)
    {
        text_width = character_count * (FONT_WIDTH + FONT_SPACING) - 1;
    }

    uint8_t start_x = 0;
    if (text_width < OLED_WIDTH)
    {
        start_x = (OLED_WIDTH - text_width) / 2;
    }

    buffer_clear(0x00);
    draw_text(start_x, 28, display_text);
    ESP_ERROR_CHECK(ssd1306_flush());
}

#define FRAME_SIZE (OLED_WIDTH * OLED_PAGE_COUNT)
#define FRAME_SYNC_1 0xAA
#define FRAME_SYNC_2 0x55
//uart任务  接受uart发送过来的位图
typedef enum  //协议定义
{
    WAIT_SYNC_1,
    WAIT_SYNC_2,
    RECEIVE_DATA,
    RECEIVE_CHECKSUM_LOW,  //小端校验和
    RECEIVE_CHECKSUM_HIGH
} frame_state_t;

static uint8_t rx_frame[FRAME_SIZE];

static void uart_frame_rx_task(void *argument)
{
    (void)argument;
    //模拟状态机
    uint8_t data[64];
    frame_state_t state = WAIT_SYNC_1;//初状态
    size_t frame_index = 0;//帧长字节index
    uint16_t checksum = 0;
    uint8_t checksum_low = 0;
    //状态机
    while (1)
    {
        int length = uart_read_bytes(
            UART_NUM_0,
            data,
            sizeof(data),
            pdMS_TO_TICKS(20));

        for (int i = 0; i < length; i++)
        {
            uint8_t received = data[i];

            switch (state)
            {
            case WAIT_SYNC_1:
                if (received == FRAME_SYNC_1)
                {
                    state = WAIT_SYNC_2;
                }
                break;

            case WAIT_SYNC_2:
                if (received == FRAME_SYNC_2)
                {
                    frame_index = 0;
                    checksum = 0;
                    state = RECEIVE_DATA;
                }
                else
                {
                    state = received == FRAME_SYNC_1
                                ? WAIT_SYNC_2
                                : WAIT_SYNC_1;
                }
                break;

            case RECEIVE_DATA:
                rx_frame[frame_index++] = received;
                checksum = (uint16_t)(checksum + received);

                if (frame_index == FRAME_SIZE)
                {
                    state = RECEIVE_CHECKSUM_LOW;
                }
                break;

            case RECEIVE_CHECKSUM_LOW:
                checksum_low = received;
                state = RECEIVE_CHECKSUM_HIGH;
                break;

            case RECEIVE_CHECKSUM_HIGH:
            {
                uint16_t received_checksum =
                    ((uint16_t)received << 8) | checksum_low;

                if (received_checksum == checksum)
                {
                    memcpy(framebuffer, rx_frame, FRAME_SIZE);
                    ESP_LOGI(TAG, "Frame received, checksum OK");
                    ESP_ERROR_CHECK(ssd1306_flush());
                }
                else
                {
                    ESP_LOGW(TAG,
                             "Checksum mismatch: expected 0x%04X, got 0x%04X",
                             checksum,
                             received_checksum);
                }

                state = WAIT_SYNC_1;
                break;
            }
            }
        }
    }
}
void app_main(void)
{
    //初始化uart
    ESP_LOGI(TAG, "Initializing UART0");

    uart_config_t uart_config = {
        .baud_rate = 115200,
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_DEFAULT,
    };

    ESP_ERROR_CHECK(uart_param_config(UART_NUM_0, &uart_config));
    ESP_ERROR_CHECK(uart_driver_install(
        UART_NUM_0,
        2048,
        0,
        0,
        NULL,
        0));




    ESP_LOGI(TAG, "Initializing I2C bus");

    i2c_master_bus_config_t bus_config = {
        .i2c_port = I2C_PORT,
        .sda_io_num = I2C_SDA_GPIO,
        .scl_io_num = I2C_SCL_GPIO,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    };

    i2c_master_bus_handle_t bus_handle = NULL;
    ESP_ERROR_CHECK(i2c_new_master_bus(&bus_config, &bus_handle));

    esp_err_t probe_result = i2c_master_probe(bus_handle, OLED_ADDRESS, 100);
    if (probe_result != ESP_OK)
    {
        ESP_LOGE(TAG, "OLED not found at address 0x%02X", OLED_ADDRESS);
        return;
    }

    ESP_LOGI(TAG, "OLED found at 0x%02X", OLED_ADDRESS);

    i2c_device_config_t device_config = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = OLED_ADDRESS,
        .scl_speed_hz = 100000,
    };

    ESP_ERROR_CHECK(i2c_master_bus_add_device(
        bus_handle,
        &device_config,
        &oled_handle));

    ESP_LOGI(TAG, "Initializing SSD1306");
    ESP_ERROR_CHECK(ssd1306_init());

    ESP_LOGI(TAG, "Drawing HELLO");

    buffer_clear(0x00);
    draw_text(49, 28, "HELLO");

    ESP_LOGI(TAG, "Flushing framebuffer to OLED");
    ESP_ERROR_CHECK(ssd1306_flush());

    ESP_LOGI(TAG, "Display update finished");

    BaseType_t task_result = xTaskCreate(
        uart_frame_rx_task,
        "uart_frame_rx",
        2048,  //栈深度
        NULL,  //参数指针
        5,  //优先级
        NULL);  //接受指针

    if (task_result != pdPASS)
    {
        ESP_LOGE(TAG, "Failed to create UART task");
        return;
    }

    while (1)
    {
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}
