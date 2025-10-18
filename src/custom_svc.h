
// src/custom_svc.h
#pragma once
#include <zephyr/bluetooth/conn.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Returns true if the client enabled CCCD for TX notifications */
bool custom_svc_is_tx_notify_enabled(void);

/* Send a small periodic notify payload ("tick" counter) on TX characteristic */
void custom_svc_notify_tick(struct bt_conn *conn);

#ifdef __cplusplus
}
#endif
