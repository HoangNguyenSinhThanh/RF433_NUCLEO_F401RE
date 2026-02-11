#ifndef RF433_RX_H
#define RF433_RX_H

#include <stdint.h>
#include "protocol.h"

void rf433_rx_init(void);

// Hàm để main hoặc các thread khác lấy dữ liệu ra
int rf433_get_packet(struct rf433_packet *packet);

#endif