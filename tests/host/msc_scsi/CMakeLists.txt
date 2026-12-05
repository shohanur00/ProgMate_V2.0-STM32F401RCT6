cmake_minimum_required(VERSION 3.16)
project(ProgMateMscScsiHostTests C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

add_executable(test_msc_scsi
    test_msc_scsi.c
    ../../../Drivers/usb/class/msc/msc_scsi.c
    ../../../Drivers/storage/storage.c
    ../../../Drivers/storage/ram/storage_ram.c
)

enable_testing()
add_test(NAME msc_scsi_tests COMMAND test_msc_scsi)
