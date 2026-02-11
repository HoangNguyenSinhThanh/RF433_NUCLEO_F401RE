#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>
#include <string.h>

#include "rf433_tx.h"
#include "rf433_rx.h"
#include "protocol.h"

// Thread nhận dữ liệu để không làm nghẽn main
void rx_thread_entry(void *p1, void *p2, void *p3)
{
    struct rf433_packet received_pkt;
    // printk("RX Thread: Dang doi du lieu loopback...\n");

    while (1) {
        // Hàm này sẽ block thread cho đến khi co goi tin hop le trong Message Queue
        if (rf433_get_packet(&received_pkt) == 0) {
            // printk("\n- Start Symbol: 0x%02X", received_pkt.start_symbol);
            // printk("\n- Length: %d", received_pkt.length);
            
            // Đảm bảo payload kết thúc bằng ký tự null để in ra chuỗi
            char display_buf[RF433_MAX_PAYLOAD + 1];
            memcpy(display_buf, received_pkt.payload, received_pkt.length);
            display_buf[received_pkt.length] = '\0';
            
            printk("\nRX : %s", display_buf);
            // printk("\n- Checksum: 0x%02X\n", received_pkt.checksum);
        }
    }
}

// Định nghĩa thread nhận
K_THREAD_DEFINE(rx_tid, 1024, rx_thread_entry, NULL, NULL, NULL, 7, 0, 0);

int main(void)
{
    printk("Starting RF433 Loopback Test on NUCLEO-F401RE...\n");
    // printk("Hay noi day giua D7 (TX) va D2 (RX)\n");

    // Khởi tạo cả TX và RX
    rf433_tx_init();
    rf433_rx_init();

    uint8_t test_data[] = "Xin chao toi la Thanh";
    int count = 0;

    while (1) {
        printk("\nTX: Dang gui goi tin %d...", count++);
        
        // Gọi hàm gửi từ file rf433_tx.c
        rf433_send_packet(test_data, sizeof(test_data));

        // Nghỉ một chút để thread RX có thời gian xử lý và in ra màn hình
        k_sleep(K_MSEC(200));
    }

    return 0;
}