# Standalone ESP-IDF console

This project boots ESPiXBasic directly into a UART terminal. It uses the same interpreter and editor as the ESPiX application. The board needs a USB-to-UART connection to its primary console, normally UART0 at 115200 baud. Leave local echo disabled in the serial terminal.

With ESP-IDF v6.1.1 active, run these commands from this directory on a development board:

```sh
idf.py set-target esp32s3
idf.py build
idf.py -p "$PORT" flash monitor
```

Set `PORT` to the board's serial device. For the ESP32-P4, select `esp32p4` instead. ESP-IDF v6.1.1 defaults to P4 silicon v3.1 through v3.99. For older boards, choose the silicon revision in `idf.py menuconfig` before building. The SDK provides separate configurations for revisions below v3.0 and revisions from v3.0 onward.

Select a startup greeting under **Component config → ESPiXBasic terminal → Startup greeting** in `idf.py menuconfig`. Phosphor, the default for new configurations, prints the pixel B in plain ASCII followed by the name and version. Classic includes a HELP hint, Compact shows just the name and version, and Friendly suggests a first command. Off starts at the prompt. Rebuild and flash to use the selection on the device.

At `READY>`, enter `PRINT 6 * 7, "\n"`. The firmware echoes keystrokes, including during `INPUT`, and accepts CR, LF and CRLF. `QUIT` ends the console task. Reset the board to start another session.

Flashing this project replaces the firmware on the board. To run BASIC alongside other programs on an existing ESPiX installation, use the ELF build described in the repository README.
