#include <stdio.h>
#include <driver/gpio.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <esp_log.h>

#define LED_PIN GPIO_NUM_5
#define BUTTON_PIN GPIO_NUM_4
static const uint32_t sleep_time = 1750;
static const char *TAG = "main";

void app_main(void){

        gpio_config_t out_config = {
                .pin_bit_mask = (1ULL << LED_PIN),
                .mode = GPIO_MODE_OUTPUT,
                .pull_up_en = GPIO_PULLUP_DISABLE,
                .pull_down_en = GPIO_PULLDOWN_DISABLE,
                .intr_type = GPIO_INTR_DISABLE,
        };

        gpio_config_t in_config = {
                .pin_bit_mask = (1ULL << BUTTON_PIN),
                .mode = GPIO_MODE_INPUT,
                .pull_up_en = GPIO_PULLUP_ENABLE,
                .pull_down_en = GPIO_PULLDOWN_DISABLE,
                .intr_type = GPIO_INTR_DISABLE,
        };

        gpio_config(&in_config);
        gpio_config(&out_config);

        uint32_t led_state = 0;
        uint32_t button_state;

       while(1){
                
                button_state = gpio_get_level(BUTTON_PIN);
                led_state = !button_state; 
                gpio_set_level(LED_PIN, led_state);
                ESP_LOGI(TAG, "LED State: %d | Button Pin: %d", led_state, button_state);

                vTaskDelay(sleep_time / portTICK_RATE_MS);

        }
}