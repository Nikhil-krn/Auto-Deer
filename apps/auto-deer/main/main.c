#include <stdio.h>
#include <string.h>
#include <time.h>
#include <stdlib.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"

#include "esp_wifi.h"
#include "esp_event_loop.h"
#include "esp_system.h"
#include "nvs_flash.h"
#include "tcpip_adapter.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include "esp_now.h"
#include "lwip/sockets.h"

#define ON               1
#define OFF              0
#define WIFI_CHANNEL     6
#define DELAY            750
#define SERVER_SSID      "Auto-deer Server"
#define SERVER_PASS      "autodeer@916"

// STA MAC of the ESP-01 client (printed on the client's serial output)MAC: c4:5b:be:f5:df:71
static uint8_t client_mac[6]    = {0xc4, 0x5b, 0xbe, 0xf5, 0xdf, 0x71};

static volatile uint32_t sent_count  = 0;
static volatile int relay_state      = 0;

static const gpio_num_t pir_pin = GPIO_NUM_4;
static const gpio_num_t led_pin = GPIO_NUM_5;

static QueueHandle_t pir_evt_queue;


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
        (void) mac;
        ESP_LOGI("----SEND Callback Function----", "Delivery %s", status == ESP_NOW_SEND_SUCCESS ? "Ok" : "Failed");
}

static void send_relay_state(uint8_t state)
{
        static uint8_t tx_byte;
        tx_byte = state;

        esp_err_t err = esp_now_send(client_mac, &tx_byte, 1);
        sent_count++;

        if(err != ESP_OK){
                ESP_LOGE("----SEND Function----", "sending failed: %s", esp_err_to_name(err));
        }
        
}

static void autodeer_setup(void)
{
        ESP_ERROR_CHECK(esp_now_init());
        ESP_ERROR_CHECK(esp_now_register_send_cb(autodeer_send_cb));
        ESP_LOGI("----esp now setup----", "setup complete");

        esp_now_peer_info_t peer_conf = {0};
        memcpy(peer_conf.peer_addr, client_mac, 6);
        peer_conf.channel = WIFI_CHANNEL;
        peer_conf.ifidx = ESP_IF_WIFI_AP;
        peer_conf.encrypt = false;
        ESP_ERROR_CHECK(esp_now_add_peer(&peer_conf));
}

static void pir_isr(void *arg)
{
        uint32_t signal = (uint32_t) arg;
        xQueueSendFromISR(pir_evt_queue, &signal, NULL);
}

static void pir_task(void *arg)
{
        (void) arg;
        uint32_t evt;
        int pir_state = 0;
        TickType_t wait = portMAX_DELAY;

        while(1){
                BaseType_t got = xQueueReceive(pir_evt_queue, &evt, wait);
                ESP_LOGI("----pir_task----", "got an Interrupt");
                pir_state = gpio_get_level(pir_pin);
                relay_state = pir_state;

                if(pir_state && got == pdPASS){
                        send_relay_state(ON);
                }

                wait = pir_state ? (DELAY / portTICK_PERIOD_MS)
                                 : portMAX_DELAY;
        }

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

static void led_task(void *arg)
{
        (void) arg;

        while(1){
                int pir_state = gpio_get_level(pir_pin);
                gpio_set_level(led_pin, pir_state);

                vTaskDelay(100 / portTICK_PERIOD_MS);
        }
}

static void gpio_init(void)
{
        gpio_config_t out_config = {
                .pin_bit_mask = (1ULL << led_pin),
                .mode = GPIO_MODE_OUTPUT,
                .pull_up_en = GPIO_PULLUP_DISABLE,
                .pull_down_en = GPIO_PULLDOWN_DISABLE,
                .intr_type = GPIO_INTR_DISABLE,
        };
        gpio_config(&out_config);
        gpio_set_level(led_pin, OFF);

        pir_evt_queue = xQueueCreate(8, sizeof(uint32_t));

        gpio_config_t in_config = {
                .pin_bit_mask = (1ULL << pir_pin),
                .mode = GPIO_MODE_INPUT,
                .pull_up_en = GPIO_PULLUP_DISABLE,
                .pull_down_en = GPIO_PULLDOWN_DISABLE,
                .intr_type = GPIO_INTR_ANYEDGE,
        };
        gpio_config(&in_config);

        gpio_install_isr_service(0);
        gpio_isr_handler_add(pir_pin, pir_isr, (void *) pir_pin);
}


void app_main(void){

        ESP_ERROR_CHECK(nvs_flash_init());

        gpio_init();
        wifi_ap_init();
        autodeer_setup();

        ESP_LOGI("----main----", "\nTimer Initialised\n");

        xTaskCreate(pir_task,  "----PIR_debug----", 2048, NULL, 6, NULL);
        xTaskCreate(http_task, "----http_debug----",3072, NULL, 5, NULL);
        xTaskCreate(led_task,  "----LED_debug----", 1536, NULL, 3, NULL);

}