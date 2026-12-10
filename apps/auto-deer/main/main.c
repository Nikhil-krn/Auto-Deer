#include <stdio.h>
#include <driver/gpio.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#define LED_PIN GPIO_NUM_2
static const uint32_t sleep_time = 1000;

void app_main(void){

        gpio_config_t io_config = {
                .pin_bit_mask = (1ULL << LED_PIN),
                .mode = GPIO_MODE_OUTPUT,
                .pull_up_en = GPIO_PULLUP_DISABLE,
                .pull_down_en = GPIO_PULLDOWN_DISABLE,
                .intr_type = GPIO_INTR_DISABLE,
        };
        gpio_config(&io_config);

        uint32_t led_state = 0;

       while(1){
                
                gpio_set_level(LED_PIN, led_state);
                printf("LED STATE: %d\n", led_state);
                
                led_state = !led_state;                

                vTaskDelay(sleep_time / portTICK_RATE_MS);

        }
}