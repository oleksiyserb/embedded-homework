/*
 * Завдання:
 *  1. При натисненні кнопки на стороні ESP32 змінюється стан світлодіода
 *     на стороні STM32 (вже зробили протягом уроку).
 *  2. При натисненні кнопки на стороні STM32 змінюється стан світлодіода
 *     на стороні ESP32.
 */

#include "driver/uart.h"
#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_timer.h"

#define UART_PORT     UART_NUM_1
#define UART_TX_PIN   39
#define UART_RX_PIN   38
#define UART_BAUD     115200
#define UART_BUF_SIZE 256

#define LED_PIN       17
#define BUTTON_PIN    15
#define DEBOUNCE_US   50000

static volatile bool    button_pressed = false;
static volatile int64_t last_isr       = 0;

static void IRAM_ATTR button_isr(void *arg)
{
    (void)arg;
    int64_t now = esp_timer_get_time();
    bool quiet = (now - last_isr) > DEBOUNCE_US;
    last_isr = now;

    if (quiet && gpio_get_level(BUTTON_PIN) == 0) {
        button_pressed = true;
    }
}

static void uart_init(void)
{
    const uart_config_t cfg = {
        .baud_rate  = UART_BAUD,
        .data_bits  = UART_DATA_8_BITS,
        .parity     = UART_PARITY_DISABLE,
        .stop_bits  = UART_STOP_BITS_1,
        .flow_ctrl  = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_DEFAULT,
    };

    ESP_ERROR_CHECK(uart_param_config(UART_PORT, &cfg));
    ESP_ERROR_CHECK(uart_set_pin(UART_PORT, UART_TX_PIN, UART_RX_PIN,
                                 UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE));
    ESP_ERROR_CHECK(uart_driver_install(UART_PORT, UART_BUF_SIZE, 0, 0, NULL, 0));
}

static void led_init(void)
{
    gpio_reset_pin(LED_PIN);
    gpio_set_direction(LED_PIN, GPIO_MODE_OUTPUT);
    gpio_set_level(LED_PIN, 0);
}

static void button_init(void)
{
    gpio_config_t button_cfg = {
        .pin_bit_mask = 1ULL << BUTTON_PIN,
        .mode         = GPIO_MODE_INPUT,
        .pull_up_en   = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type    = GPIO_INTR_ANYEDGE
    };
    ESP_ERROR_CHECK(gpio_config(&button_cfg));
    ESP_ERROR_CHECK(gpio_install_isr_service(0));
    ESP_ERROR_CHECK(gpio_isr_handler_add(BUTTON_PIN, button_isr, NULL));
}

void app_main(void)
{
    button_init();
    uart_init();
    led_init();

    int led_state = 0;
    uint8_t byte;

    uint8_t cmd = 'T';

    while (1) {
        if (button_pressed) {
            button_pressed = false;
            uart_write_bytes(UART_PORT, &cmd, 1);
        }

        int len = uart_read_bytes(UART_PORT, &byte, 1, pdMS_TO_TICKS(10));
        if (len > 0 && byte == cmd) {
            led_state = !led_state;
            gpio_set_level(LED_PIN, led_state);
        }
    }
}
