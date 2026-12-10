idf_component_register(
    SRCS
        "main.c" "board.c" "app.c" "battery.c" "brake.c" "debug.c"
        "flash_store.c" "flash_records.c" "fluid.c" "fluid_demo.c" "glyph_store.c"
        "ht16d33a.c" "imu_selftest.c" "key.c" "led_matrix.c" "led_show.c"
        "lsm6ds3trc.c" "power.c" "scene_frame.c" "scene_still.c" "scene_text.c"
        "vcmd.c" "vofa.c"
    INCLUDE_DIRS "."
    PRIV_REQUIRES
        esp_adc esp_driver_gpio esp_driver_spi esp_driver_usb_serial_jtag
        esp_hw_support esp_partition esp_timer
)
