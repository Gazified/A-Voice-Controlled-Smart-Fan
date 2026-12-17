idf_component_register(SRCS "fan_example.c"
                    INCLUDE_DIRS "."
                    REQUIRES fan_control esp_driver_gpio)

target_compile_options(${COMPONENT_LIB} PRIVATE -fanalyzer)
