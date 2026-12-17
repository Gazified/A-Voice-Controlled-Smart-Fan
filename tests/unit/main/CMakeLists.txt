idf_component_register(SRCS "test_main.c" "test_fan_control.c"
                       INCLUDE_DIRS "."
                       REQUIRES unity fan_control
                       WHOLE_ARCHIVE)
