// src/main.c
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/bluetooth/hci.h>
#include <zephyr/bluetooth/conn.h>
#include <zephyr/settings/settings.h>
#include "custom_svc.h"

LOG_MODULE_REGISTER(app, LOG_LEVEL_INF);

static struct bt_conn *g_conn;
static struct k_work_delayable tx_work;
static struct k_work restart_adv_work;

/* Advertising configuration macros - in flash, zero RAM cost */
#define ADV_INTERVAL_MIN    0x0140  // 200ms  
#define ADV_INTERVAL_MAX    0x0190  // 250ms
#define ADV_OPTIONS         (BT_LE_ADV_OPT_CONN | BT_LE_ADV_OPT_USE_NAME)

static const struct bt_data ad[] = {
    BT_DATA_BYTES(BT_DATA_FLAGS, (BT_LE_AD_GENERAL | BT_LE_AD_NO_BREDR)),
};

/* Connection parameter update callback */
static void le_param_updated(struct bt_conn *conn, uint16_t interval,
                           uint16_t latency, uint16_t timeout) {
    LOG_INF("Connection parameters updated: interval=%u, latency=%u, timeout=%u",
            interval, latency, timeout);
}

/* Connection callbacks - simplified, no aggressive parameter updates */
static void connected(struct bt_conn *conn, uint8_t err) {
    if (err) {
        LOG_ERR("Connect failed (%u)", err);
        return;
    }
    g_conn = bt_conn_ref(conn);
    
    char addr[BT_ADDR_LE_STR_LEN];
    bt_addr_le_to_str(bt_conn_get_dst(conn), addr, sizeof(addr));
    LOG_INF("Connected to %s - keeping default parameters", addr);

    /* Don't force parameter update - let it use default parameters */
    /* Start TX notifications after a very long delay to ensure stability */
    k_work_schedule(&tx_work, K_SECONDS(60)); // Much longer delay
}

/* Work handler to safely restart advertising with longer intervals */
static void restart_adv_worker(struct k_work *work) {
    /* Add delay before restarting advertising to avoid conflicts */
    k_sleep(K_MSEC(500));
    
    /* Create advertising parameters on stack using macros */
    struct bt_le_adv_param adv_param_local = {
        .id = BT_ID_DEFAULT,
        .options = ADV_OPTIONS,
        .interval_min = ADV_INTERVAL_MIN,
        .interval_max = ADV_INTERVAL_MAX,
    };
    
    int rc = bt_le_adv_start(&adv_param_local, ad, ARRAY_SIZE(ad), NULL, 0);
    if (rc) {
        LOG_ERR("Restart advertising failed: %d", rc);
    } else {
        LOG_INF("Advertising restarted after disconnect");
    }
}

static void disconnected(struct bt_conn *conn, uint8_t reason) {
    char addr[BT_ADDR_LE_STR_LEN];
    bt_addr_le_to_str(bt_conn_get_dst(conn), addr, sizeof(addr));
    LOG_WRN("Disconnected from %s (reason: 0x%02x)", addr, reason);
    
    if (g_conn) {
        bt_conn_unref(g_conn);
        g_conn = NULL;
    }
    /* Stop TX work */
    k_work_cancel_delayable(&tx_work);
    
    /* Schedule restart advertising via work queue */
    k_work_submit(&restart_adv_work);
}

BT_CONN_CB_DEFINE(conn_cb) = {
    .connected = connected,
    .disconnected = disconnected,
    .le_param_updated = le_param_updated,
};

/* Periodic TX notifier - with very long interval */
static void tx_worker(struct k_work *work) {
    (void)work;
    
    if (!g_conn) {
        LOG_DBG("No connection, stopping TX worker");
        return;
    }
    
    if (!custom_svc_is_tx_notify_enabled()) {
        LOG_DBG("TX notifications not enabled by client, waiting...");
        /* Reschedule with long interval when CCCD not enabled */
        k_work_schedule(&tx_work, K_SECONDS(30));
        return;
    }
    
    custom_svc_notify_tick(g_conn);
    
    /* Very long interval to minimize connection load */
    k_work_schedule(&tx_work, K_SECONDS(60)); // Even longer interval
}

static void bt_ready(int err) {
    if (err) {
        LOG_ERR("Bluetooth init failed: %d", err);
        return;
    }
    LOG_INF("Bluetooth ready");
    
    /* Load persisted settings */
    int rc = settings_load();
    if (rc) {
        LOG_WRN("settings_load: %d", rc);
    }

    /* Create advertising parameters on stack using macros */
    struct bt_le_adv_param adv_param_local = {
        .id = BT_ID_DEFAULT,
        .options = ADV_OPTIONS,
        .interval_min = ADV_INTERVAL_MIN,
        .interval_max = ADV_INTERVAL_MAX,
    };

    rc = bt_le_adv_start(&adv_param_local, ad, ARRAY_SIZE(ad), NULL, 0);
    if (rc) {
        LOG_ERR("Advertising start failed: %d", rc);
    } else {
        LOG_INF("Advertising started");
    }
}

int main(void) 
{
    LOG_INF("Boot");
    k_work_init_delayable(&tx_work, tx_worker);
    k_work_init(&restart_adv_work, restart_adv_worker);
    
    int err = bt_enable(bt_ready);
    if (err) {
        LOG_ERR("bt_enable: %d", err);
    }
    
    while(1) {
        k_sleep(K_SECONDS(1));
    }
}
