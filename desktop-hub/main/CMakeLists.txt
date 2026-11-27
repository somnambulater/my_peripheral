idf_component_register(SRCS "ic_scan.c"
                    INCLUDE_DIRS "."
                    REQUIRES  esp_driver_i2c esp_driver_uart)
