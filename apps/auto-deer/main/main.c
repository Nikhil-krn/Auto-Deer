#include <stdio.h>
#include <driver/gpio.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <esp_log.h>

#define LED_PIN GPIO_NUM_5
#define SENSOR_PIN GPIO_NUM_4
static const uint32_t sleep_time = 100;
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
                .pin_bit_mask = (1ULL << SENSOR_PIN),
                .mode = GPIO_MODE_INPUT,
                .pull_up_en = GPIO_PULLUP_DISABLE,
                .pull_down_en = GPIO_PULLDOWN_DISABLE,
                .intr_type = GPIO_INTR_DISABLE,
        };

        gpio_config(&in_config);
        gpio_config(&out_config);
        // vTaskDelay(pdMS_TO_TICKS(60000));

        int last_state = -1;

       while(1){
                
                int sensor_state = gpio_get_level(SENSOR_PIN);
                if(sensor_state !=last_state){ 
                        gpio_set_level(LED_PIN, sensor_state);
                        ESP_LOGI(TAG, " PIR Output: %d", sensor_state);
                        last_state = sensor_state;
                }
                else{
                        ESP_LOGI(TAG, "skipped  .......... PIR Output: %d", sensor_state);
                }
                vTaskDelay(sleep_time / portTICK_RATE_MS);

        }
}