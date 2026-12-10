idf_component_register(
    SRCS "main.c" "board.c" "fluid.c" "fluid_render.c" "ht16d33a.c" "led_matrix.c"
    INCLUDE_DIRS "."
    PRIV_REQUIRES esp_driver_gpio esp_driver_spi esp_timer esp_rom
)
