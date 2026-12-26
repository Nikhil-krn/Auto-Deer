#include <stdio.h>
#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_wifi.h"
#include "esp_event_loop.h"
#include "esp_system.h"
#include "esp_log.h"
#include "nvs_flash.h"
#include "tcpip_adapter.h"
#include "driver/gpio.h"
#include "esp_now.h"

#define WIFI_CHANNEL 6
#define ON           0
#define OFF          1

static const gpio_num_t relay_pin = GPIO_NUM_0;

static esp_err_t event_handler(void *ctx, system_event_t *event)
{
    (void) ctx;
    (void) event;
    return ESP_OK;
}

static void powerRelay(void)
{
    gpio_set_level(relay_pin, ON);
    ESP_LOGI("----relay Function----", "30s timer started");
    vTaskDelay(30 * 1000 / portTICK_PERIOD_MS);
    gpio_set_level(relay_pin, OFF);
}

static void autodeer_recv_cb(const uint8_t *mac, const uint8_t *recv_state, int len)
{
    //if(len < 1) return;
    ESP_LOGI("----Receive Callback----", "Relay command - ON (from %02x:%02x:%02x:%02x:%02x:%02x)", mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
    powerRelay();
}


static void gpio_init(void)
{
    gpio_config_t output = {
            .pin_bit_mask = (1ULL << relay_pin),
            .mode         = GPIO_MODE_OUTPUT,
            .pull_up_en   = GPIO_PULLUP_DISABLE,
            .pull_down_en = GPIO_PULLDOWN_DISABLE,
            .intr_type    = GPIO_INTR_DISABLE,
    };
    gpio_config(&output);
    gpio_set_level(relay_pin, OFF);
}

static void wifi_sta_init(void)
{
    tcpip_adapter_init();
    ESP_ERROR_CHECK(esp_event_loop_init(event_handler, NULL));

    wifi_init_config_t conf = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&conf));

    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_start());
    ESP_ERROR_CHECK(esp_wifi_set_channel(WIFI_CHANNEL, WIFI_SECOND_CHAN_NONE));
    
    ESP_LOGI("----wifi initialiser----", "wifi configured");
}

static void autodeer_client_setup(void)
{
    ESP_ERROR_CHECK(esp_now_init());
    ESP_ERROR_CHECK(esp_now_register_recv_cb(autodeer_recv_cb));

    ESP_LOGI("----esp now----", "ESP Now protocol is live");
}



void app_main(void){

    ESP_ERROR_CHECK(nvs_flash_init());

    gpio_init();
    wifi_sta_init();
    autodeer_client_setup();

    ESP_LOGI("----client main----", "\nclient ready, waiting for commands....\n");
    
}