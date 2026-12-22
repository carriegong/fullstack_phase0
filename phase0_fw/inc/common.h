#ifndef COMMON_H
#define COMMON_H

#include <stdio.h>
#include <inttypes.h>

#include "sdkconfig.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"

#define MINUTE 60 * 1000

extern QueueHandle_t battery_queue;

typedef struct
{
    uint16_t voltage_mv;
    uint8_t percentage;
    uint8_t charging;
} battery_update_t;

#endif