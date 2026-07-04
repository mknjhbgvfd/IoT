#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"
#include "esp_system.h"
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_netif.h"
#include "nvs_flash.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include "wifi.h"

#define TAG "WIFI"

// LED-индикатор статуса
#define STATUS_LED_GPIO     GPIO_NUM_2

// Параметры сети WiFi
#define WIFI_SSID          "login"
#define WIFI_PASS          "password"

// Глобальная переменная группы событий
EventGroupHandle_t wifi_event_group;

// Настройка LED-индикатора статуса
static void led_init() {
    gpio_reset_pin(STATUS_LED_GPIO);
    gpio_set_direction(STATUS_LED_GPIO, GPIO_MODE_INPUT_OUTPUT);
    gpio_set_level(STATUS_LED_GPIO, 0);
}

// Задача управления индикатором
static void led_task(void *pvParameter) {
    while (1) {
        if (xEventGroupGetBits(wifi_event_group) & WIFI_CONNECTED_BIT) {
            // Соединение установлено - LED-индикатор включен
            gpio_set_level(STATUS_LED_GPIO, 1);
        } else {
            // В процессе подключения - LED-индикатор мигает
            gpio_set_level(STATUS_LED_GPIO, !gpio_get_level(STATUS_LED_GPIO));
        }
        vTaskDelay(200 / portTICK_PERIOD_MS);
    }
}

// Обработчик событий WiFi
static void wifi_event_handler(void *arg, esp_event_base_t event_base, int32_t event_id, void *event_data) {
    if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_START) {
        ESP_LOGI(TAG, "Wi-Fi started, connecting...");
        esp_wifi_connect();
    } else if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_DISCONNECTED) {
        ESP_LOGI(TAG, "Wi-Fi disconnected, reconnecting...");
        xEventGroupClearBits(wifi_event_group, WIFI_CONNECTED_BIT);
        esp_wifi_connect();
    } else if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t *event = (ip_event_got_ip_t *)event_data;
        ESP_LOGI(TAG, "Got IP: " IPSTR, IP2STR(&event->ip_info.ip));
        xEventGroupSetBits(wifi_event_group, WIFI_CONNECTED_BIT);
    }
}

// Основная задача WiFi
static void wifi_task(void *pvParameter) {
    esp_netif_ip_info_t ip_info;

    // Ожидание подключения к сети
    ESP_LOGI(TAG, "Waiting for connection to the Wi-Fi network...");
    xEventGroupWaitBits(wifi_event_group, WIFI_CONNECTED_BIT, false, true, portMAX_DELAY);
    ESP_LOGI(TAG, "Connected!");

    // Получаем и выводим информацию о локальном IP адресе
    esp_netif_get_ip_info(esp_netif_get_handle_from_ifkey("WIFI_STA_DEF"), &ip_info);
    ESP_LOGI(TAG, "IP Address:  " IPSTR, IP2STR(&ip_info.ip));
    ESP_LOGI(TAG, "Subnet mask: " IPSTR, IP2STR(&ip_info.netmask));
    ESP_LOGI(TAG, "Gateway:     " IPSTR, IP2STR(&ip_info.gw));

    // Задача продолжает работать, поддерживая соединение
    while (1) {
        vTaskDelay(1000 / portTICK_PERIOD_MS);
    }
}

// Функция ожидания подключения (для внешнего использования)
void wifi_wait_connected(void) {
    ESP_LOGI(TAG, "Waiting for Wi-Fi connection...");
    xEventGroupWaitBits(wifi_event_group, WIFI_CONNECTED_BIT, false, true, portMAX_DELAY);
    ESP_LOGI(TAG, "Wi-Fi connected!");
}

// Инициализация и запуск Wi-Fi
void wifi_init_and_start(void) {
    // Инициализация LED-индикатора
    led_init();

    // Инициализация NVS
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    // Инициализация стека TCP/IP
    ESP_ERROR_CHECK(esp_netif_init());

    // Создание цикла обработки сообщений по умолчанию
    ESP_ERROR_CHECK(esp_event_loop_create_default());

    // Создание Wi-Fi станции
    esp_netif_create_default_wifi_sta();

    // Создание дескриптора групповых событий
    wifi_event_group = xEventGroupCreate();

    // Создание задачи управления LED-индикатором
    xTaskCreate(&led_task, "led_task", 2048, NULL, 5, NULL);

    // Инициализация драйвера Wi-Fi
    wifi_init_config_t wifi_init_config = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&wifi_init_config));

    // Регистрация обработчиков событий
    ESP_ERROR_CHECK(esp_event_handler_instance_register(WIFI_EVENT,
                    ESP_EVENT_ANY_ID,
                    &wifi_event_handler,
                    NULL, NULL));
    ESP_ERROR_CHECK(esp_event_handler_instance_register(IP_EVENT,
                    IP_EVENT_STA_GOT_IP,
                    &wifi_event_handler,
                    NULL, NULL));

    // Настройка подключения к Wi-Fi
    wifi_config_t wifi_config = {
        .sta = {
            .ssid = WIFI_SSID,
            .password = WIFI_PASS,
        },
    };

    // Установить Wi-Fi в режим станции (STA)
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(ESP_IF_WIFI_STA, &wifi_config));

    // Запустить Wi-Fi
    ESP_ERROR_CHECK(esp_wifi_start());
    ESP_LOGI(TAG, "Connecting to %s", WIFI_SSID);

    // Запуск задачи WiFi
    xTaskCreate(&wifi_task, "wifi_task", 4096, NULL, 5, NULL);
}