// SPDX-License-Identifier: GPL-2.0-or-later
// Diagnostic only (Issue #27): log stored BLE bonds against ZMK profile slots and every
// incoming connection. Compiled only when ZMK_USB_LOGGING is enabled (see CMakeLists.txt).

#include <zephyr/kernel.h>
#include <zephyr/init.h>
#include <zephyr/logging/log.h>
#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/bluetooth/addr.h>
#include <zephyr/bluetooth/conn.h>
#include <zmk/ble.h>

LOG_MODULE_REGISTER(diag_bonds, LOG_LEVEL_INF);

static void bond_cb(const struct bt_bond_info *info, void *user_data) {
    int *n = user_data;
    char addr[BT_ADDR_LE_STR_LEN];

    bt_addr_le_to_str(&info->addr, addr, sizeof(addr));
#if IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
    LOG_INF("DIAG bond[%d] %s profile_slot=%d", *n, addr, zmk_ble_profile_index(&info->addr));
#else
    LOG_INF("DIAG bond[%d] %s", *n, addr);
#endif
    (*n)++;
}

static void dump_bonds(const char *why) {
    int n = 0;

#if IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
    LOG_INF("DIAG --- %s: active_profile=%d", why, zmk_ble_active_profile_index());
    for (int i = 0; i < ZMK_BLE_PROFILE_COUNT; i++) {
        char addr[BT_ADDR_LE_STR_LEN];

        bt_addr_le_to_str(zmk_ble_profile_address(i), addr, sizeof(addr));
        LOG_INF("DIAG profile[%d] -> %s", i, addr);
    }
#else
    LOG_INF("DIAG --- %s (split peripheral, no host profiles)", why);
#endif
    bt_foreach_bond(BT_ID_DEFAULT, bond_cb, &n);
    LOG_INF("DIAG stored bonds: %d", n);
}

static void dump_work_handler(struct k_work *work) {
    dump_bonds("periodic");
    k_work_reschedule(k_work_delayable_from_work(work), K_SECONDS(30));
}

K_WORK_DELAYABLE_DEFINE(dump_work, dump_work_handler);

static void diag_connected(struct bt_conn *conn, uint8_t err) {
    struct bt_conn_info info;
    char src[BT_ADDR_LE_STR_LEN];
    char dst[BT_ADDR_LE_STR_LEN];
    char local[BT_ADDR_LE_STR_LEN];
    char remote[BT_ADDR_LE_STR_LEN];

    if (bt_conn_get_info(conn, &info) != 0 || info.type != BT_CONN_TYPE_LE) {
        return;
    }
    bt_addr_le_to_str(info.le.src, src, sizeof(src));
    bt_addr_le_to_str(info.le.dst, dst, sizeof(dst));
    bt_addr_le_to_str(info.le.local, local, sizeof(local));
    bt_addr_le_to_str(info.le.remote, remote, sizeof(remote));
    LOG_INF("DIAG connected err=%u role=%u src=%s dst=%s local=%s remote=%s", err, info.role, src,
            dst, local, remote);
    dump_bonds("on connect");
}

BT_CONN_CB_DEFINE(diag_conn_cb) = {
    .connected = diag_connected,
};

static int diag_init(void) {
    k_work_schedule(&dump_work, K_SECONDS(15));
    return 0;
}

SYS_INIT(diag_init, APPLICATION, CONFIG_APPLICATION_INIT_PRIORITY);
