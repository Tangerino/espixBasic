/* SPDX-License-Identifier: MIT */
#include "driver/uart.h"
#include "driver/uart_vfs.h"
#include "esp_check.h"
#include "sdkconfig.h"
#include "terminal.h"

#if !CONFIG_ESP_CONSOLE_UART
#error "Select a UART as the primary console in menuconfig (ESP-STDIO)."
#endif

void app_main(void)
{
    const uart_port_t port = CONFIG_ESP_CONSOLE_UART_NUM;
    /* Boot already configures the selected console pins and baud rate. */
    ESP_ERROR_CHECK(uart_driver_install(port, 512, 0, 0, NULL, 0));
    uart_vfs_dev_use_driver(port);

    /* Preserve input bytes for BASIC's editor; expand its LF once on output. */
    ESP_ERROR_CHECK(uart_vfs_dev_port_set_rx_line_endings(port, ESP_LINE_ENDINGS_LF) == 0
                        ? ESP_OK : ESP_FAIL);
    ESP_ERROR_CHECK(uart_vfs_dev_port_set_tx_line_endings(port, ESP_LINE_ENDINGS_CRLF) == 0
                        ? ESP_OK : ESP_FAIL);
    setvbuf(stdin, NULL, _IONBF, 0);
    setvbuf(stdout, NULL, _IONBF, 0);
#if defined(CONFIG_ESPIXBASIC_GREETING_COMPACT)
    const enum basic_greeting greeting = BASIC_GREETING_COMPACT;
#elif defined(CONFIG_ESPIXBASIC_GREETING_FRIENDLY)
    const enum basic_greeting greeting = BASIC_GREETING_FRIENDLY;
#elif defined(CONFIG_ESPIXBASIC_GREETING_PHOSPHOR)
    const enum basic_greeting greeting = BASIC_GREETING_PHOSPHOR;
#elif defined(CONFIG_ESPIXBASIC_GREETING_OFF)
    const enum basic_greeting greeting = BASIC_GREETING_OFF;
#else
    const enum basic_greeting greeting = BASIC_GREETING_CLASSIC;
#endif
    basic_terminal_with_greeting(stdin, stdout, stderr, BASIC_TERMINAL_UART, greeting);
}
