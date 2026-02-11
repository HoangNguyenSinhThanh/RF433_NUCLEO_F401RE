#include <zephyr/kernel.h>
#include <zephyr/drivers/gpio.h>
#include <string.h> 
#include "rf433_tx.h"
#include "protocol.h"

// Lấy alias rf-tx từ Device Tree
static const struct gpio_dt_spec tx_spec = GPIO_DT_SPEC_GET(DT_ALIAS(rf_tx), gpios);

// --- Cấu hình Timing (Phải khớp với RX) ---
// T_DELAY = 400us
// Bit 0: High 400us, Low 400us
// Bit 1: High 800us, Low 400us
#define T_DELAY 400 

void rf433_tx_init(void) {
    if (!device_is_ready(tx_spec.port)) return;
    gpio_pin_configure_dt(&tx_spec, GPIO_OUTPUT_INACTIVE);
}

// Hàm gửi 1 bit vật lý
static void send_bit(bool bit) {
    if (bit) {
        // Bit 1: Xung rộng (2T High, 1T Low)
        gpio_pin_set_dt(&tx_spec, 1);
        k_busy_wait(T_DELAY * 2); // 800us High
        gpio_pin_set_dt(&tx_spec, 0);
        k_busy_wait(T_DELAY);     // 400us Low
    } else {
        // Bit 0: Xung hẹp (1T High, 1T Low)
        gpio_pin_set_dt(&tx_spec, 1);
        k_busy_wait(T_DELAY);     // 400us High
        gpio_pin_set_dt(&tx_spec, 0);
        k_busy_wait(T_DELAY);     // 400us Low
    }
}

// Hàm gửi 1 byte (MSB first)
static void send_byte(uint8_t byte) {
    for (int i = 0; i < 8; i++) {
        // Dịch bit từ trái sang phải: (10000000 -> 01000000...)
        send_bit((byte & 0x80) ? 1 : 0);
        byte <<= 1;
    }
}

void rf433_send_packet(uint8_t *data, uint8_t len) {
    if (len > RF433_MAX_PAYLOAD) len = RF433_MAX_PAYLOAD;

    // 1. Gửi Preamble (Mồi): Để RX ổn định mức tín hiệu (AGC)
    // Gửi 10101010 liên tục
    for (int i = 0; i < 16; i++) { // Gửi khoảng 16 bit mồi
        send_bit(i % 2);
    }

    // 2. Gửi SYNC PULSE (Quan trọng nhất!)
    // RX đang đợi một khoảng lặng > 3000us để reset trạng thái
    gpio_pin_set_dt(&tx_spec, 0);
    k_busy_wait(4000); // Kéo mức thấp trong 4ms (4000us)

    // 3. Gửi Start Symbol (0xB5)
    // Để báo cho RX biết dữ liệu bắt đầu từ đây
    send_byte(RF433_START_SYMBOL);

    // 4. Gửi Độ dài (Length)
    send_byte(len);

    // 5. Gửi Payload và tính Checksum
    uint8_t checksum = 0;
    for (uint8_t i = 0; i < len; i++) {
        send_byte(data[i]);
        checksum ^= data[i]; // XOR Checksum
    }

    // 6. Gửi Checksum
    send_byte(checksum);

    // 7. Kết thúc: Kéo về mức thấp để đảm bảo không bị treo mức cao
    gpio_pin_set_dt(&tx_spec, 0);
}