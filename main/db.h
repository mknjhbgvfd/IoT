#ifndef DB_H
#define DB_H

#include "esp_err.h"

// Настройки InfluxDB Cloud
#define INFLUXDB_URL "https://us-east-1-1.aws.cloud2.influxdata.com" // URL
#define INFLUXDB_ORG "2afca25bb9cab148" // Organization ID
#define INFLUXDB_BUCKET "meteo" // bucket
#define INFLUXDB_TOKEN "tokentokentoken" // токен

esp_err_t influxdb_init(void);
void influxdb_send_sensor_data(float temperature, float humidity);

#endif