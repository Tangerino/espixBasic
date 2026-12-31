#ifndef ESPIXBASIC_TERMINAL_H
#define ESPIXBASIC_TERMINAL_H

#include <stdio.h>

enum { BASIC_TERMINAL_BATCH, BASIC_TERMINAL_INTERACTIVE, BASIC_TERMINAL_UART };

enum basic_greeting {
    BASIC_GREETING_CLASSIC,
    BASIC_GREETING_COMPACT,
    BASIC_GREETING_FRIENDLY,
    BASIC_GREETING_OFF,
    BASIC_GREETING_PHOSPHOR,
    BASIC_GREETING_DEFAULT = BASIC_GREETING_PHOSPHOR
};

int basic_terminal_with_greeting(FILE *input, FILE *output, FILE *errors, int interactive,
                                 enum basic_greeting greeting);
int basic_terminal(FILE *input, FILE *output, FILE *errors, int interactive);
int basic_file(FILE *source, FILE *input, FILE *output, FILE *errors);

#endif
