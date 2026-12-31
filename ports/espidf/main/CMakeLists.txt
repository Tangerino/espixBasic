set(basic_src "${CMAKE_CURRENT_LIST_DIR}/../../../src")
idf_component_register(SRCS "console.c" "${basic_src}/basic.c" "${basic_src}/terminal.c"
                       INCLUDE_DIRS "${basic_src}"
                       PRIV_REQUIRES esp_driver_uart vfs)
