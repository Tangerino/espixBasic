# mpBASIC as a native module: _core.mpy, which a stock MicroPython firmware
# loads from its filesystem. Usually run through tools/build.sh, which also
# finds the compiler of each architecture, builds the Python package and
# gives the module the name the package looks for, _core_<arch>.mpy.
#
#   make ARCH=xtensawin MPY_DIR=/path/to/micropython
#
# ARCH       chips
# xtensawin  ESP32, ESP32-S2, ESP32-S3
# rv32imc    ESP32-C3, ESP32-C6, ESP32-P4   (add CROSS=riscv32-esp-elf-)
#
# The other architectures of py/dynruntime.mk (x64, armv6m, armv7m, ...) build
# too. Needs the architecture's GCC and the Python package pyelftools.

MPY_DIR ?= ../micropython
ARCH ?= xtensawin
MOD = _core
SRC = mpbasic.c

ifeq ($(ARCH),xtensawin)
# These chips' firmware catches exceptions with setjmp: nlr_buf_t must have
# the layout it has there.
CFLAGS_EXTRA += -DMICROPY_NLR_SETJMP=1
endif

include $(MPY_DIR)/py/dynruntime.mk
