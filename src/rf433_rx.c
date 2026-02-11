#include <zephyr/kernel.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/sys/printk.h>
#include <string.h> // Dùng cho memcpy, memset

#include "rf433_rx.h"
#include "protocol.h"

// --- Cấu hình Timing dựa trên Log thực tế ---
#define T_UNIT      400   // 400us
#define TOLERANCE   100   // +/- 150us (Chấp nhận từ 250-550 cho bit 0)
#define SYNC_GAP    3000  // > 3000us là khoảng lặng báo hiệu gói mới

// --- Định nghĩa các trạng thái ---
typedef enum {
    RX_WAIT_SYNC,       // Đợi khoảng lặng để reset
    RX_WAIT_START,      // Đang dò tìm byte 0xB5 (Start Symbol)
    RX_WAIT_LEN,        // Đợi byte độ dài
    RX_READ_PAYLOAD,    // Đang đọc dữ liệu
    RX_READ_CHECKSUM    // Đợi byte checksum cuối cùng
} rx_state_t;

// --- Biến toàn cục (Static) ---
static const struct gpio_dt_spec rx_spec = GPIO_DT_SPEC_GET(DT_ALIAS(rf_rx), gpios);
static struct gpio_callback rx_cb_data;

// Queue để đẩy gói tin ra cho main xử lý
K_MSGQ_DEFINE(rf_rx_msgq, sizeof(struct rf433_packet), 10, 4);

// Biến trạng thái
static rx_state_t state = RX_WAIT_SYNC;
static uint32_t last_cycle = 0;
static uint8_t  rx_byte = 0;      // Byte đang lắp ghép dở
static uint8_t  bit_cnt = 0;      // Đếm số bit đã nhận trong byte
static uint8_t  payload_idx = 0;  // Vị trí đang ghi trong mảng payload

// Buffer tạm để lưu gói tin đang nhận
static struct rf433_packet temp_pkt;

// ----------------------------------------------------------------
// HÀM XỬ LÝ NGẮT (INTERRUPT SERVICE ROUTINE)
// ----------------------------------------------------------------
void rx_callback(const struct device *port, struct gpio_callback *cb, uint32_t pins)
{
    // 1. Đo thời gian trôi qua từ lần ngắt trước
    uint32_t now = k_cycle_get_32();
    uint32_t diff_cycles = now - last_cycle;
    uint32_t diff_us = (uint32_t)k_cyc_to_us_near32(diff_cycles);
    last_cycle = now;

    // 2. Lấy trạng thái hiện tại của chân RX
    int pin_val = gpio_pin_get_dt(&rx_spec);

    // ------------------------------------------------------------
    // LOGIC ĐỒNG BỘ: Nếu thấy khoảng lặng dài -> Reset về đầu
    // ------------------------------------------------------------
    if (diff_us > SYNC_GAP) {
        state = RX_WAIT_START;
        bit_cnt = 0;
        rx_byte = 0;
        // printk(" [SYNC] "); // Uncomment để debug nếu cần
        return;
    }

    // Chúng ta chỉ xử lý khi một xung MỨC CAO vừa kết thúc (tức là pin_val vừa xuống 0)
    // Vì log của bạn cho thấy độ rộng xung dương là mang thông tin (407/807)
    if (pin_val == 0) {
        
        // 3. Giải mã Bit (0 hoặc 1)
        int received_bit = -1;

        if (diff_us > (T_UNIT - TOLERANCE) && diff_us < (T_UNIT + TOLERANCE)) {
            received_bit = 0; // Xung ngắn ~400us
        } else if (diff_us > (T_UNIT * 2 - TOLERANCE) && diff_us < (T_UNIT * 2 + TOLERANCE)) {
            received_bit = 1; // Xung dài ~800us
        } else {
            // Xung rác (quá ngắn hoặc quá dài) -> Reset
            state = RX_WAIT_SYNC;
            return;
        }

        // 4. Máy trạng thái (State Machine)
        switch (state) {
            case RX_WAIT_START:
                // Dịch bit vào (Shift Left)
                rx_byte = (rx_byte << 1) | received_bit;
                
                // Kiểm tra xem byte vừa lắp có phải là 0xB5 không
                if (rx_byte == RF433_START_SYMBOL) {
                    state = RX_WAIT_LEN;
                    bit_cnt = 0;
                    rx_byte = 0;
                    temp_pkt.start_symbol = RF433_START_SYMBOL;
                }
                break;

            case RX_WAIT_LEN:
                rx_byte = (rx_byte << 1) | received_bit;
                bit_cnt++;
                if (bit_cnt == 8) {
                    temp_pkt.length = rx_byte;
                    
                    // Kiểm tra độ dài hợp lệ
                    if (temp_pkt.length > RF433_MAX_PAYLOAD || temp_pkt.length == 0) {
                        state = RX_WAIT_SYNC; // Sai độ dài -> Hủy
                    } else {
                        state = RX_READ_PAYLOAD;
                        payload_idx = 0;
                    }
                    bit_cnt = 0;
                    rx_byte = 0;
                }
                break;

            case RX_READ_PAYLOAD:
                rx_byte = (rx_byte << 1) | received_bit;
                bit_cnt++;
                if (bit_cnt == 8) {
                    temp_pkt.payload[payload_idx] = rx_byte;
                    payload_idx++;
                    
                    // Nếu đã đọc đủ số byte payload -> Chuyển sang đọc Checksum
                    if (payload_idx >= temp_pkt.length) {
                        state = RX_READ_CHECKSUM;
                    }
                    bit_cnt = 0;
                    rx_byte = 0;
                }
                break;

            case RX_READ_CHECKSUM:
                rx_byte = (rx_byte << 1) | received_bit;
                bit_cnt++;
                if (bit_cnt == 8) {
                    temp_pkt.checksum = rx_byte;

                    // 5. Tính toán và kiểm tra Checksum
                    uint8_t calc_crc = 0;
                    for (int i = 0; i < temp_pkt.length; i++) {
                        calc_crc ^= temp_pkt.payload[i];
                    }

                    if (calc_crc == temp_pkt.checksum) {
                        // Checksum đúng -> Đẩy vào Queue
                        k_msgq_put(&rf_rx_msgq, &temp_pkt, K_NO_WAIT);
                    } else {
                        // Checksum sai -> Có thể printk lỗi nếu muốn debug
                        // printk("CRC Err: Calc %02X != Recv %02X\n", calc_crc, temp_pkt.checksum);
                    }

                    // Đã xong gói tin, quay về chờ gói mới
                    state = RX_WAIT_SYNC;
                }
                break;
                
            default:
                state = RX_WAIT_SYNC;
                break;
        }
    }
}

// Hàm khởi tạo giữ nguyên như cũ
void rf433_rx_init(void) {
    if (!device_is_ready(rx_spec.port)) {
        printk("Error: RX device not ready\n");
        return;
    }
    gpio_pin_configure_dt(&rx_spec, GPIO_INPUT);
    gpio_pin_interrupt_configure_dt(&rx_spec, GPIO_INT_EDGE_BOTH);
    gpio_init_callback(&rx_cb_data, rx_callback, BIT(rx_spec.pin));
    gpio_add_callback(rx_spec.port, &rx_cb_data);
}

// Hàm lấy dữ liệu cho main
int rf433_get_packet(struct rf433_packet *packet) {
    return k_msgq_get(&rf_rx_msgq, packet, K_FOREVER);
}