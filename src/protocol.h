#ifndef PROTOCOL_H
#define PROTOCOL_H

#include <stdint.h>

#define RF433_PREAMBLE     0xAA  // 10101010
#define RF433_START_SYMBOL 0xB5  // Mã bắt đầu riêng biệt
#define RF433_MAX_PAYLOAD  24

struct rf433_packet {
    uint8_t preamble;
    uint8_t start_symbol;
    uint8_t length;
    uint8_t payload[RF433_MAX_PAYLOAD];
    uint8_t checksum;
} __attribute__((packed));

#endif