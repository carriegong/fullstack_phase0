/*
 * SPDX-FileCopyrightText: 2010-2022 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: CC0-1.0
 */

#include "common.h"
#include "mic.h"
#include "battery.h"
#include "esp_adc/adc_oneshot.h"
#include "nvs_flash.h"
#include "ble.h"

adc_oneshot_unit_handle_t adc_handle;
adc_cali_handle_t adc_cali_handle;

QueueHandle_t battery_queue = NULL;

void adc_init(void)
{
    adc_oneshot_unit_init_cfg_t init_config = {
        .unit_id = ADC_UNIT_1,
    };

    ESP_ERROR_CHECK(
        adc_oneshot_new_unit(&init_config, &adc_handle)
    );

    adc_oneshot_chan_cfg_t channel_config = {
        .atten = ADC_ATTEN_DB_12,
        .bitwidth = ADC_BITWIDTH_DEFAULT,
    };

    // Battery: GPIO3
    ESP_ERROR_CHECK(adc_oneshot_config_channel(
        adc_handle, ADC_CHANNEL_3, &channel_config
    ));

    // Microphone: GPIO4
    ESP_ERROR_CHECK(adc_oneshot_config_channel(
        adc_handle, ADC_CHANNEL_4, &channel_config
    ));

    adc_cali_curve_fitting_config_t cali_config = {
    .unit_id = ADC_UNIT_1,
    .chan = ADC_CHANNEL_3,
    .atten = ADC_ATTEN_DB_12,
    .bitwidth = ADC_BITWIDTH_DEFAULT,
};

    ESP_ERROR_CHECK(
        adc_cali_create_scheme_curve_fitting(
            &cali_config,
            &adc_cali_handle
        )
    );
}

void app_main(void)
{
    esp_err_t ret = nvs_flash_init();

    if (ret == ESP_ERR_NVS_NO_FREE_PAGES ||
        ret == ESP_ERR_NVS_NEW_VERSION_FOUND)
    {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }

    ESP_ERROR_CHECK(ret);

    battery_queue = xQueueCreate(1, sizeof(battery_update_t));
    ESP_ERROR_CHECK(battery_queue != NULL ? ESP_OK : ESP_ERR_NO_MEM);

    // battery and mic init
    adc_init();

    // Start Bluetooth
    ble_init();

    xTaskCreate(mic_task, "MIC", 2048, NULL, 5, NULL);
    xTaskCreate(battery_task, "BATTERY", 2048, NULL, 3, NULL);
    xTaskCreate(ble_tx_task, "BLE", 2048, NULL, 4, NULL);
}
