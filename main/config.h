#ifndef CONFIG_H
#define CONFIG_H

#include <stdbool.h>

typedef enum {
    STATUS_LOW = 0,     // пониженная
    STATUS_NORMAL = 1,  // в норме
    STATUS_HIGH = 2     // повышенная
} sensor_status_t;

// Диапазоны температуры
#define TEMP_LOW        15.0   // меньше 15 - пониженная
#define TEMP_NORMAL_MIN     18.0   
#define TEMP_NORMAL_MAX     22.0   
#define TEMP_HIGH       28.0   // больше 28 - повышенная

// Диапазоны влажности
#define HUM_LOW         30.0   // меньше 30 - пониженная
#define HUM_NORMAL_MIN      45.0   
#define HUM_NORMAL_MAX      60.0   
#define HUM_HIGH        70.0   // больше 70 - повышенная

sensor_status_t get_sensor_status(float value, float low_max, float normal_min, 
                                   float normal_max, float high_min);

static inline sensor_status_t get_temperature_status(float temp) {
    return get_sensor_status(temp, TEMP_LOW, TEMP_NORMAL_MIN, TEMP_NORMAL_MAX, TEMP_HIGH);
}

static inline sensor_status_t get_humidity_status(float hum) {
    return get_sensor_status(hum, HUM_LOW, HUM_NORMAL_MIN, HUM_NORMAL_MAX, HUM_HIGH);
}

// Функция для преобразования в строку
const char* sensor_status_to_string(sensor_status_t status);

#endif