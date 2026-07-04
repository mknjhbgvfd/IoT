#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/gpio.h"
#include "freertos/queue.h"
#include "i2c_bus.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_vendor.h"
#include "esp_lcd_panel_ops.h"
#include "esp_log.h"
#include "esp_system.h"
#include "my_display.h"
#include "bme280.h"
#include "wifi.h"
#include "db.h"
#include "config.h"

#define TAG "METEO"

// Настройки I2C
#define I2C_MASTER_SCL_IO   GPIO_NUM_22
#define I2C_MASTER_SDA_IO   GPIO_NUM_21
#define I2C_MASTER_FREQ_HZ  100000
#define I2C_MASTER_NUM      I2C_NUM_0

#define I2C_SSD1306_ADDRESS 0x3C
#define I2C_BME280_ADDR     BME280_I2C_ADDRESS_DEFAULT

// Пины кнопок
#define BTN_DISPLAY     GPIO_NUM_4

// Структура для очереди
typedef struct {
    float temperature;
    float humidity;
} sensor_data_t;

static QueueHandle_t sensor_queue = NULL;

// Отдельная задача для InfluxDB (не блокирует main!)
void influxdb_send_task(void *pvParameters) {
    sensor_data_t data;
    while (1) {
        if (xQueueReceive(sensor_queue, &data, portMAX_DELAY) == pdTRUE) {
            influxdb_send_sensor_data(data.temperature, data.humidity);
        }
    }
}


void app_main(void)
{
    // Инициализация I2C шины
    i2c_config_t conf = {
        .mode = I2C_MODE_MASTER,
        .sda_io_num = I2C_MASTER_SDA_IO,
        .sda_pullup_en = GPIO_PULLUP_ENABLE,
        .scl_io_num = I2C_MASTER_SCL_IO,
        .scl_pullup_en = GPIO_PULLUP_ENABLE,
        .master.clk_speed = I2C_MASTER_FREQ_HZ,
    };
    i2c_bus_handle_t i2c_bus = i2c_bus_create(I2C_MASTER_NUM, &conf);

    // Инициализация BME280
    bme280_handle_t bme280 = bme280_create(i2c_bus, I2C_BME280_ADDR);
    ESP_LOGI(TAG, "BME280 Test");
    bme280_default_init(bme280);

    // Конфигурация IO для LCD
    esp_lcd_panel_io_i2c_config_t io_config = {
        .dev_addr = I2C_SSD1306_ADDRESS,
        .scl_speed_hz = I2C_MASTER_FREQ_HZ,
        .control_phase_bytes = 1,
        .dc_bit_offset = 6,
        .lcd_cmd_bits = 8,
        .lcd_param_bits = 8,
        .on_color_trans_done = NULL,
        .user_ctx = NULL,
        .flags = {
            .dc_low_on_data = 0,
            .disable_control_phase = 0
        }
    };
    esp_lcd_panel_io_handle_t io_handle = NULL;
    ESP_ERROR_CHECK(esp_lcd_new_panel_io_i2c_v2(i2c_bus_get_internal_bus_handle(i2c_bus), &io_config, &io_handle));

    // Конфигурация панели SSD1306
    esp_lcd_panel_handle_t panel_handle = NULL;
    esp_lcd_panel_dev_config_t panel_config = {
        .bits_per_pixel = 1,
        .reset_gpio_num = -1,
    };
    esp_lcd_panel_ssd1306_config_t ssd1306_config = {
        .height = SCREEN_HEIGHT,
    };
    panel_config.vendor_config = &ssd1306_config;
    ESP_ERROR_CHECK(esp_lcd_new_panel_ssd1306(io_handle, &panel_config, &panel_handle));

    // Инициализация дисплея
    ESP_ERROR_CHECK(esp_lcd_panel_reset(panel_handle));
    ESP_ERROR_CHECK(esp_lcd_panel_init(panel_handle));
    ESP_ERROR_CHECK(esp_lcd_panel_disp_on_off(panel_handle, true));
    
    // Развернуть дисплей на 180 градусов
    set_display_rotation(io_handle, true);

    // Создаем буфер для графики
    uint8_t *buffer = heap_caps_malloc(SCREEN_WIDTH * SCREEN_HEIGHT / 8, MALLOC_CAP_DMA);
    if (!buffer) {
        ESP_LOGE(TAG, "Не удалось выделить буфер!");
        return;
    }

    // Настройка кнопки вкл/выкл дисплея
    gpio_set_direction(BTN_DISPLAY, GPIO_MODE_INPUT);
    gpio_set_pull_mode(BTN_DISPLAY, GPIO_PULLUP_ONLY);
    
    bool display_on = true;
    float temperature = 0.0, humidity = 0.0;
    char display_str[30];

    // Инициализация Wi-Fi
    wifi_init_and_start();
    
    // Ждем подключения к Wi-Fi
    wifi_wait_connected();

    // Создаем очередь и задачу для InfluxDB
    sensor_queue = xQueueCreate(5, sizeof(sensor_data_t));
    xTaskCreate(influxdb_send_task, "influxdb_task", 8192, NULL, 5, NULL);

    ESP_LOGI(TAG, "START");

    while (1)
    {
        if (bme280_read_temperature(bme280, &temperature) == ESP_OK &&
            bme280_read_humidity(bme280, &humidity) == ESP_OK)
        {
            ESP_LOGI(TAG, "T: %.1f C  H: %.1f %%", temperature, humidity);
            sensor_status_t t_stat = get_temperature_status(temperature);
            sensor_status_t h_stat = get_humidity_status(humidity);
            
            // Отправка в InfluxDB Cloud
            sensor_data_t data = {temperature, humidity};
            xQueueSend(sensor_queue, &data, 0);

            // Предупреждения и рекомендации
            if (t_stat != STATUS_NORMAL || h_stat != STATUS_NORMAL) {
                ESP_LOGW(TAG, "ВНИМАНИЕ! Показатели ВНЕ нормы:");
                if (t_stat == STATUS_HIGH) ESP_LOGW(TAG, "  Температура повышена — рекомендуется открыть окно");
                if (t_stat == STATUS_LOW)  ESP_LOGW(TAG, "  Температура понижена — рекомендуется закрыть окно");
                if (h_stat == STATUS_HIGH) ESP_LOGW(TAG, "  Влажность повышена — рекомендуется включить вентиляцию");
                if (h_stat == STATUS_LOW)  ESP_LOGW(TAG, "  Влажность понижена — рекомендуется включить увлажнитель");
            }

            // Отображение на дисплее
            if (display_on) {
                clear_screen(buffer);

                snprintf(display_str, sizeof(display_str), "T: %.1f C (%s)", 
                    temperature, sensor_status_to_string(t_stat));
                draw_string(buffer, display_str, 0, 15);

                snprintf(display_str, sizeof(display_str), "H: %.1f %% (%s)", 
                    humidity, sensor_status_to_string(h_stat));
                draw_string(buffer, display_str, 0, 35);
                esp_lcd_panel_draw_bitmap(panel_handle, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, buffer);
            } else {
                esp_lcd_panel_disp_off(panel_handle, true);
            }
        }
        else 
        {
            ESP_LOGE(TAG, "Failed to read sensor data");
            if (display_on) {
                clear_screen(buffer);
                draw_string(buffer, "NO DATA", 0, 35);
                esp_lcd_panel_draw_bitmap(panel_handle, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, buffer);
            }
        }
        
        // Обработка кнопки вкл/выкл дисплея
        static int last_btn_state = 1; 
        int btn_state = gpio_get_level(BTN_DISPLAY);
        
        if (btn_state == 0 && last_btn_state == 1) { 
            vTaskDelay(pdMS_TO_TICKS(30)); 
            if (gpio_get_level(BTN_DISPLAY) == 0) {
                display_on = !display_on;
                if (display_on) {
                    esp_lcd_panel_disp_on_off(panel_handle, true);
                }
                ESP_LOGI(TAG, "Display: %s", display_on ? "ON" : "OFF");
            }
        }
        last_btn_state = btn_state;
        
        // Обработка кнопки сброса
        if (gpio_get_level(GPIO_NUM_0) == 0) {
            vTaskDelay(pdMS_TO_TICKS(50));
            if (gpio_get_level(GPIO_NUM_0) == 0) {
                ESP_LOGI(TAG, "BOOT pressed - restart!");
                vTaskDelay(pdMS_TO_TICKS(1000));
                esp_restart();
            }
        }
        
        // Задержка 5 секунд (для InfluxDB лучше не чаще раза в 5-10 секунд)
        vTaskDelay(5000 / portTICK_PERIOD_MS);
    }
    
    bme280_delete(&bme280);
    i2c_bus_delete(&i2c_bus);
}
