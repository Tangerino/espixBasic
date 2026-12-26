# mpBASIC compiled into a firmware (make-based ports), as module _mpbasic:
#
#   make -C ports/unix USER_C_MODULES=/path/to/mpBASIC
#
# The tests use this build. On a device the native module is the usual way:
# see Makefile.
MPBASIC_MOD_DIR := $(USERMOD_DIR)

SRC_USERMOD_C += $(MPBASIC_MOD_DIR)/mpbasic.c
CFLAGS_USERMOD += -I$(MPBASIC_MOD_DIR)
