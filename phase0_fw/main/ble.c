
#include <stdio.h>
#include <string.h>

#include "esp_log.h"
#include "esp_err.h"

#include "nimble/nimble_port.h"
#include "nimble/nimble_port_freertos.h"

#include "host/ble_hs.h"
#include "host/ble_gatt.h"
#include "host/ble_uuid.h"
#include "host/ble_att.h"
#include "host/util/util.h"

#include "os/os_mbuf.h"

#include "services/gap/ble_svc_gap.h"
#include "services/gatt/ble_svc_gatt.h"

#include "ble.h"
#include "common.h"

static const char *TAG = "BLE";

static uint8_t own_addr_type;

static volatile uint16_t conn_handle = BLE_HS_CONN_HANDLE_NONE;
static volatile bool notify_enabled = false;

static uint16_t battery_chr_val_handle;

static battery_update_t latest_battery_update = {0};

static void start_advertising(void);


/* ---------------------------------------------------------
 * BATTERY CHARACTERISTIC
 * --------------------------------------------------------- */

static int battery_chr_access(
    uint16_t conn_handle,
    uint16_t attr_handle,
    struct ble_gatt_access_ctxt *ctxt,
    void *arg)
{
    if (ctxt->op == BLE_GATT_ACCESS_OP_READ_CHR)
    {
        uint8_t payload[4] = {
            latest_battery_update.voltage_mv & 0xFF,
            (latest_battery_update.voltage_mv >> 8) & 0xFF,
            latest_battery_update.percentage,
            latest_battery_update.charging
        };

        int rc = os_mbuf_append(
            ctxt->om,
            payload,
            sizeof(payload)
        );

        return (rc == 0) ? 0 : BLE_ATT_ERR_INSUFFICIENT_RES;
    }

    return BLE_ATT_ERR_UNLIKELY;
}


/* Characteristic UUID:
 * 7b6a0002-8e7d-4c2a-9f31-6d5a0b2c1000
 */

static const struct ble_gatt_chr_def battery_characteristics[] = {
    {
        .uuid = BLE_UUID128_DECLARE(
            0x00, 0x10, 0x2C, 0x0B,
            0x5A, 0x6D, 0x31, 0x9F,
            0x2A, 0x4C, 0x7D, 0x8E,
            0x02, 0x00, 0x6A, 0x7B
        ),
        .access_cb = battery_chr_access,
        .flags = BLE_GATT_CHR_F_READ | BLE_GATT_CHR_F_NOTIFY,
        .val_handle = &battery_chr_val_handle,
    },
    {0}
};


/* Service UUID:
 * 7b6a0001-8e7d-4c2a-9f31-6d5a0b2c1000
 */

static const struct ble_gatt_svc_def gatt_services[] = {
    {
        .type = BLE_GATT_SVC_TYPE_PRIMARY,

        .uuid = BLE_UUID128_DECLARE(
            0x00, 0x10, 0x2C, 0x0B,
            0x5A, 0x6D, 0x31, 0x9F,
            0x2A, 0x4C, 0x7D, 0x8E,
            0x01, 0x00, 0x6A, 0x7B
        ),

        .characteristics = battery_characteristics,
    },
    {0}
};


/* ---------------------------------------------------------
 * GAP EVENT HANDLER
 * --------------------------------------------------------- */

static int gap_event_handler(struct ble_gap_event *event, void *arg)
{
    switch (event->type)
    {
        case BLE_GAP_EVENT_CONNECT:

            if (event->connect.status == 0)
            {
                conn_handle = event->connect.conn_handle;
                notify_enabled = false;

                ESP_LOGI(TAG, "Connected!");
            }
            else
            {
                ESP_LOGI(TAG, "Connection failed; restarting advertising");
                start_advertising();
            }

            break;


        case BLE_GAP_EVENT_DISCONNECT:

            conn_handle = BLE_HS_CONN_HANDLE_NONE;
            notify_enabled = false;

            ESP_LOGI(TAG, "Disconnected; restarting advertising");

            start_advertising();

            break;


        case BLE_GAP_EVENT_SUBSCRIBE:

            if (event->subscribe.attr_handle == battery_chr_val_handle)
            {
                notify_enabled = event->subscribe.cur_notify;

                ESP_LOGI(
                    TAG,
                    "Battery notifications: %s",
                    notify_enabled ? "Enabled" : "Disabled"
                );
            }

            break;


        default:
            break;
    }

    return 0;
}


/* ---------------------------------------------------------
 * ADVERTISING
 * --------------------------------------------------------- */

static void start_advertising(void)
{
    struct ble_hs_adv_fields fields = {0};
    struct ble_gap_adv_params adv_params = {0};

    fields.flags = BLE_HS_ADV_F_DISC_GEN |
                   BLE_HS_ADV_F_BREDR_UNSUP;

    const char *name = ble_svc_gap_device_name();

    fields.name = (uint8_t *)name;
    fields.name_len = strlen(name);
    fields.name_is_complete = 1;

    int rc = ble_gap_adv_set_fields(&fields);

    if (rc != 0)
    {
        ESP_LOGE(TAG, "Advertising data error: %d", rc);
        return;
    }

    adv_params.conn_mode = BLE_GAP_CONN_MODE_UND;
    adv_params.disc_mode = BLE_GAP_DISC_MODE_GEN;

    rc = ble_gap_adv_start(
        own_addr_type,
        NULL,
        BLE_HS_FOREVER,
        &adv_params,
        gap_event_handler,
        NULL
    );

    if (rc == 0)
    {
        ESP_LOGI(TAG, "Advertising as LED_Flower");
    }
    else
    {
        ESP_LOGE(TAG, "Advertising start error: %d", rc);
    }
}


/* ---------------------------------------------------------
 * BLE SYNCHRONIZATION
 * --------------------------------------------------------- */

static void on_ble_sync(void)
{
    int rc = ble_hs_id_infer_auto(0, &own_addr_type);

    if (rc != 0)
    {
        ESP_LOGE(TAG, "Address inference failed: %d", rc);
        return;
    }

    start_advertising();
}


/* ---------------------------------------------------------
 * NIMBLE HOST TASK
 * --------------------------------------------------------- */

static void ble_host_task(void *param)
{
    ESP_LOGI(TAG, "BLE host task started");

    nimble_port_run();

    nimble_port_freertos_deinit();
}


/* ---------------------------------------------------------
 * BLE INITIALIZATION
 * --------------------------------------------------------- */

void ble_init(void)
{
    ESP_ERROR_CHECK(nimble_port_init());

    ble_svc_gap_init();
    ble_svc_gatt_init();

    ESP_ERROR_CHECK(
        ble_svc_gap_device_name_set("LED_Flower")
    );

    int rc = ble_gatts_count_cfg(gatt_services);

    if (rc != 0)
    {
        ESP_LOGE(TAG, "GATT count configuration failed: %d", rc);
        return;
    }

    rc = ble_gatts_add_svcs(gatt_services);

    if (rc != 0)
    {
        ESP_LOGE(TAG, "GATT service registration failed: %d", rc);
        return;
    }

    ble_hs_cfg.sync_cb = on_ble_sync;

    nimble_port_freertos_init(ble_host_task);
}


/* ---------------------------------------------------------
 * BATTERY BLE TRANSMISSION TASK
 * --------------------------------------------------------- */

void ble_tx_task(void *pvParameters)
{
    battery_update_t update;

    while (1)
    {
        if (xQueueReceive(
                battery_queue,
                &update,
                portMAX_DELAY) == pdTRUE)
        {
            latest_battery_update = update;

            ESP_LOGI(
                TAG,
                "Battery: %d mV | %d%% | Charging: %d",
                update.voltage_mv,
                update.percentage,
                update.charging
            );

            if (conn_handle != BLE_HS_CONN_HANDLE_NONE &&
                notify_enabled)
            {
                uint8_t payload[4] = {
                    update.voltage_mv & 0xFF,
                    (update.voltage_mv >> 8) & 0xFF,
                    update.percentage,
                    update.charging
                };

                struct os_mbuf *om = ble_hs_mbuf_from_flat(
                    payload,
                    sizeof(payload)
                );

                if (om != NULL)
                {
                    int rc = ble_gatts_notify_custom(
                        conn_handle,
                        battery_chr_val_handle,
                        om
                    );

                    if (rc != 0)
                    {
                        ESP_LOGE(TAG, "BLE notify failed: %d", rc);
                    }
                    else
                    {
                        ESP_LOGI(TAG, "Battery notification sent");
                    }
                }
                else
                {
                    ESP_LOGE(TAG, "Failed to allocate BLE notification buffer");
                }
            }
        }
    }
}
