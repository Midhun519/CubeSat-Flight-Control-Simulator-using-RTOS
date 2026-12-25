cmake_minimum_required(VERSION 3.20.0)
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(cubesat_obc_ztest)

target_include_directories(app PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/../../src
)

target_sources(app PRIVATE
    src/main.c
    ../../src/protocol.c
    ../../src/virtual_bus.c
    ../../src/mission_sm.c
    ../../src/cmd_handler.c
    ../../src/fault_manager.c
)
