#include <stdio.h>
#include <string.h>
#include "esp_log.h"
#include "esp_http_client.h"
#include "db.h"

#define TAG "DB"

// Подключаем сертификат из файла
extern const char root_cert_pem_start[] asm("_binary_cert_pem_start");
extern const char root_cert_pem_end[] asm("_binary_cert_pem_end");

void influxdb_send_sensor_data(float temperature, float humidity)
{
    char post_data[256];
    
    snprintf(post_data, sizeof(post_data),
        "environment,sensor=bme280 temperature=%.1f,humidity=%.1f",
        temperature, humidity);
    
    ESP_LOGI(TAG, "Sending to InfluxDB: %s", post_data);
    
    char url[512];
    snprintf(url, sizeof(url), 
        "%s/api/v2/write?org=%s&bucket=%s&precision=s",
        INFLUXDB_URL, INFLUXDB_ORG, INFLUXDB_BUCKET);
    
    esp_http_client_config_t config = {
        .url = url,
        .method = HTTP_METHOD_POST,
        .timeout_ms = 10000,
        .cert_pem = root_cert_pem_start,
    };
    
    esp_http_client_handle_t client = esp_http_client_init(&config);
    
    char auth_header[256];
    snprintf(auth_header, sizeof(auth_header), "Token %s", INFLUXDB_TOKEN);
    
    esp_http_client_set_header(client, "Authorization", auth_header);
    esp_http_client_set_header(client, "Content-Type", "text/plain; charset=utf-8");
    esp_http_client_set_post_field(client, post_data, strlen(post_data));
    
    esp_err_t err = esp_http_client_perform(client);
    
    if (err == ESP_OK) {
        int status_code = esp_http_client_get_status_code(client);
        ESP_LOGI(TAG, "HTTP Status = %d", status_code);
        
        if (status_code == 204) {
            ESP_LOGI(TAG, "Data sent successfully to InfluxDB");
        } else {
            ESP_LOGW(TAG, "Unexpected status code: %d", status_code);
        }
    } else {
        ESP_LOGE(TAG, "HTTP request failed: %s", esp_err_to_name(err));
    }
    
    esp_http_client_cleanup(client);
}