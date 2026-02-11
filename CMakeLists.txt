cmake_minimum_required(VERSION 3.20.0)

# 1. Tìm gói Zephyr
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})

# 2. Đặt tên project
project(rf433)

# 3. Thêm tất cả các file nguồn (.c) vào ứng dụng
# Lưu ý: Không cần thêm file .h vào đây, nhưng các file .c phải có đủ
target_sources(app PRIVATE 
    src/main.c 
    src/rf433_tx.c 
    src/rf433_rx.c
)

# 4. Khai báo thư mục chứa file header (.h)
# Dòng này giúp bạn có thể #include "protocol.h" mà không bị lỗi "file not found"
target_include_directories(app PRIVATE src)