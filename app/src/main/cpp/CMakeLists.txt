cmake_minimum_required(VERSION 3.10.2)

project("quadrfsdr")

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_library(quadrf_sdr_jni SHARED
    native-lib.cpp
)

target_include_directories(quadrf_sdr_jni PRIVATE
    ${CMAKE_SOURCE_DIR}/libs/libusb/include/libusb-1.0
)

find_library(libusb_location
    NAMES usb-1.0
    PATHS ${CMAKE_SOURCE_DIR}/libs/libusb/lib
    NO_DEFAULT_PATH
)
if(NOT libusb_location)
    message(FATAL_ERROR "libusb not found at ${CMAKE_SOURCE_DIR}/libs/libusb/lib")
endif()
target_link_libraries(quadrf_sdr_jni
    ${libusb_location}
    log
)

find_library(log-lib log)
target_link_libraries(quadrf_sdr_jni ${log-lib})
