idf_component_register(SRCS "main.cpp" INCLUDE_DIRS "${PETEY_ROOT}/include"
    REQUIRES esp_wifi esp_netif esp_event nvs_flash esp_app_format bootloader_support espressif__esp_hosted espressif__esp_wifi_remote)
target_compile_features(${COMPONENT_LIB} PUBLIC cxx_std_17)
target_compile_definitions(${COMPONENT_LIB} PRIVATE PETEY_C6_MAINTENANCE=1)
target_add_binary_data(${COMPONENT_LIB} "${PETEY_C6_IMAGE}" BINARY RENAME_TO petey_c6_image)
