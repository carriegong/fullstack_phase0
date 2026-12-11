#include "mic.h"
#include "esp_adc/adc_oneshot.h"
#include "common.h"

#define SILENCE 2238

extern adc_oneshot_unit_handle_t adc_handle;

void mic_task(void *pvParameters)
{
    int raw_value = 0;

    while (1)
    {
        esp_err_t result = adc_oneshot_read( adc_handle, ADC_CHANNEL_4, &raw_value);

        if (result == ESP_OK)
        {
           // printf("MIC ADC: %d\n", raw_value-SILENCE);
        }

        vTaskDelay(pdMS_TO_TICKS(10));
    }
}