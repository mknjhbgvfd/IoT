idf_component_register(SRCS "config.c" "db.c" "wifi.c" "my_display.c" "main.c"
                    INCLUDE_DIRS "."
                    EMBED_TXTFILES cert.pem
                    REQUIRES nvs_flash esp_wifi esp_netif esp_event esp_http_client driver esp_lcd i2c_bus bme280 json)
