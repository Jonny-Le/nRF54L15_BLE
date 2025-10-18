// src/custom_svc.c
#include "custom_svc.h"
#include <string.h>
#include <zephyr/logging/log.h>
#include <zephyr/bluetooth/gatt.h>

LOG_MODULE_REGISTER(custom, LOG_LEVEL_INF);

/* --- Minimal Nordic UART Service (NUS) --- */
#define UUID_SVC  BT_UUID_128_ENCODE(0x6E400001, 0xB5A3, 0xF393, 0xE0A9, 0xE50E24DCCA9E)
#define UUID_RX   BT_UUID_128_ENCODE(0x6E400002, 0xB5A3, 0xF393, 0xE0A9, 0xE50E24DCCA9E)
#define UUID_TX   BT_UUID_128_ENCODE(0x6E400003, 0xB5A3, 0xF393, 0xE0A9, 0xE50E24DCCA9E)

static struct bt_uuid_128 svc_uuid = BT_UUID_INIT_128(UUID_SVC);
static struct bt_uuid_128 rx_uuid  = BT_UUID_INIT_128(UUID_RX);
static struct bt_uuid_128 tx_uuid  = BT_UUID_INIT_128(UUID_TX);

static bool tx_notify_enabled;
static const struct bt_gatt_attr *tx_attr;

/* TX read with better error handling */
static ssize_t tx_read(struct bt_conn *c, const struct bt_gatt_attr *a,
                       void *buf, uint16_t len, uint16_t off) {
    if (!c || !a || !buf) {
        LOG_WRN("Invalid parameters in tx_read");
        return BT_GATT_ERR(BT_ATT_ERR_INVALID_HANDLE);
    }
    
    LOG_DBG("Client reading TX characteristic");
    const char *msg = "ready";
    return bt_gatt_attr_read(c, a, buf, len, off, msg, strlen(msg));
}

static void tx_ccc_changed(const struct bt_gatt_attr *a, uint16_t value) {
    if (!a) {
        LOG_WRN("Invalid attribute in CCC change");
        return;
    }
    
    tx_notify_enabled = (value == BT_GATT_CCC_NOTIFY);
    LOG_INF("TX CCCD changed to: 0x%04x (notify %s)", value, tx_notify_enabled ? "ON" : "OFF");
}

/* RX write with better validation */
static ssize_t rx_write(struct bt_conn *c, const struct bt_gatt_attr *a,
                        const void *buf, uint16_t len, uint16_t off, uint8_t flags) {
    
    if (!c || !a || !buf) {
        LOG_WRN("Invalid parameters in rx_write");
        return BT_GATT_ERR(BT_ATT_ERR_INVALID_HANDLE);
    }
    
    if (off) {
        LOG_WRN("Non-zero offset not supported: %u", off);
        return BT_GATT_ERR(BT_ATT_ERR_INVALID_OFFSET);
    }
    
    if (len > 244) { // Reasonable limit
        LOG_WRN("Write length too large: %u", len);
        return BT_GATT_ERR(BT_ATT_ERR_INVALID_ATTRIBUTE_LEN);
    }
    
    LOG_INF("RX data received: %u bytes", len);
    
    // Add some basic data processing/validation if needed
    if (len > 0) {
        const uint8_t *data = (const uint8_t *)buf;
        LOG_INF("First byte: 0x%02x", data[0]);
    }
    
    return len;
}

/* Minimal GATT table - Nordic UART Service with better error handling */
BT_GATT_SERVICE_DEFINE(custom_svc,
    BT_GATT_PRIMARY_SERVICE(&svc_uuid),

    /* RX Characteristic: Write Without Response */
    BT_GATT_CHARACTERISTIC(&rx_uuid.uuid,
        BT_GATT_CHRC_WRITE_WITHOUT_RESP,
        BT_GATT_PERM_WRITE, NULL, rx_write, NULL),

    /* TX Characteristic: Notify + Read */
    BT_GATT_CHARACTERISTIC(&tx_uuid.uuid,
        BT_GATT_CHRC_NOTIFY | BT_GATT_CHRC_READ,
        BT_GATT_PERM_READ, tx_read, NULL, NULL),
    BT_GATT_CCC(tx_ccc_changed, BT_GATT_PERM_READ | BT_GATT_PERM_WRITE)
);

static uint32_t tick_counter;

bool custom_svc_is_tx_notify_enabled(void) {
    return tx_notify_enabled;
}

void custom_svc_notify_tick(struct bt_conn *conn) {
    if (!tx_notify_enabled || !conn) {
        LOG_DBG("Notification not enabled or no connection");
        return;
    }
    
    // Check connection state before sending
    if (bt_conn_get_info(conn, NULL) != 0) {
        LOG_WRN("Invalid connection state, skipping notification");
        return;
    }
    
    char tick_msg[32];
    int len = snprintf(tick_msg, sizeof(tick_msg), "TICK %u", tick_counter);
    
    /* Find TX characteristic attribute */
    if (!tx_attr) {
        tx_attr = bt_gatt_find_by_uuid(custom_svc.attrs, custom_svc.attr_count, &tx_uuid.uuid);
        if (!tx_attr) {
            LOG_ERR("TX attribute not found");
            return;
        }
    }
    
    int rc = bt_gatt_notify(conn, tx_attr, tick_msg, len);
    if (rc) {
        if (rc == -ENOTCONN) {
            LOG_WRN("Connection lost during notification");
        } else {
            LOG_ERR("Failed to send notification: %d", rc);
        }
    } else {
        LOG_DBG("Sent notification: TICK %u", tick_counter);
    }
    tick_counter++;
}
