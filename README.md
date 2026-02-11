rf433_project/
├── CMakeLists.txt          # Khai báo project và các file nguồn
├── prj.conf                # Cấu hình các tính năng của Kernel (GPIO, PWM, C++,...)
├── app.overlay             # Định nghĩa chân cắm cho NUCLEO-F401RE
└── src/
    ├── main.c              # Luồng chính của ứng dụng
    ├── rf433_tx.c          # Logic gửi dữ liệu (Preamble, Bit-banging)
    ├── rf433_tx.h
    ├── rf433_rx.c          # Logic nhận và giải mã (ISR, State Machine)
    ├── rf433_rx.h
    └── protocol.h          # Định nghĩa cấu trúc Packet chung cho cả TX và RX


Đây là project Zephyr