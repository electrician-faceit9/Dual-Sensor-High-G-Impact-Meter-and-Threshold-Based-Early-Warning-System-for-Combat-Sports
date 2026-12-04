#pragma once
#include <stdint.h>
#include "esp_idf_version.h"
typedef int esp_err_t;
#define ESP_OK 0
typedef enum { ESP_NOW_SEND_SUCCESS = 0, ESP_NOW_SEND_FAIL } esp_now_send_status_t;
typedef struct { uint8_t des_addr[6]; } wifi_tx_info_t;
typedef struct { uint8_t *src_addr; } esp_now_recv_info_t;
typedef struct { uint8_t peer_addr[6]; uint8_t channel; int ifidx; bool encrypt; } esp_now_peer_info_t;
typedef void (*esp_now_send_cb_t)(const wifi_tx_info_t*, esp_now_send_status_t);
typedef void (*esp_now_recv_cb_t)(const esp_now_recv_info_t*, const uint8_t*, int);
esp_err_t esp_now_init(); esp_err_t esp_now_register_send_cb(esp_now_send_cb_t); esp_err_t esp_now_register_recv_cb(esp_now_recv_cb_t);
esp_err_t esp_now_add_peer(const esp_now_peer_info_t*); esp_err_t esp_now_send(const uint8_t*, const uint8_t*, size_t);
