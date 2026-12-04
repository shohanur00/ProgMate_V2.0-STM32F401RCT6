# Add sources to executable/library
target_sources(${PROJECT_NAME} PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/Src/syscall.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/Src/sysmem.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/Src/main.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/Src/startup_stm32f401xc.S"
    "${CMAKE_CURRENT_SOURCE_DIR}/CMSIS/system_stm32f4xx.c"

    "${CMAKE_CURRENT_SOURCE_DIR}/Drivers/target/target_registry.c"
)

configure_file("${CMAKE_CURRENT_SOURCE_DIR}/stm32f401xc_flash.ld" "${CMAKE_CURRENT_BINARY_DIR}" COPYONLY)

set_target_properties(${PROJECT_NAME} PROPERTIES LINK_DEPENDS "${CMAKE_CURRENT_BINARY_DIR}/stm32f401xc_flash.ld")
