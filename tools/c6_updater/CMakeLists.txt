cmake_minimum_required(VERSION 3.22)
set(IDF_TARGET esp32p4)
get_filename_component(PETEY_ROOT "${CMAKE_CURRENT_LIST_DIR}/../.." ABSOLUTE)
set(EXTRA_COMPONENT_DIRS
    "${PETEY_ROOT}/managed_components/espressif__esp_hosted"
    "${PETEY_ROOT}/managed_components/espressif__esp_wifi_remote")
set(COMPONENTS main)
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(petey_c6_updater)
