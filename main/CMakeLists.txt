idf_component_register(SRCS "main.cpp" "../src/services/PilotService.cpp" "board_config.c" "lvgl_psram_alloc.c" "../src/ui/DesktopUi.cpp" "../src/ui/Arcade.cpp" "../src/ui/ArcadePlus.cpp" "../src/ui/ArcadeArt.cpp" "../src/ui/LabCommand.cpp" "../src/ui/SystemPanel.cpp" "../src/services/SystemVitals.cpp" "../src/services/BatteryMonitor.cpp" "../src/services/WakeEngine.cpp"
    "../src/services/WifiService.cpp" "../src/services/BoardAudio.cpp" "../src/services/RadioStream.cpp" "../src/services/RingCameraService.cpp"
    "../src/services/HttpTransport.cpp" "../src/services/AssistantRuntime.cpp" "../src/services/LabService.cpp" "../src/ui/RadioPanel.cpp"
    INCLUDE_DIRS "../include"
    PRIV_INCLUDE_DIRS "../legacy-s3/include/core"
    REQUIRES lvgl__lvgl esp_driver_jpeg esp_timer esp_system esp_app_format bootloader_support nvs_flash esp_wifi esp_netif esp_event esp_http_client esp_driver_tsens esp_adc esp_driver_i2c)
target_link_libraries(${COMPONENT_LIB} INTERFACE "-Wl,--wrap=esp_lv_adapter_register_touch" "-u lv_mem_init")
target_compile_features(${COMPONENT_LIB} PUBLIC cxx_std_17)
