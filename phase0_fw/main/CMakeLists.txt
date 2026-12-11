idf_component_register(SRCS "main.c" "mic.c" "battery.c"
                       PRIV_REQUIRES spi_flash
                       INCLUDE_DIRS "../inc"
                       REQUIRES esp_adc esp_driver_gpio)
