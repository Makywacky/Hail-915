// Bluetooth Low Energy link to the phone app. One phone at a time. The phone must enter the six digits this Hail shows once; after that both
// remember each other and the link is encrypted. Uses the ESP32's own functions, so it can be switched off completely before standby.
#pragma once
#include <Arduino.h>
#include <esp_bt.h>
#include <esp_bt_main.h>
#include <esp_gap_ble_api.h>
#include <esp_gatts_api.h>
#include <esp_gatt_common_api.h>
#include <freertos/stream_buffer.h>
struct Bt {
  static constexpr int MAXWRITE = 512; enum { SVC, RX_D, RX_V, TX_D, TX_V, TX_C, COUNT };
  volatile bool up = false, connected = false, subscribed = false, waiting = false, trusted = false; volatile int32_t code = -1;   // code: the six digits to show, -1 = none
  uint16_t h[COUNT] = {0}, conn = 0, mtu = 23; esp_gatt_if_t gif = 0; esp_bd_addr_t peer; StreamBufferHandle_t in = nullptr; char name[24] = "Hail"; uint32_t since = 0, sentAt = 0;
  volatile int rssi = 0; volatile bool far = false; bool plain = false, calm = false; int lost = 0, weak = 0, strong = 0; uint32_t askedAt = 0, changedAt = 0;      // far: the slow mode for long distances is on. lost: how often the connection broke right after asking for it
  static Bt*& self() { static Bt* s = nullptr; return s; }
  static uint8_t* uuid(uint8_t k) {     // 7d0a915k-6f1c-4c7e-9a43-2f1e5b9c7a10, lowest byte first
    static uint8_t u[3][16]; static const uint8_t b[16] = {0x10, 0x7a, 0x9c, 0x5b, 0x1e, 0x2f, 0x43, 0x9a, 0x7e, 0x4c, 0x1c, 0x6f, 0x50, 0x91, 0x0a, 0x7d}; memcpy(u[k], b, 16); u[k][12] += k; return u[k];
  }
  void advertise() {
    static esp_ble_adv_params_t p; memset(&p, 0, sizeof p); p.adv_int_min = 0x140; p.adv_int_max = 0x190; p.adv_type = ADV_TYPE_IND; p.own_addr_type = BLE_ADDR_TYPE_PUBLIC; p.channel_map = ADV_CHNL_ALL; p.adv_filter_policy = ADV_FILTER_ALLOW_SCAN_ANY_CON_ANY;    // every 0.2 to 0.25 s
    esp_ble_gap_start_advertising(&p);
  }
  static void gap(esp_gap_ble_cb_event_t e, esp_ble_gap_cb_param_t* p) {
    Bt& b = *self(); switch (e) {
      case ESP_GAP_BLE_SCAN_RSP_DATA_RAW_SET_COMPLETE_EVT: if (!b.connected) b.advertise(); break;
      case ESP_GAP_BLE_SEC_REQ_EVT: esp_ble_gap_security_rsp(p->ble_security.ble_req.bd_addr, true); break;
      case ESP_GAP_BLE_PASSKEY_NOTIF_EVT: b.code = p->ble_security.key_notif.passkey; break;
      case ESP_GAP_BLE_AUTH_CMPL_EVT: b.code = -1; b.trusted = p->ble_security.auth_cmpl.success; if (!b.trusted) esp_ble_gap_disconnect(p->ble_security.auth_cmpl.bd_addr); break;
      case ESP_GAP_BLE_READ_RSSI_COMPLETE_EVT: if (p->read_rssi_cmpl.status == ESP_BT_STATUS_SUCCESS) b.rssi = p->read_rssi_cmpl.rssi; break;
      case ESP_GAP_BLE_PHY_UPDATE_COMPLETE_EVT: if (p->phy_update.status == ESP_BT_STATUS_SUCCESS) b.far = p->phy_update.tx_phy == ESP_BLE_GAP_PHY_CODED; break;
      default: break;
    }
  }
  static void gatt(esp_gatts_cb_event_t e, esp_gatt_if_t g, esp_ble_gatts_cb_param_t* p) {
    Bt& b = *self(); static const uint16_t PRI = ESP_GATT_UUID_PRI_SERVICE, CHR = ESP_GATT_UUID_CHAR_DECLARE, CCC = ESP_GATT_UUID_CHAR_CLIENT_CONFIG; static uint8_t wr = ESP_GATT_CHAR_PROP_BIT_WRITE, in = ESP_GATT_CHAR_PROP_BIT_INDICATE, off[2] = {0, 0}, none = 0;
    switch (e) {
      case ESP_GATTS_REG_EVT: {
        b.gif = g; const uint16_t RE = ESP_GATT_PERM_READ, WE = ESP_GATT_PERM_WRITE_ENC_MITM, RM = ESP_GATT_PERM_READ_ENC_MITM;
        static esp_gatts_attr_db_t t[COUNT]; auto set = [](esp_gatts_attr_db_t& a, uint16_t ul, const uint8_t* u, uint16_t perm, uint16_t max, uint16_t len, uint8_t* v) { a.attr_control.auto_rsp = ESP_GATT_AUTO_RSP; a.att_desc = {ul, (uint8_t*)u, perm, max, len, v}; };
        set(t[SVC], 2, (const uint8_t*)&PRI, RE, 16, 16, uuid(0)); set(t[RX_D], 2, (const uint8_t*)&CHR, RE, 1, 1, &wr); set(t[RX_V], 16, uuid(1), WE, MAXWRITE, 1, &none);
        set(t[TX_D], 2, (const uint8_t*)&CHR, RE, 1, 1, &in); set(t[TX_V], 16, uuid(2), RM, MAXWRITE, 1, &none); set(t[TX_C], 2, (const uint8_t*)&CCC, RM | WE, 2, 2, off);
        esp_ble_gatts_create_attr_tab(t, g, COUNT, 0);
      } break;
      case ESP_GATTS_CREAT_ATTR_TAB_EVT: if (p->add_attr_tab.status == ESP_GATT_OK && p->add_attr_tab.num_handle == COUNT) { memcpy(b.h, p->add_attr_tab.handles, sizeof b.h); esp_ble_gatts_start_service(b.h[SVC]); } break;
      case ESP_GATTS_START_EVT: {
        uint8_t a[21] = {2, 1, 6, 17, 7}; memcpy(a + 5, uuid(0), 16); uint8_t s[31]; size_t n = strlen(b.name); s[0] = n + 1; s[1] = 9; memcpy(s + 2, b.name, n); esp_ble_gap_config_adv_data_raw(a, 21); esp_ble_gap_config_scan_rsp_data_raw(s, n + 2);
      } break;
      case ESP_GATTS_CONNECT_EVT: b.conn = p->connect.conn_id; memcpy(b.peer, p->connect.remote_bda, 6); b.mtu = 23; b.since = millis(); b.clear(); b.connected = true; break;
      case ESP_GATTS_DISCONNECT_EVT: if (b.changedAt && millis() - b.changedAt < 8000) b.lost++; b.clear(); if (b.up) b.advertise(); break;
      case ESP_GATTS_MTU_EVT: b.mtu = p->mtu.mtu; break;
      case ESP_GATTS_WRITE_EVT:
        if (p->write.is_prep) break;
        if (p->write.handle == b.h[TX_C] && p->write.len == 2) { b.subscribed = p->write.value[0] & 2; if (b.subscribed) b.trusted = true; }     // only allowed on a paired, encrypted link
        else if (p->write.handle == b.h[RX_V] && b.in) xStreamBufferSend(b.in, p->write.value, p->write.len, pdMS_TO_TICKS(500));
        break;
      case ESP_GATTS_CONF_EVT: b.waiting = false; break;
      default: break;
    }
  }
  void clear() { rssi = 0; far = plain = calm = false; weak = strong = 0; changedAt = 0; connected = false; subscribed = false; trusted = false; waiting = false; code = -1; }
  // btStart(), but between its signals the Bluetooth radio may sleep. Arduino leaves that off. The main crystal keeps its time, so a connection holds.
  static bool radioOn() {
    if (esp_bt_controller_get_status() == ESP_BT_CONTROLLER_STATUS_IDLE) {
      esp_bt_controller_config_t c = BT_CONTROLLER_INIT_CONFIG_DEFAULT(); c.sleep_mode = ESP_BT_SLEEP_MODE_1; c.sleep_clock = ESP_BT_SLEEP_CLOCK_MAIN_XTAL;
      if (esp_bt_controller_init(&c) != ESP_OK) return btStart();                                                          // then without
    }
    return btStart();
  }
  bool begin(const char* n) {
    if (up) return true; self() = this; strlcpy(name, n, sizeof name); if (!in) in = xStreamBufferCreate(4096, 1); if (!in || !radioOn()) return false;
    if (esp_bluedroid_init() != ESP_OK || esp_bluedroid_enable() != ESP_OK) return false;
    for (auto t : {ESP_BLE_PWR_TYPE_DEFAULT, ESP_BLE_PWR_TYPE_ADV, ESP_BLE_PWR_TYPE_CONN_HDL0}) esp_ble_tx_power_set(t, ESP_PWR_LVL_P15);      // four times the usual: the antenna sits close behind the screen
    esp_ble_gap_register_callback(gap); esp_ble_gatts_register_callback(gatt); esp_ble_gatt_set_local_mtu(517); esp_ble_gap_set_device_name(name);
    uint8_t auth = ESP_LE_AUTH_REQ_SC_MITM_BOND, io = ESP_IO_CAP_OUT, size = 16, keys = ESP_BLE_ENC_KEY_MASK | ESP_BLE_ID_KEY_MASK, only = ESP_BLE_ONLY_ACCEPT_SPECIFIED_AUTH_ENABLE;
    esp_ble_gap_set_security_param(ESP_BLE_SM_AUTHEN_REQ_MODE, &auth, 1); esp_ble_gap_set_security_param(ESP_BLE_SM_IOCAP_MODE, &io, 1); esp_ble_gap_set_security_param(ESP_BLE_SM_MAX_KEY_SIZE, &size, 1);
    esp_ble_gap_set_security_param(ESP_BLE_SM_SET_INIT_KEY, &keys, 1); esp_ble_gap_set_security_param(ESP_BLE_SM_SET_RSP_KEY, &keys, 1); esp_ble_gap_set_security_param(ESP_BLE_SM_ONLY_ACCEPT_SPECIFIED_SEC_AUTH, &only, 1);
    up = true; return esp_ble_gatts_app_register(0) == ESP_OK;
  }
  void end() { if (!up) return; up = false; if (connected) { drop(); for (int i = 0; i < 80 && connected; i++) delay(10); } clear();     // says goodbye, so that the phone knows at once
    esp_bluedroid_disable(); esp_bluedroid_deinit(); btStop(); if (in) xStreamBufferReset(in); }
  void drop() { if (connected) esp_ble_gap_disconnect(peer); }
  bool ready() { return connected && subscribed; }
  bool canSend() { if (waiting && millis() - sentAt > 5000) drop(); return ready() && !waiting; }                         // one piece at a time: the phone confirms each
  size_t room() { return min((int)mtu - 3, MAXWRITE); }
  void send(uint8_t* p, size_t n) { waiting = true; sentAt = millis(); if (esp_ble_gatts_send_indicate(gif, conn, h[TX_V], n, p, true) != ESP_OK) drop(); }
  size_t get(uint8_t* p, size_t max) { return in ? xStreamBufferReceive(in, p, max, 0) : 0; }
  void tick() { if (connected && !subscribed && millis() - since > 60000) { since = millis(); drop(); } reach(); }      // someone who never pairs does not keep the place
  // Bluetooth 5 has a mode that is eight times slower and is heard about twice as far. When the phone gets weak we ask for it, and leave it when the phone is
  // close again. A phone that does not know the mode says no.
  void reach() {
    if (!ready() || millis() - askedAt < 3000) return; askedAt = millis();
    if (!calm && millis() - since > 6000) {     // once the phone has asked for everything: the connection ends after 10 s of silence instead of the phone's usual 5, and with nothing to say the Hail listens only every 0.2 s
      calm = true; esp_ble_conn_update_params_t c = {}; memcpy(c.bda, peer, 6); c.min_int = 24; c.max_int = 40; c.latency = 3; c.timeout = 1000; esp_ble_gap_update_conn_params(&c);
    }
    int r = rssi; esp_ble_gap_read_rssi(peer); if (!r || r > 20) return;
    weak = r < -84 ? weak + 1 : 0; strong = r > -70 ? strong + 1 : 0; if (far && changedAt && millis() - changedAt > 20000) lost = 0;      // it works with this phone
    auto ask = [&](esp_ble_gap_phy_mask_t m) { esp_ble_gap_set_preferred_phy(peer, 0, m, m, m & ESP_BLE_GAP_PHY_CODED_PREF_MASK ? ESP_BLE_GAP_PHY_OPTIONS_PREF_S8_CODING : ESP_BLE_GAP_PHY_OPTIONS_NO_PREF); };
    if (plain) { plain = false; if (!far) ask(ESP_BLE_GAP_PHY_1M_PREF_MASK); }                                        // it said no. Then at least not the double speed that many phones choose, which is heard less far
    else if (!far && weak >= 2) { weak = -20; plain = true; if (lost < 2) { changedAt = mark(); ask(ESP_BLE_GAP_PHY_CODED_PREF_MASK); } }      // asks again after a minute
    else if (far && strong >= 3) { strong = 0; changedAt = 0; ask(ESP_BLE_GAP_PHY_1M_PREF_MASK); }
  }
  static uint32_t mark() { uint32_t t = millis(); return t ? t : 1; }
};
