#include "battery.h"
#include "esp_adc/adc_oneshot.h"
#include "common.h"
#include "driver/gpio.h"

extern adc_oneshot_unit_handle_t adc_handle;
extern adc_cali_curve_fitting_config_t cali_config; 
extern adc_cali_handle_t adc_cali_handle;

static TaskHandle_t charge_task_handle = NULL;

static void IRAM_ATTR charge_stat_isr(void *arg)
{
    BaseType_t higher_priority_task_woken = pdFALSE;

    vTaskNotifyGiveFromISR(
        charge_task_handle,
        &higher_priority_task_woken
    );

    portYIELD_FROM_ISR();
}

static void calculate_battery_percentage(int adc_mv)
{
    adc_mv = adc_mv * 2; //there is a 100k voltage divider so we need to muliply 2

    int battery_percent = (adc_mv - 3200) * 100 / (4200 - 3200);

    if (battery_percent > 100) battery_percent = 100;
    if (battery_percent < 0) battery_percent = 0;

    printf("Battery: %d percent \n", battery_percent);
}

static void charging_io_init(void)
{
    gpio_config_t io_conf = {
        .pin_bit_mask = (1ULL << GPIO_NUM_1),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_ANYEDGE
    };

    gpio_config(&io_conf);

    // Install ISR service
    gpio_install_isr_service(0);

    // Register ISR handler for GPIO1
    gpio_isr_handler_add(
        GPIO_NUM_1,
        charge_stat_isr,
        NULL
    );

    // Enable interrupts on both edges
    gpio_set_intr_type(GPIO_NUM_1, GPIO_INTR_ANYEDGE);

}

void battery_task(void *pvParameters)
{
    int batt_adc_mv = 0;
    charging_io_init();

    while(1)
    {
        if (ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(15000)) > 0)
        {
            // Interrupt occurred
            int stat = gpio_get_level(GPIO_NUM_1);

            if (stat == 0)
            {
                printf("charging\n");
                // Charging
            }
            else
            {
                printf("charging complete\n");
                // Charging complete / standby
            }
        }

        //take one calibrated adc battery reading
        ESP_ERROR_CHECK(adc_oneshot_get_calibrated_result(adc_handle, 
                adc_cali_handle, ADC_CHANNEL_3, &batt_adc_mv)
        );

        calculate_battery_percentage(batt_adc_mv);

    }
}