cmake_minimum_required(VERSION 3.16)

set(COMPONENTS main bsp nvs_flash esp_timer)

include($ENV{IDF_PATH}/tools/cmake/project.cmake)

project(IELTS-Leitner-Review)
