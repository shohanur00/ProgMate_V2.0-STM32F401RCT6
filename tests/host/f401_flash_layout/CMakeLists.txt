cmake_minimum_required(VERSION 3.16)
project(test_f401_flash_layout C)

enable_testing()

add_executable(test_f401_flash_layout test_f401_flash_layout.c)
target_include_directories(test_f401_flash_layout PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/../../../Bootloader/flash
)
add_test(NAME f401_flash_layout COMMAND test_f401_flash_layout)
