/* SPDX-License-Identifier: MIT */
#include "terminal.h"
#include <stdbool.h>
#include <string.h>
#include <unistd.h>

static const char usage[] = "Usage: basic [--greeting STYLE] [-i | [--] file.bas]\n";

static bool read_greeting(const char *style, enum basic_greeting *greeting) {
    static const struct {
        const char *name;
        enum basic_greeting value;
    } styles[] = {
        {"classic", BASIC_GREETING_CLASSIC},
        {"compact", BASIC_GREETING_COMPACT},
        {"friendly", BASIC_GREETING_FRIENDLY},
        {"phosphor", BASIC_GREETING_PHOSPHOR},
        {"off", BASIC_GREETING_OFF}
    };
    for (size_t i = 0; i < sizeof(styles) / sizeof(styles[0]); ++i) {
        if (strcmp(style, styles[i].name) == 0) {
            *greeting = styles[i].value;
            return true;
        }
    }
    return false;
}

int main(int argc, char **argv) {
    if (argc == 2 && strcmp(argv[1], "--help") == 0) {
        fputs(usage, stdout);
        puts("Use -i to force interactive prompts. Use -- before a filename that looks like an option.\n"
             "Startup greetings: phosphor (default), classic, compact, friendly, off.");
        return 0;
    }

    enum basic_greeting greeting = BASIC_GREETING_DEFAULT;
    const char *path = NULL;
    bool force_interactive = false;
    bool options = true;
    for (int i = 1; i < argc; ++i) {
        const char *arg = argv[i];
        if (options && strcmp(arg, "--") == 0) {
            options = false;
        } else if (options && strcmp(arg, "-i") == 0) {
            force_interactive = true;
        } else if (options && (strcmp(arg, "--greeting") == 0 || strncmp(arg, "--greeting=", 11) == 0)) {
            const char *style = arg + strlen("--greeting");
            if (*style == '=') ++style;
            else if (++i < argc) style = argv[i];
            if (!read_greeting(style, &greeting)) {
                fputs("--greeting needs one of: classic, compact, friendly, phosphor, off\n", stderr);
                return 2;
            }
        } else if (!path) {
            path = arg;
        } else {
            fputs(usage, stderr);
            return 2;
        }
    }
    if (!path) {
        int interactive = force_interactive || isatty(STDIN_FILENO);
        return basic_terminal_with_greeting(stdin, stdout, stderr, interactive, greeting);
    }
    if (force_interactive) {
        fputs(usage, stderr);
        return 2;
    }
    FILE *source = fopen(path, "rb");
    if (!source) { perror(path); return 1; }
    int status = basic_file(source, stdin, stdout, stderr);
    fclose(source);
    return status;
}
