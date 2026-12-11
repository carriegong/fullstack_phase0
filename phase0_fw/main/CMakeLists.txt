idf_component_register(SRCS "main.c" 
                            "mic.c" 
                            "battery.c"
                            "ble.c"
                       PRIV_REQUIRES spi_flash
                       INCLUDE_DIRS "../inc"
                       REQUIRES 
                        bt
                        nvs_flash
                        esp_adc
                        esp_driver_gpio
)
