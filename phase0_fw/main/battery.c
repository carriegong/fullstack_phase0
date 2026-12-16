#include "battery.h"
#include "esp_adc/adc_oneshot.h"
#include "common.h"
#include "driver/gpio.h"

extern adc_oneshot_unit_handle_t adc_handle;
extern adc_cali_curve_fitting_config_t cali_config;
extern adc_cali_handle_t adc_cali_handle;

static TaskHandle_t charge_task_handle = NULL;

// Battery percentage lookup table
typedef struct {
    int voltage_mv;
    int percentage;
} battery_level_t;

static const battery_level_t battery_table[] = {
    {4200, 100},
    {4150, 98},
    {4100, 95},
    {4000, 85},
    {3900, 70},
    {3800, 50},
    {3700, 30},
    {3600, 15},
    {3500, 5},
    {3300, 0}
};

// Smooth battery voltage between measurements
static int filtered_battery_mv = 0;


// Charging status interrupt
static void IRAM_ATTR charge_stat_isr(void *arg)
{
    BaseType_t higher_priority_task_woken = pdFALSE;

    vTaskNotifyGiveFromISR(
        charge_task_handle,
        &higher_priority_task_woken
    );

    portYIELD_FROM_ISR();
}


// Calculate battery percentage
// Input is actual battery voltage in mV
static int calculate_battery_percentage(int voltage_mv)
{
    const int count = sizeof(battery_table) / sizeof(battery_table[0]);

    if (voltage_mv >= battery_table[0].voltage_mv)
        return 100;

    if (voltage_mv <= battery_table[count - 1].voltage_mv)
        return 0;

    for (int i = 0; i < count - 1; i++)
    {
        if (voltage_mv <= battery_table[i].voltage_mv &&
            voltage_mv > battery_table[i + 1].voltage_mv)
        {
            int v1 = battery_table[i].voltage_mv;
            int v2 = battery_table[i + 1].voltage_mv;
            int p1 = battery_table[i].percentage;
            int p2 = battery_table[i + 1].percentage;

            return p1 + (voltage_mv - v1) * (p2 - p1) / (v2 - v1);
        }
    }

    return 0;
}


// Configure MCP73831 STAT pin
static void charging_io_init(void)
{
    gpio_config_t io_conf = {
        .pin_bit_mask = (1ULL << GPIO_NUM_1),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_ANYEDGE
    };

    ESP_ERROR_CHECK(gpio_config(&io_conf));

    ESP_ERROR_CHECK(gpio_install_isr_service(0));

    ESP_ERROR_CHECK(gpio_isr_handler_add(
        GPIO_NUM_1,
        charge_stat_isr,
        NULL
    ));

    ESP_ERROR_CHECK(gpio_set_intr_type(
        GPIO_NUM_1,
        GPIO_INTR_ANYEDGE
    ));
}


// Read and average 20 calibrated ADC measurements
static int read_battery_voltage(void)
{
    int sample_mv = 0;
    int total_mv = 0;

    for (int i = 0; i < 20; i++)
    {
        esp_err_t result = adc_oneshot_get_calibrated_result(
            adc_handle,
            adc_cali_handle,
            ADC_CHANNEL_3,
            &sample_mv
        );

        if (result != ESP_OK)
        {
            printf("BATTERY ADC read failed: %s",
                     esp_err_to_name(result));
            return -1;
        }

        total_mv += sample_mv;

        vTaskDelay(pdMS_TO_TICKS(5));
    }

    // Average voltage at ADC pin
    int average_adc_mv = total_mv / 20;

    // Compensate for 100k / 100k voltage divider
    int battery_mv = average_adc_mv * 2;

    return battery_mv;
}


// Battery task
void battery_task(void *pvParameters)
{
    // Get this task's handle for ISR notifications
    charge_task_handle = xTaskGetCurrentTaskHandle();

    charging_io_init();

    while (1)
    {
        // Check charging status notification
        if (ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(15000)) > 0)
        {
            int stat = gpio_get_level(GPIO_NUM_1);

            if (stat == 0)
            {
                printf("Charging\n");
            }
            else
            {
                printf("Charging complete\n");
            }
        }

        // Read battery voltage
        int battery_mv = read_battery_voltage();

        if (battery_mv < 0)
        {
            continue;
        }

        // First measurement initializes filter
        if (filtered_battery_mv == 0)
        {
            filtered_battery_mv = battery_mv;
        }
        else
        {
            // 90% previous reading, 10% new reading
            filtered_battery_mv =
                (filtered_battery_mv * 9 + battery_mv) / 10;
        }

        // Calculate percentage using filtered voltage
        int battery_percent =
            calculate_battery_percentage(filtered_battery_mv);

        printf("Battery: %d mV | %d%%\n",
               filtered_battery_mv,
               battery_percent);

            int stat = gpio_get_level(GPIO_NUM_1);

            if (stat == 0)
            {
                printf("Charging\n");
            }
            else
            {
                printf("Charging complete\n");
            }
    }
}
