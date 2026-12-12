idf_component_register(
    SRCS
        "main.c" "board.c" "app.c" "battery.c" "brake.c" "debug.c"
        "flash_store.c" "flash_records.c" "fluid.c" "fluid_demo.c" "glyph_store.c"
        "ht16d33a.c" "imu_selftest.c" "key.c" "led_matrix.c" "led_show.c"
        "lsm6ds3trc.c" "power.c" "scene_frame.c" "scene_still.c" "scene_text.c"
        "vcmd.c" "vofa.c"
        "wireless_link.c" "wireless_wifi.c" "wireless_ble.c"
    INCLUDE_DIRS "."
    PRIV_REQUIRES
        esp_adc esp_driver_gpio esp_driver_spi esp_driver_usb_serial_jtag
        esp_hw_support esp_partition esp_timer
        bt esp_event esp_http_server esp_netif esp_wifi nvs_flash
)

if(CONFIG_FLUID_DIAGNOSTIC_BENCH)
    target_sources(${COMPONENT_LIB} PRIVATE "fluid_benchmark.c")
endif()

if(CONFIG_FLUID_WIFI_IMAGES)
    idf_build_get_property(idf_python PYTHON)
    set(studio_html "${CMAKE_CURRENT_SOURCE_DIR}/../pc/studio.html")
    set(studio_gzip "${CMAKE_CURRENT_BINARY_DIR}/studio_html.gz")
    add_custom_command(
        OUTPUT "${studio_gzip}"
        COMMAND "${idf_python}" -c
            "import gzip, pathlib, sys; pathlib.Path(sys.argv[2]).write_bytes(gzip.compress(pathlib.Path(sys.argv[1]).read_bytes(), mtime=0))"
            "${studio_html}" "${studio_gzip}"
        DEPENDS "${studio_html}"
        VERBATIM
    )
    target_add_binary_data(${COMPONENT_LIB} "${studio_gzip}" BINARY RENAME_TO studio_gzip)
endif()
