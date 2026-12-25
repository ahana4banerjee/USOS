idf_component_register(
    SRCS
        "main.c"
    INCLUDE_DIRS
        "."
    REQUIRES USOS freertos
)

usos_register_adapter(TARGET ${COMPONENT_LIB})
