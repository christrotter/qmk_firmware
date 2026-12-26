#pragma once
#include <stdbool.h>
#include <stdint.h>
typedef void (*slave_callback_t)(uint8_t in_len, const void *in_data, uint8_t out_len, void *out_data);
void transaction_register_rpc(int8_t id, slave_callback_t callback);
bool transaction_rpc_exec(int8_t id, uint8_t out_len, const void *out, uint8_t in_len, void *in);
