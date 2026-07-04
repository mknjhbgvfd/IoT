#ifndef WIFI_H
#define WIFI_H

#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"

// Публичная функция: ждёт, пока Wi‑Fi получит IP
void wifi_wait_connected(void);

// Глобальная группа событий, чтобы другие модули могли её использовать
extern EventGroupHandle_t wifi_event_group;
#define WIFI_CONNECTED_BIT   BIT0

// Инициализация и запуск Wi-Fi
void wifi_init_and_start(void);

#endif