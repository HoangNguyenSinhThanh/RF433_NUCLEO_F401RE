#ifndef RF433_TX_H
#define RF433_TX_H

#include <stdint.h>

void rf433_tx_init(void);
void rf433_send_packet(uint8_t *data, uint8_t len);

#endif