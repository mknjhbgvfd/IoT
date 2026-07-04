#include "config.h"

sensor_status_t get_sensor_status(float value, float low_max, float normal_min, 
                                   float normal_max, float high_min) {
    if (value <= low_max) return STATUS_LOW;
    if (value >= high_min) return STATUS_HIGH;
    return STATUS_NORMAL;
}

const char* sensor_status_to_string(sensor_status_t status) {
    switch(status) {
        case STATUS_LOW:    return "-";
        case STATUS_NORMAL: return "Ok";
        case STATUS_HIGH:   return "+";
        default:            return "";
    }
}