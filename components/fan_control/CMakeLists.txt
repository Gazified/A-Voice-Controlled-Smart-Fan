idf_component_register(SRCS "fan_control.c"
                       INCLUDE_DIRS "include")

target_compile_options(${COMPONENT_LIB} PRIVATE -fanalyzer)
