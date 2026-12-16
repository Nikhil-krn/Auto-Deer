#include <stdio.h>
#include <string.h>
#include <time.h>
#include <stdlib.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "esp_wifi.h"
#include "esp_event_loop.h"
#include "esp_system.h"
#include "nvs_flash.h"
#include "tcpip_adapter.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include "esp_now.h"
#include "lwip/sockets.h"

#define WIFI_CHANNEL     6
#define SERVER_SSID      "Auto-deer Server"
#define SERVER_PASS      "autodeer@916"
#define TIMER_PERIOD_MS  (1750)

// STA MAC of the ESP-01 client (printed on the client's serial output)
static uint8_t client_mac[6]    = {0x88, 0xB3, 0x03, 0xAB, 0xB2, 0x4D};

static volatile int relay_state      = 0;
static volatile uint32_t sent_count  = 0;

static const gpio_num_t pir_pin = GPIO_NUM_4;
static const gpio_num_t led_pin = GPIO_NUM_5;

#define LED_ON   1
#define LED_OFF  0


static esp_err_t event_handler(void *ctx, system_event_t *event)
{
        (void) ctx;
        (void) event;
        return ESP_OK;
}

static void wifi_ap_init(void)
{
        tcpip_adapter_init();
        ESP_ERROR_CHECK(esp_event_loop_init(event_handler, NULL));

        wifi_init_config_t default_conf = WIFI_INIT_CONFIG_DEFAULT();
        ESP_ERROR_CHECK(esp_wifi_init(&default_conf));

        wifi_config_t conf = {0};
        strncpy((char *) conf.ap.ssid, SERVER_SSID, sizeof(conf.ap.ssid) - 1);
        strncpy((char *) conf.ap.password, SERVER_PASS, sizeof(conf.ap.password) - 1);
        conf.ap.channel = WIFI_CHANNEL;
        conf.ap.authmode = WIFI_AUTH_WPA2_PSK;
        conf.ap.max_connection = 2;

        ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_AP));
        ESP_ERROR_CHECK(esp_wifi_set_config(ESP_IF_WIFI_AP, &conf));
        ESP_ERROR_CHECK(esp_wifi_start());
}

static void autodeer_send_cb(const uint8_t *mac, esp_now_send_status_t status)
{
        ESP_LOGI("----SEND Callback Function----", "Delivery %s", status == ESP_NOW_SEND_SUCCESS ? "Ok" : "Failed");
}

static void send_relay_state(uint8_t on)
{
        sent_count++;
        esp_err_t err = esp_now_send(client_mac, &on, 1);
        if(err != ESP_OK){
                ESP_LOGE("----SEND Function----", "sending failed: %s", esp_err_to_name(err));
        }
}

static void autodeer_setup(void)
{
        ESP_ERROR_CHECK(esp_now_init());
        ESP_ERROR_CHECK(esp_now_register_send_cb(autodeer_send_cb));

        esp_now_peer_info_t peer_conf = {0};
        memcpy(peer_conf.peer_addr, client_mac, 6);
        peer_conf.channel = WIFI_CHANNEL;
        peer_conf.ifidx = ESP_IF_WIFI_AP;
        peer_conf.encrypt = false;
        ESP_ERROR_CHECK(esp_now_add_peer(&peer_conf));
}

static void http_task(void *arg)
{
        (void) arg;

        int srv = socket(AF_INET, SOCK_STREAM, 0);

        struct sockaddr_in addr = {0};
        addr.sin_family         = AF_INET;
        addr.sin_port           = htons(80);
        addr.sin_addr.s_addr    = htonl(INADDR_ANY);
        bind(srv, (struct sockaddr *)&addr, sizeof(addr));
        listen(srv, 2);

        char req[128];
        char head[512];
        char html[400];

        while(1){
                int connection = accept(srv, NULL, NULL);
                if(connection < 0) continue;
                ESP_LOGI("----http----", "updating monitor");

                recv(connection, req, sizeof(req) - 1, 0);

                int hlen = snprintf(html, sizeof(html), 
                                "<!DOCTYPE html><html><head>"
                                "<meta name='viewport' content='width=device-width,initial-scale=1'>"
                                "<meta http-equiv='refresh' content='2'>"
                                "<title>ESP-NOW Monitor</title></head>"
                                "<body style='font-family:sans-serif;font-size:1.4em'>"
                                "<h2>ESP-NOW monitor</h2>"
                                "Relay state: <b>%s</b><br>"
                                "Sent: %u frames<br>"
                                "Uptime: %u s</body></html>",
                                relay_state ? "ON" : "OFF",
                                (unsigned) sent_count,
                                (unsigned)(xTaskGetTickCount() * portTICK_PERIOD_MS / 1000));
                
                int plen = snprintf(head, sizeof(head),
                                "HTTP/1.1 200 OK\r\nContent-Type: text/html; charset=utf-8\r\n"
                                "Content-Length: %d\r\nCache-Control: no-store\r\n"
                                "Connection: close\r\n\r\n",
                                hlen);

                send(connection, head, plen, 0);
                send(connection, html, hlen, 0);
                shutdown(connection, SHUT_WR);
                close(connection);
        }
}

static void led_init(void)
{
        gpio_config_t out_config = {
                .pin_bit_mask = (1ULL << led_pin),
                .mode = GPIO_MODE_OUTPUT,
                .pull_up_en = GPIO_PULLUP_DISABLE,
                .pull_down_en = GPIO_PULLDOWN_DISABLE,
                .intr_type = GPIO_INTR_DISABLE,
        };
    gpio_config(&out_config);
    gpio_set_level(led_pin, LED_OFF);
}


void app_main(void){

        ESP_ERROR_CHECK(nvs_flash_init());

        led_init();
        wifi_ap_init();
        autodeer_setup();
        xTaskCreate(http_task, "----http_debug----", 4096, NULL, 5, NULL);

        gpio_config_t in_config = {
                .pin_bit_mask = (1ULL << pir_pin),
                .mode = GPIO_MODE_INPUT,
                .pull_up_en = GPIO_PULLUP_DISABLE,
                .pull_down_en = GPIO_PULLDOWN_DISABLE,
                .intr_type = GPIO_INTR_DISABLE,
        };
        gpio_config(&in_config);

        ESP_LOGI("----SETUP Funtion----", "\ntimer initialised\n");

        while(1){

                int sensor_signal = gpio_get_level(pir_pin);
                gpio_set_level(led_pin, sensor_signal);
                relay_state = sensor_signal;
                ESP_LOGI("----LOOP Function----", "PIR Output: %d", sensor_signal);

                if(sensor_signal == 1) send_relay_state(sensor_signal);

                vTaskDelay(TIMER_PERIOD_MS / portTICK_PERIOD_MS);
        }
}