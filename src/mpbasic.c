/*
 * mpBASIC - a small, sandboxed BASIC interpreter for MicroPython.
 *
 * The MIT License (MIT)
 *
 * Copyright (c) 1996-2026 Carlos Tangerino
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in
 * all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
 * THE SOFTWARE.
 */

// The interpreter started in 1996 as the scripting language of the Wizcon
// SCADA system (see legacy/). This is its port to MicroPython, where it lets
// people run their own programs on a device without being given Python.
//
// How it is put together:
//
// - The program is interpreted from its text, one statement at a time, as in
//   the original. Nothing is compiled, so a program costs its own text plus a
//   table of the variables it names.
// - A value is a MicroPython object: an int, a float or a str. Arithmetic is
//   done by the MicroPython runtime, so this file has no floating point code
//   and one source serves every architecture and float ABI.
// - Basic.run(steps) executes at most `steps` statements and returns. The
//   interpreter keeps its position, so a program never blocks the caller for
//   longer than one slice: WAIT, timers and async words all return to Python.
// - The program reaches the outside world only through what the host hands
//   over: gate callbacks (@NAME variables) and words (extra commands and
//   functions that are plain Python callables).
//
// The file builds two ways from the same code:
//
// - as a native module (an .mpy file loaded from the filesystem): make in this
//   directory, see Makefile. This is the build that is meant to be used.
// - as part of a firmware (USER_C_MODULES), under the name _mpbasic. The tests
//   use this build on the unix port.
//
// A native module reaches the firmware only through mp_fun_table. The code
// below therefore keeps to the functions that table offers, and the few places
// where the two builds differ are marked with MPBASIC_NATMOD.

#include "py/runtime.h"

#if MICROPY_ENABLE_DYNRUNTIME
#include "py/dynruntime.h"
#define MPBASIC_NATMOD (1)
#else
#include <string.h>
#include "py/objstr.h"
#define MPBASIC_NATMOD (0)
#endif

/******************************************************************************/
// Build glue

#if MPBASIC_NATMOD

#define BAS_MEMCPY(d, s, n) (mp_fun_table.memmove_((d), (s), (n)))
#define BAS_MEMSET(d, c, n) (mp_fun_table.memset_((d), (c), (n)))

#if !defined(__linux__)
// The compiler may call these on its own (structure copies, cleared arrays).
void *memcpy(void *dst, const void *src, size_t n) {
    return mp_fun_table.memmove_(dst, src, n);
}
void *memset(void *s, int c, size_t n) {
    return mp_fun_table.memset_(s, c, n);
}
#endif

// Catching an exception. The firmware's nlr_push must save the context of the
// function that catches, so it cannot be reached through an ordinary call.
#undef nlr_push
#if MICROPY_NLR_SETJMP
// Firmware built with the setjmp NLR (ESP32, ESP32-S2, ESP32-S3): the table's
// nlr_push entry is nlr_push_tail and setjmp_ is setjmp, as in py/nlr.h.
#define nlr_push(buf) (mp_fun_table.nlr_push(buf), \
    ((int (*)(jmp_buf))mp_fun_table.setjmp_)((buf)->jmpbuf))
#else
// Firmware with an NLR written in assembly (RISC-V, Thumb, x86-64): jump to it
// with the return address of our caller still in place.
__attribute__((returns_twice)) unsigned int bas_nlr_push(nlr_buf_t *buf, unsigned int (*push)(nlr_buf_t *));
__attribute__((naked)) unsigned int bas_nlr_push(nlr_buf_t *buf, unsigned int (*push)(nlr_buf_t *)) {
    #if defined(__riscv)
    __asm__ volatile ("jr a1");
    #elif defined(__thumb__)
    __asm__ volatile ("bx r1");
    #elif defined(__x86_64__)
    __asm__ volatile ("jmp *%rsi");
    #else
    #error "mpBASIC as a native module: unsupported architecture"
    #endif
}
#define nlr_push(buf) bas_nlr_push((buf), mp_fun_table.nlr_push)
#endif
#define nlr_pop() (mp_fun_table.nlr_pop())

// The exception type is filled in when the module is imported. Variables of a
// native module cannot be static: mpy_ld only relocates global ones.
mp_obj_full_type_t bas_error_type;
#define BAS_ERROR_TYPE (*(mp_obj_type_t *)&bas_error_type)

#else // !MPBASIC_NATMOD

#define BAS_MEMCPY(d, s, n) memcpy((d), (s), (n))
#define BAS_MEMSET(d, c, n) memset((d), (c), (n))

MP_DEFINE_EXCEPTION(BasicError, Exception)
#define BAS_ERROR_TYPE mp_type_BasicError

#endif

/******************************************************************************/
// Limits. They bound what a program can take from the device.

#define TOKEN_MAX       (127)   // longest token, and so longest string literal
#define NAME_LEN_MAX    (47)    // longest name of a variable or word
#define STR_MAX         (255)   // longest string value, in bytes
#define NUM_TEXT        (40)    // room for a number as text
#define FOR_NEST        (25)    // FOR loops inside one another
#define SUB_NEST        (25)    // GOSUBs inside one another
#define IF_NEST         (32)    // IF blocks inside one another
#define STACK_MAX       (64)    // values held by PUSH
#define TIMERS_MAX      (8)     // assignments waiting on AFTER
#define ARGS_MAX        (8)     // arguments of a word
#define EXPR_DEPTH      (24)    // nesting of an expression
#define VARS_MAX        (1024)
#define ELEMS_MAX       (1000000) // array elements: the most a host can allow...
#define ELEMS_DEFAULT   (1000)  // ...and what a program gets if it does not say
#define LABELS_MAX      (1024)
#define WHENS_MAX       (255)
#define TRIGS_MAX       (2048)
#define WORDS_MAX       (255)
#define WAIT_MAX_S      (172800) // longest WAIT / AFTER: two days
#define DEFAULT_STEPS   (1000)  // statements per run() call

/******************************************************************************/
// Tokens

// Kinds of token.
enum { TT_DELIM = 1, TT_VAR, TT_NUM, TT_CMD, TT_QUOTE };

// Keywords, and the two delimiters that end a statement.
enum {
    T_NONE = 0,
    T_PRINT, T_INPUT, T_IF, T_THEN, T_ELSE, T_ELSEIF, T_ENDIF, T_FOR, T_TO, T_STEP, T_NEXT, T_EXITFOR,
    T_GOTO, T_GOSUB, T_RETURN, T_END, T_EXIT, T_REM, T_WHEN, T_PUSH, T_POP, T_WAIT,
    T_AFTER, T_NOAFTER, T_READGATE, T_TRACEALL, T_NOTRACE, T_DECIMALPOINT, T_DIM,
    T_STRCPY, T_STRCMP, T_STRLEN, T_UCASE, T_LCASE, T_MID, T_STRCAT, T_STR, T_VAL,
    T_SETBIT, T_RESETBIT, T_TOGGLEBIT,
    T_NOT, T_AND, T_OR, T_XOR, T_MIN, T_MAX,
    T_ABS, T_SIN, T_COS, T_FLOOR, T_SQRT, T_LOG, T_LN,          // functions of one argument
    // Functions of no argument. The first six are in the order of the fields
    // of the tuple time.localtime() returns.
    T_YEAR, T_MONTH, T_DAY, T_HOUR, T_MINUTE, T_SECOND, T_CLOCK,
    T_UBOUND,                                                    // takes the name of an array
    T_WORD,                                                      // supplied by a module
    T_EOL, T_FINISHED,
};

typedef struct _keyword_t {
    char name[13];
    uint8_t tok;
} keyword_t;

// In alphabetical order: kw_lookup() does a binary search.
static const keyword_t keywords[] = {
    { "abs", T_ABS }, { "after", T_AFTER }, { "and", T_AND }, { "clock", T_CLOCK },
    { "cos", T_COS }, { "day", T_DAY }, { "decimalpoint", T_DECIMALPOINT },
    { "dim", T_DIM }, { "else", T_ELSE }, { "elseif", T_ELSEIF }, { "end", T_END }, { "endif", T_ENDIF }, { "exit", T_EXIT },
    { "exitfor", T_EXITFOR }, { "floor", T_FLOOR }, { "for", T_FOR }, { "gosub", T_GOSUB },
    { "goto", T_GOTO }, { "hour", T_HOUR }, { "if", T_IF }, { "input", T_INPUT },
    { "lcase", T_LCASE }, { "ln", T_LN }, { "log", T_LOG }, { "max", T_MAX },
    { "mid", T_MID }, { "min", T_MIN }, { "minute", T_MINUTE }, { "month", T_MONTH },
    { "next", T_NEXT }, { "noafter", T_NOAFTER }, { "not", T_NOT }, { "notrace", T_NOTRACE },
    { "or", T_OR }, { "pop", T_POP }, { "print", T_PRINT }, { "push", T_PUSH },
    { "readgate", T_READGATE }, { "rem", T_REM }, { "resetbit", T_RESETBIT },
    { "return", T_RETURN }, { "second", T_SECOND }, { "setbit", T_SETBIT }, { "sin", T_SIN },
    { "sqrt", T_SQRT }, { "step", T_STEP }, { "str", T_STR }, { "strcat", T_STRCAT },
    { "strcmp", T_STRCMP }, { "strcpy", T_STRCPY }, { "strlen", T_STRLEN }, { "then", T_THEN },
    { "to", T_TO }, { "togglebit", T_TOGGLEBIT }, { "traceall", T_TRACEALL },
    { "ubound", T_UBOUND }, { "ucase", T_UCASE }, { "val", T_VAL }, { "wait", T_WAIT }, { "when", T_WHEN },
    { "xor", T_XOR }, { "year", T_YEAR },
};

// Operators, from the one that binds least. The values are precedences.
enum {
    P_OR = 1, P_AND, P_NOT, P_REL, P_XOR, P_BOR, P_BAND, P_SHL, P_SHR, P_MIN, P_MAX,
    P_ADD, P_MUL, P_POW,
};

// Operators that the MicroPython runtime does not do for us as they are.
enum { OP_OR = 100, OP_AND, OP_XOR, OP_BOR, OP_BAND, OP_SHL, OP_SHR, OP_MIN, OP_MAX };

/******************************************************************************/
// The interpreter

// What a program is doing. The values are part of the Python interface.
enum {
    ST_READY = 0,   // has statements to execute
    ST_WAITING,     // in a WAIT
    ST_AWAITING,    // a word returned an awaitable: the host awaits it
    ST_IDLE,        // reached END: waits for a gate to change or a timer
    ST_STOPPED,     // finished, stopped or failed
};

// Kinds of variable. K_SYS + n is the n-th read-only time string.
enum { K_NUM = 0, K_STR, K_GATE, K_SYS };

typedef struct _bvar_t {
    const char *name;   // in the program text; compared without regard to case
    mp_obj_t val;       // the value; for a gate, the last one read or written;
                        // for an array, the list of its elements
    mp_obj_t seen;      // gates: the last value WHEN lines were told about
    mp_obj_t pyname;    // gates: the name the host knows, without '@'
    uint16_t hash;
    uint8_t len;
    uint8_t kind;
} bvar_t;

typedef struct _blabel_t {
    const char *name;   // in the program text
    const char *target; // where execution continues
    uint8_t len;
} blabel_t;

typedef struct _bwhen_t {
    const char *line;   // the WHEN statement
    uint8_t pending;    // a gate it names has changed
} bwhen_t;

typedef struct _btrig_t {
    uint16_t var;       // this gate...
    uint16_t when;      // ...is named by this WHEN line
} btrig_t;

typedef struct _bword_t {
    mp_obj_t key;       // the name, as given by the module
    mp_obj_t fun;
    const char *name;
    uint8_t len;
} bword_t;

typedef struct _bfor_t {
    const char *loc;    // first statement of the loop
    mp_obj_t target;
    mp_obj_t step;
    uint16_t var;
} bfor_t;

typedef struct _btimer_t {
    mp_obj_t value;
    mp_obj_t due;       // ticks_ms() at which the assignment happens
    const char *line;   // the statement that asked for it, for error messages
    int16_t var;        // -1: free
} btimer_t;

// A place that holds a value is a number: the index of a variable in B->vars
// or, for an element of an array, that index with the number of the element
// plus one in the bits above it.
#define REF_SHIFT       (10)
#define REF_VAR(r)      ((r) & ((1 << REF_SHIFT) - 1))
#define REF_ELEM(r)     (((r) >> REF_SHIFT) - 1)
#if VARS_MAX > (1 << REF_SHIFT) || ELEMS_MAX >= (1 << (30 - REF_SHIFT))
#error "a place does not fit an int"
#endif

#define DEST_RESULT (-1)        // a word's result goes to RESULT or $RESULT
#define DEST_INPUT  (1 << 30)   // added to a place: text becomes a number

typedef struct _basic_t {
    mp_obj_base_t base;
    mp_obj_t source;        // the program, kept alive
    const char *text;       // its first character
    const char *prog;       // where the interpreter is
    const char *cl;         // the statement being executed, for error messages
    const char *tstart;     // where the current token starts
    mp_obj_t cb_read, cb_write, cb_out, cb_input, cb_localtime, cb_ticks;
    mp_obj_t modules;       // the word tables, kept alive
    mp_obj_t fmt_g, empty;  // "%g" and ""
    mp_obj_t wake;          // WAITING: ticks_ms() at which the WAIT ends
    mp_obj_t clock;         // CLOCK: milliseconds since the program was loaded
    mp_obj_t clock_seen;    // ticks_ms() when they were last counted
    mp_obj_t stack;         // what is asked whether there is C stack left
    uintptr_t stack_low;    // the lowest address of it found to be fine
    mp_obj_t pending;       // AWAITING: what the word returned
    bvar_t *vars;
    blabel_t *labels;
    bwhen_t *whens;
    btrig_t *trigs;
    bword_t *words;
    uint16_t nvars, avars, nlabels, alabels, nwhens, awhens, ntrigs, atrigs, nwords, awords;
    int16_t v_result, v_sresult; // RESULT and $RESULT, -1 if the program has none
    int32_t pend_dest;      // AWAITING: where the result goes
    uint32_t elems;         // elements of all the arrays there are
    uint32_t elems_max;     // and how many the host allows
    uint16_t toklen;
    uint16_t word;          // the word of a T_WORD token
    uint8_t state, busy, trace, token_type, tok, depth;
    uint8_t woken;          // the WHEN line about to run was woken by a gate
    uint8_t when_turn;      // the WHEN line whose turn it is to run, if it is due
    uint8_t quit;           // what is being raised is not an error: see host_call()
    uint8_t ftos, gtos, vtos;
    char decpoint;
    bfor_t fstack[FOR_NEST];
    const char *gstack[SUB_NEST];
    mp_obj_t vstack[STACK_MAX];
    btimer_t timers[TIMERS_MAX];
    char token[TOKEN_MAX + 1];
    char sbuf[STR_MAX + 1]; // where PRINT lists and strings are put together
} basic_t;

// Python objects every interpreter uses. They live in the firmware (builtin
// functions and types), so holding them here keeps nothing alive.
typedef struct _bas_globals_t {
    bool ready;
    const mp_obj_type_t *t_int, *t_float, *t_bytes;
    mp_obj_t f_float, f_int, f_isinstance, f_memory_error;
    mp_obj_t f_sin, f_cos, f_floor, f_sqrt, f_log, f_log10;
    mp_obj_t f_localtime, f_ticks_ms, f_ticks_add, f_ticks_diff;
} bas_globals_t;

#if MPBASIC_NATMOD
bas_globals_t bas_g;
#else
static bas_globals_t bas_g;
#endif

static void bas_globals_init(void) {
    if (bas_g.ready) {
        return;
    }
    mp_obj_t zero = MP_OBJ_NEW_SMALL_INT(0);
    mp_obj_t m = mp_import_name(MP_QSTR_builtins, mp_const_none, zero);
    bas_g.f_float = mp_load_attr(m, MP_QSTR_float);
    bas_g.f_int = mp_load_attr(m, MP_QSTR_int);
    bas_g.f_isinstance = mp_load_attr(m, MP_QSTR_isinstance);
    bas_g.f_memory_error = mp_load_attr(m, MP_QSTR_MemoryError);
    bas_g.t_float = MP_OBJ_TO_PTR(bas_g.f_float);
    bas_g.t_int = MP_OBJ_TO_PTR(bas_g.f_int);
    bas_g.t_bytes = MP_OBJ_TO_PTR(mp_load_attr(m, MP_QSTR_bytes));
    m = mp_import_name(MP_QSTR_math, mp_const_none, zero);
    bas_g.f_sin = mp_load_attr(m, MP_QSTR_sin);
    bas_g.f_cos = mp_load_attr(m, MP_QSTR_cos);
    bas_g.f_floor = mp_load_attr(m, MP_QSTR_floor);
    bas_g.f_sqrt = mp_load_attr(m, MP_QSTR_sqrt);
    bas_g.f_log = mp_load_attr(m, MP_QSTR_log);
    bas_g.f_log10 = mp_load_attr(m, MP_QSTR_log10);
    m = mp_import_name(MP_QSTR_time, mp_const_none, zero);
    bas_g.f_localtime = mp_load_attr(m, MP_QSTR_localtime);
    bas_g.f_ticks_ms = mp_load_attr(m, MP_QSTR_ticks_ms);
    bas_g.f_ticks_add = mp_load_attr(m, MP_QSTR_ticks_add);
    bas_g.f_ticks_diff = mp_load_attr(m, MP_QSTR_ticks_diff);
    bas_g.ready = true;
}

/******************************************************************************/
// Characters and text

// Text is UTF-8. Lengths and positions that a program sees (STRLEN, MID) are
// in characters, that is, in Unicode code points; limits are in bytes.
//
// Letter case is known for ASCII and for the accented letters of Latin-1
// (U+00C0 to U+00FE, which UTF-8 writes as the byte C3 and one more): that is
// what makes PRESSÃO and pressão one name. The functions below take a byte
// and the byte before it. Any other letter is the same in both cases.

static inline char to_upper(char prev, char c) {
    unsigned char u = (unsigned char)c;
    if (u >= 'a' && u <= 'z') {
        return (char)(u - 32);
    }
    if ((unsigned char)prev == 0xc3 && u >= 0xa0 && u <= 0xbe && u != 0xb7) {
        return (char)(u - 32);
    }
    return c;
}

static inline char to_lower(char prev, char c) {
    unsigned char u = (unsigned char)c;
    if (u >= 'A' && u <= 'Z') {
        return (char)(u + 32);
    }
    if ((unsigned char)prev == 0xc3 && u >= 0x80 && u <= 0x9e && u != 0x97) {
        return (char)(u + 32);
    }
    return c;
}

// Copy text in upper or lower case. The length does not change.
static void case_copy(char *dst, const char *src, size_t len, bool upper) {
    char prev = 0;
    for (size_t i = 0; i < len; i++) {
        char c = src[i];
        dst[i] = upper ? to_upper(prev, c) : to_lower(prev, c);
        prev = c;
    }
}

static inline bool is_digit(char c) {
    return c >= '0' && c <= '9';
}

static inline bool is_alpha(char c) {
    c |= 0x20;
    return c >= 'a' && c <= 'z';
}

// Can a name start with this character? A letter, '_', or any character
// beyond ASCII.
static inline bool is_name_start(char c) {
    return is_alpha(c) || c == '_' || (unsigned char)c >= 0x80;
}

// The characters operators are made of.
static bool is_opchar(char c) {
    switch (c) {
        case '+': case '-': case '=': case '(': case ')': case '%': case '~': case '*':
        case '/': case '<': case '>': case '&': case '|': case ',': case '^': case ';':
            return true;
    }
    return false;
}

// The characters that end a number or a name.
static bool is_delim(char c) {
    return c == 0 || c == 0x1a || c == ' ' || c == '\t' || c == '\r' || c == '\n' || is_opchar(c);
}

// Names are compared without regard to case.
static bool same_name(const char *a, const char *b, size_t len) {
    char pa = 0, pb = 0;
    for (size_t i = 0; i < len; i++) {
        if (to_upper(pa, a[i]) != to_upper(pb, b[i])) {
            return false;
        }
        pa = a[i];
        pb = b[i];
    }
    return true;
}

static uint16_t name_hash(const char *s, size_t len) {
    uint16_t h = 5381;
    char prev = 0;
    for (size_t i = 0; i < len; i++) {
        h = (uint16_t)((h * 33) ^ (unsigned char)to_upper(prev, s[i]));
        prev = s[i];
    }
    return h;
}

// The number of bytes of the character at s, of which n bytes remain: 0 if
// what is there is not a character in UTF-8.
static size_t utf8_seq(const char *s, size_t n) {
    unsigned char c = (unsigned char)*s;
    size_t k = c < 0x80 ? 1 : (c & 0xe0) == 0xc0 ? 2 : (c & 0xf0) == 0xe0 ? 3 : (c & 0xf8) == 0xf0 ? 4 : 0;
    if (k > n) {
        return 0;
    }
    for (size_t i = 1; i < k; i++) {
        if (((unsigned char)s[i] & 0xc0) != 0x80) {
            return 0;
        }
    }
    return k;
}

static bool utf8_ok(const char *s, size_t n) {
    while (n) {
        size_t k = utf8_seq(s, n);
        if (k == 0) {
            return false;
        }
        s += k;
        n -= k;
    }
    return true;
}

// The number of characters in n bytes of valid UTF-8.
static size_t utf8_chars(const char *s, size_t n) {
    size_t chars = 0;
    for (size_t i = 0; i < n; i++) {
        chars += ((unsigned char)s[i] & 0xc0) != 0x80;
    }
    return chars;
}

// The start of the character that follows the one at s.
static const char *utf8_next(const char *s, const char *end) {
    do {
        s++;
    } while (s < end && ((unsigned char)*s & 0xc0) == 0x80);
    return s;
}

// The same text with each byte that is not part of a character replaced by '?'.
//
// The text is copied before the object is made, which makes this the one to
// call for text inside an object that nothing may be holding any more. To
// make an object can run the garbage collector, and the collector takes only
// a pointer to the start of a block for a reference to it: with a pointer
// into the middle of the text as all that is left, the text is given back
// before it is copied.
static MP_NOINLINE mp_obj_t text_obj_clean(const char *s, size_t len) {
    char tmp[STR_MAX + 1];
    if (len > STR_MAX) {
        len = STR_MAX;
    }
    for (size_t i = 0; i < len;) {
        size_t k = utf8_seq(s + i, len - i);
        if (k == 0) {
            tmp[i++] = '?';
        }
        for (; k > 0; k--, i++) {
            tmp[i] = s[i];
        }
    }
    return mp_obj_new_str(tmp, len);
}

// A str object from bytes that may come from anywhere: a serial port, a file
// in another encoding, text cut in the middle of a character. MicroPython
// refuses to make a str that is not UTF-8, so what is not is replaced by '?'.
static mp_obj_t text_obj(const char *s, size_t len) {
    if (utf8_ok(s, len)) {
        return mp_obj_new_str(s, len);
    }
    return text_obj_clean(s, len);
}

// Decimal text of an integer. Returns its length; buf holds 24 bytes.
static size_t fmt_int(char *buf, mp_int_t v) {
    char tmp[24];
    size_t n = 0, len = 0;
    mp_uint_t u = v < 0 ? (mp_uint_t)0 - (mp_uint_t)v : (mp_uint_t)v;
    do {
        tmp[n++] = (char)('0' + u % 10);
        u /= 10;
    } while (u);
    if (v < 0) {
        buf[len++] = '-';
    }
    while (n) {
        buf[len++] = tmp[--n];
    }
    return len;
}

// Text of an unsigned 32-bit number in base 8 or 16.
static size_t fmt_base(char *buf, uint32_t u, unsigned int base) {
    char tmp[12];
    size_t n = 0, len = 0;
    do {
        unsigned int d = u % base;
        tmp[n++] = (char)(d < 10 ? '0' + d : 'a' + d - 10);
        u /= base;
    } while (u);
    while (n) {
        buf[len++] = tmp[--n];
    }
    return len;
}

static int hex_val(char c) {
    if (is_digit(c)) {
        return c - '0';
    }
    c |= 0x20;
    return (c >= 'a' && c <= 'f') ? c - 'a' + 10 : -1;
}

/******************************************************************************/
// Errors

static void bas_stop(basic_t *B) {
    B->state = ST_STOPPED;
    B->pending = MP_OBJ_NULL;
    for (int i = 0; i < TIMERS_MAX; i++) {
        B->timers[i].var = -1;
        B->timers[i].value = MP_OBJ_NULL;
    }
}

// The line a position of the program is in, starting at 1.
static mp_int_t line_of(basic_t *B, const char *pos) {
    if (pos == NULL) {
        return 0;
    }
    mp_int_t line = 1;
    for (const char *p = B->text; *p && p < pos; p++) {
        if (*p == '\n' || (*p == '\r' && p[1] != '\n')) {
            line++;
        }
    }
    return line;
}

// Stop the program and raise BasicError(message, line). A "%s" in the message
// is replaced by arg.
// Raise a BasicError with these arguments; the third of them, if there is
// one, is the exception `exc` that it reports.
//
// With no memory left MicroPython makes an exception out of the one object it
// keeps for that moment. `exc` may be that object as well, and the error would
// then hold itself: to print it would never end. And the arguments may be
// missing. Then it is MemoryError that is raised, which needs nothing: there
// is no memory to say more with.
static MP_NORETURN void error_raise(size_t n, const mp_obj_t *args, mp_obj_t exc) {
    mp_obj_t e = mp_call_function_n_kw(MP_OBJ_FROM_PTR(&BAS_ERROR_TYPE), n, 0, args);
    size_t have;
    mp_obj_t *items;
    mp_obj_get_array(mp_load_attr(e, MP_QSTR_args), &have, &items);
    if (e == exc || have != n) {
        e = mp_call_function_n_kw(bas_g.f_memory_error, 0, 0, NULL);
    }
    nlr_raise(e);
}

static MP_NORETURN void bas_error(basic_t *B, const char *msg, const char *arg) {
    char buf[100];
    size_t n = 0;
    for (const char *p = msg; *p && n < sizeof(buf); p++) {
        if (p[0] == '%' && p[1] == 's') {
            for (const char *a = arg ? arg : ""; *a && n < sizeof(buf); a++) {
                buf[n++] = (*a == '\n' || *a == '\r') ? ' ' : *a;
            }
            p++;
        } else {
            buf[n++] = *p;
        }
    }
    mp_obj_t args[2] = { text_obj(buf, n), mp_obj_new_int(line_of(B, B->cl)) };
    bas_stop(B);
    error_raise(2, args, MP_OBJ_NULL);
}

// Nothing takes a program out of STOPPED: one that has been stopped while it
// was making up its mind to wait does not go on to wait.
static bool state_to(basic_t *B, uint8_t state) {
    if (B->state == ST_STOPPED) {
        return false;
    }
    B->state = state;
    return true;
}

// Leave the statement in progress, and the method of Basic that is running
// it, because the program has been stopped. It is the way out that errors
// take, with a mark for the method to tell it from one: see stopped_inside().
static MP_NORETURN void abandon(basic_t *B) {
    B->quit = 1;
    mp_raise_msg(&mp_type_RuntimeError, MP_ERROR_TEXT("program stopped"));
}

// Every call the program makes to the host goes through here: a callback or
// a word. What is called may stop the program, with Basic.stop() or by
// failing inside a poll() of its own that it then keeps quiet about. A
// program that has been stopped does nothing more: not the rest of the
// statement that made the call, which would write what it had worked out,
// call the next word or go on to wait, and no call at all.
static mp_obj_t host_call(basic_t *B, mp_obj_t fun, size_t n, const mp_obj_t *args) {
    if (B->state == ST_STOPPED) {
        abandon(B);
    }
    mp_obj_t r = mp_call_function_n_kw(fun, n, 0, args);
    if (B->state == ST_STOPPED) {
        abandon(B);
    }
    return r;
}

// The C stack. MicroPython looks at how much of it is left when a Python
// function is called, and nowhere in between: and an expression nested as deep
// as EXPR_DEPTH allows takes the interpreter 3.8 KB of it on a RISC-V board and
// 5.1 KB on an Xtensa one, where a firmware keeps a margin of 1 KB. A host that
// called run() from the bottom of a deep recursion had the board write past
// the end of its stack, and restart.
//
// So the stack is looked at here too: when a method is called, and whenever
// an expression takes it deeper than it has been since. With no room left it
// is "maximum recursion depth exceeded", as for any Python call made that deep.
#if MPBASIC_NATMOD
// A native module is given no way to ask. Asking an iterator for its next item
// is the lightest thing that does it (mp_iternext, py/runtime.c): so each
// interpreter keeps one, over an empty tuple, that never has anything to give.
#define STACK_PROBE()       (mp_fun_table.getiter(mp_const_empty_tuple, NULL))
#define STACK_CHECK(probe)  ((void)mp_fun_table.iternext((mp_obj_iter_buf_t *)MP_OBJ_TO_PTR(probe)))
#else
#define STACK_PROBE()       (mp_const_none)
#define STACK_CHECK(probe)  (mp_cstack_check())
#endif

// One level further into an expression.
static void deeper(basic_t *B) {
    if (++B->depth > EXPR_DEPTH) {
        bas_error(B, "Expression too complex", NULL);
    }
    // Asking costs a microsecond where the firmware is far from the module,
    // and an expression goes through here at each operator: so it is asked
    // only when the stack, which grows down, is lower than where it was last
    // found to be fine. (An address to compare with, never to read from.)
    uintptr_t here = (uintptr_t)__builtin_frame_address(0);
    if (here < B->stack_low) {
        STACK_CHECK(B->stack);
        B->stack_low = here;
    }
}

/******************************************************************************/
// Tokens

static int kw_cmp(const char *s, size_t len, const char *kw) {
    for (size_t i = 0; i < len; i++) {
        char a = to_lower(0, s[i]), b = kw[i];
        if (b == 0) {
            return 1;
        }
        if (a != b) {
            return (unsigned char)a < (unsigned char)b ? -1 : 1;
        }
    }
    return kw[len] == 0 ? 0 : -1;
}

static uint8_t kw_lookup(const char *s, size_t len) {
    int lo = 0, hi = (int)MP_ARRAY_SIZE(keywords) - 1;
    while (lo <= hi) {
        int mid = (lo + hi) / 2;
        int c = kw_cmp(s, len, keywords[mid].name);
        if (c == 0) {
            return keywords[mid].tok;
        }
        if (c < 0) {
            hi = mid - 1;
        } else {
            lo = mid + 1;
        }
    }
    return T_NONE;
}

// The last module that defines a word wins.
static int word_find(basic_t *B, const char *s, size_t len) {
    for (int i = (int)B->nwords - 1; i >= 0; i--) {
        if (B->words[i].len == len && same_name(B->words[i].name, s, len)) {
            return i;
        }
    }
    return -1;
}

// Read the next token: its text goes to B->token and its kind to
// B->token_type; B->tok tells which keyword or end of statement it is.
static void get_token(basic_t *B) {
    const char *p = B->prog;
    char *t = B->token;
    size_t n = 0;
    B->token_type = TT_DELIM;
    B->tok = T_NONE;
    while (*p == ' ' || *p == '\t') {
        p++;
    }
    B->tstart = p;
    char c = *p;
    if (c == 0 || c == 0x1a) {
        // End of the program (0x1a: the end-of-file mark of old editors).
        B->tok = T_FINISHED;
    } else if (c == '\r' || c == '\n') {
        p += (c == '\r' && p[1] == '\n') ? 2 : 1;
        B->tok = T_EOL;
    } else if (is_opchar(c)) {
        t[n++] = c;
        p++;
        char d = *p;
        if ((c == '>' && (d == '=' || d == '>')) || (c == '<' && (d == '=' || d == '>' || d == '<'))) {
            t[n++] = d;
            p++;
        }
    } else if (c == '"') {
        B->token_type = TT_QUOTE;
        for (p++;; p++) {
            c = *p;
            if (c == '"') {
                break;
            }
            if (c == 0 || c == 0x1a || c == '\r' || c == '\n') {
                bas_error(B, "Missing string termination character (\")", NULL);
            }
            if (c == '\\') {
                c = *++p;
                char e = c | 0x20;
                if (c == '"' || c == '\\') {
                    // the character itself
                } else if (e == 'n') {
                    c = '\n';
                } else if (e == 't') {
                    c = '\t';
                } else if (e == 'r') {
                    c = '\r';
                } else if (e == 'a') {
                    c = '\a';
                } else {
                    bas_error(B, "Invalid use of character (\\)", NULL);
                }
            }
            if (n >= TOKEN_MAX) {
                bas_error(B, "String too big", NULL);
            }
            t[n++] = c;
        }
        p++;
    } else if (is_digit(c)) {
        B->token_type = TT_NUM;
        for (;;) {
            if (is_delim(*p)) {
                // The sign of an exponent, as in 1.5e-3, is part of the number.
                bool exp_sign = (*p == '+' || *p == '-') && (t[n - 1] | 0x20) == 'e'
                    && is_digit(p[1]) && !(n > 1 && (t[1] | 0x20) == 'x');
                if (!exp_sign) {
                    break;
                }
            }
            if (n >= TOKEN_MAX) {
                bas_error(B, "Number too big", NULL);
            }
            t[n++] = *p++;
        }
    } else if (is_name_start(c) || c == '@' || c == '$') {
        while (!is_delim(*p)) {
            if (n >= NAME_LEN_MAX) {
                t[n] = 0;
                bas_error(B, "Name too big (%s)", t);
            }
            t[n++] = *p++;
        }
        uint8_t k = kw_lookup(t, n);
        if (k == T_NONE) {
            int w = word_find(B, t, n);
            if (w >= 0) {
                k = T_WORD;
                B->word = (uint16_t)w;
            }
        }
        if (k != T_NONE) {
            B->token_type = TT_CMD;
            B->tok = k;
        } else {
            B->token_type = TT_VAR;
            case_copy(t, B->tstart, n, true);
        }
    } else {
        while (!is_delim(*p) && n < 16) {
            t[n++] = *p++;
        }
        t[n] = 0;
        bas_error(B, "Invalid token (%s)", t);
    }
    t[n] = 0;
    B->toklen = (uint16_t)n;
    B->prog = p;
}

// Give the current token back: the next get_token() reads it again.
static inline void putback(basic_t *B) {
    B->prog = B->tstart;
}

// Move to the start of the next line.
static void find_eol(basic_t *B) {
    const char *p = B->prog;
    while (*p && *p != 0x1a && *p != '\n' && *p != '\r') {
        p++;
    }
    if (*p == '\r' && p[1] == '\n') {
        p++;
    }
    if (*p == '\n' || *p == '\r') {
        p++;
    }
    B->prog = p;
}

// The next token of code that is being skipped, not executed.
static void skip_token(basic_t *B) {
    get_token(B);
    if (B->token_type == TT_CMD && B->tok == T_REM) {
        find_eol(B);
    }
}

static inline bool tok_is(basic_t *B, char c) {
    return B->token_type == TT_DELIM && B->token[0] == c && B->token[1] == 0;
}

static void expect_comma(basic_t *B) {
    get_token(B);
    if (!tok_is(B, ',')) {
        bas_error(B, "Comma sign expected", NULL);
    }
}

/******************************************************************************/
// Values: an int, a float or a str object

static bool is_float(mp_obj_t v) {
    return !mp_obj_is_small_int(v) && mp_obj_get_type(v) == bas_g.t_float;
}

static void need_num(basic_t *B, mp_obj_t v) {
    if (mp_obj_is_small_int(v)) {
        return;
    }
    const mp_obj_type_t *t = mp_obj_get_type(v);
    if (t != bas_g.t_int && t != bas_g.t_float) {
        bas_error(B, "Number expected", NULL);
    }
}

// Integers are exact up to 64 bits. A result beyond that becomes a float, so
// that a program cannot grow a number without limit.
static mp_obj_t int_limit(mp_obj_t v) {
    if (mp_obj_is_small_int(v) || mp_obj_get_type(v) != bas_g.t_int) {
        return v;
    }
    mp_obj_t top = mp_binary_op(MP_BINARY_OP_RSHIFT, v, MP_OBJ_NEW_SMALL_INT(63));
    if (!mp_obj_is_true(top) || mp_binary_op(MP_BINARY_OP_EQUAL, top, MP_OBJ_NEW_SMALL_INT(-1)) == mp_const_true) {
        return v;
    }
    return mp_call_function_n_kw(bas_g.f_float, 1, 0, &v);
}

static mp_obj_t to_float(mp_obj_t v) {
    if (is_float(v)) {
        return v;
    }
    return mp_call_function_n_kw(bas_g.f_float, 1, 0, &v);
}

// The value as a 32-bit integer: floats lose their fraction, larger integers
// keep their low 32 bits. Bit operations work on these.
static int32_t to_i32(basic_t *B, mp_obj_t v) {
    need_num(B, v);
    if (mp_obj_is_small_int(v)) {
        return (int32_t)MP_OBJ_SMALL_INT_VALUE(v);
    }
    if (is_float(v)) {
        v = mp_call_function_n_kw(bas_g.f_int, 1, 0, &v);
    }
    return (int32_t)mp_obj_get_int_truncated(v);
}

// The value as a count or a position: a number of bits or of characters, a
// base. to_i32 would turn 4294967297 into 1, a count that is far too big into
// one that is taken for good. Here what is beyond COUNT_MAX stays there, and
// everything that uses a count refuses or ignores a number that big.
#define COUNT_MAX       (1000000000)

static int32_t to_count(basic_t *B, mp_obj_t v) {
    need_num(B, v);
    if (is_float(v)) {
        v = mp_call_function_n_kw(bas_g.f_int, 1, 0, &v);
    }
    if (!mp_obj_is_small_int(v)) {
        // An integer that is not a small one is beyond the limit on every
        // machine: only its sign is of interest.
        return mp_obj_is_true(mp_binary_op(MP_BINARY_OP_LESS, v, MP_OBJ_NEW_SMALL_INT(0))) ? -COUNT_MAX : COUNT_MAX;
    }
    mp_int_t n = MP_OBJ_SMALL_INT_VALUE(v);
    return n > COUNT_MAX ? COUNT_MAX : n < -COUNT_MAX ? -COUNT_MAX : (int32_t)n;
}

// The whole part of a number, as an integer of any size.
static mp_obj_t to_whole(basic_t *B, mp_obj_t v) {
    need_num(B, v);
    if (is_float(v)) {
        v = mp_call_function_n_kw(bas_g.f_int, 1, 0, &v);
    }
    return v;
}

static inline mp_obj_t new_i32(int32_t v) {
    return mp_obj_new_int((mp_int_t)v);
}

static inline mp_obj_t new_bool(bool b) {
    return MP_OBJ_NEW_SMALL_INT(b ? 1 : 0);
}

static inline bool op_true(mp_binary_op_t op, mp_obj_t a, mp_obj_t b) {
    return mp_binary_op(op, a, b) == mp_const_true;
}

// A value that comes from Python, as a value of the language. MP_OBJ_NULL if
// it is of a type the language does not have.
static mp_obj_t host_value(mp_obj_t o) {
    if (mp_obj_is_small_int(o)) {
        return o;
    }
    if (mp_obj_is_str(o)) {
        size_t n;
        mp_obj_str_get_data(o, &n);
        return n <= STR_MAX ? o : MP_OBJ_NULL;
    }
    if (o == mp_const_none || o == mp_const_false) {
        return MP_OBJ_NEW_SMALL_INT(0);
    }
    if (o == mp_const_true) {
        return MP_OBJ_NEW_SMALL_INT(1);
    }
    const mp_obj_type_t *t = mp_obj_get_type(o);
    if (t == bas_g.t_float) {
        return o;
    }
    if (t == bas_g.t_int) {
        return int_limit(o);
    }
    mp_buffer_info_t bi;
    if (mp_get_buffer(o, &bi, MP_BUFFER_READ) && bi.len <= STR_MAX) {
        // Copied first: a view of a part of something points into its middle.
        return text_obj_clean(bi.buf, bi.len);
    }
    return MP_OBJ_NULL;
}

static mp_obj_t norm_value(basic_t *B, mp_obj_t o) {
    o = host_value(o);
    if (o == MP_OBJ_NULL) {
        bas_error(B, "Value from Python is not a number or a string of up to 255 bytes", NULL);
    }
    return o;
}

// The text of a value: a string as it is, a number as PRINT shows it. buf
// holds NUM_TEXT bytes and is used for numbers.
static const char *val_text(basic_t *B, mp_obj_t v, char *buf, size_t *len) {
    if (mp_obj_is_str(v)) {
        return mp_obj_str_get_data(v, len);
    }
    if (mp_obj_is_small_int(v)) {
        *len = fmt_int(buf, MP_OBJ_SMALL_INT_VALUE(v));
        return buf;
    }
    bool flt = is_float(v);
    mp_obj_t s;
    if (flt) {
        s = mp_binary_op(MP_BINARY_OP_MODULO, B->fmt_g, v);
    } else {
        s = mp_call_function_n_kw(MP_OBJ_FROM_PTR(&mp_type_str), 1, 0, &v);
    }
    size_t n;
    const char *d = mp_obj_str_get_data(s, &n);
    if (n > NUM_TEXT) {
        n = NUM_TEXT;
    }
    for (size_t i = 0; i < n; i++) {
        buf[i] = (flt && d[i] == '.') ? B->decpoint : d[i];
    }
    *len = n;
    return buf;
}

// A number at the start of s: digits, with an optional fraction and exponent,
// or 0x and hexadecimal digits. *used is how much of s it takes, 0 if s does
// not start with a digit.
//
// s must be text that the interpreter itself keeps (the token, sbuf), and not
// a place in a string of the program's: an object is made out of it here, and
// text_obj_clean() tells what happens then to a string nothing else holds.
static mp_obj_t parse_number(const char *s, size_t len, size_t *used) {
    size_t i = 0;
    if (len > 2 && s[0] == '0' && (s[1] | 0x20) == 'x' && hex_val(s[2]) >= 0) {
        uint32_t u = 0;
        for (i = 2; i < len && i < 10 && hex_val(s[i]) >= 0; i++) {
            u = (u << 4) | (uint32_t)hex_val(s[i]);
        }
        *used = i;
        return mp_obj_new_int_from_uint(u);
    }
    mp_int_t iv = 0;
    bool isint = true;
    while (i < len && is_digit(s[i])) {
        if (i < 9) {
            iv = iv * 10 + (s[i] - '0');
        }
        i++;
    }
    size_t ndigits = i;
    if (ndigits == 0) {
        *used = 0;
        return MP_OBJ_NEW_SMALL_INT(0);
    }
    if (i < len && s[i] == '.') {
        isint = false;
        for (i++; i < len && is_digit(s[i]); i++) {
        }
    }
    if (i < len && (s[i] | 0x20) == 'e') {
        size_t j = i + 1;
        if (j < len && (s[j] == '+' || s[j] == '-')) {
            j++;
        }
        if (j < len && is_digit(s[j])) {
            for (; j < len && is_digit(s[j]); j++) {
            }
            i = j;
            isint = false;
        }
    }
    *used = i;
    if (isint && ndigits <= 9) {
        return MP_OBJ_NEW_SMALL_INT(iv);
    }
    mp_obj_t text = mp_obj_new_str(s, i);
    return int_limit(mp_call_function_n_kw(isint ? bas_g.f_int : bas_g.f_float, 1, 0, &text));
}

// The number a text starts with, after spaces and a sign: 0 if there is none.
//
// The text is that of a string of the program's, which may have been made for
// this statement alone: it is read from a copy, in sbuf, where nothing is
// being put together when VAL or INPUT get here. See parse_number().
static mp_obj_t text_to_num(basic_t *B, const char *s, size_t len) {
    if (len > STR_MAX) {
        len = STR_MAX;
    }
    BAS_MEMCPY(B->sbuf, s, len);
    s = B->sbuf;
    size_t i = 0, used;
    while (i < len && (s[i] == ' ' || s[i] == '\t')) {
        i++;
    }
    bool neg = false;
    if (i < len && (s[i] == '-' || s[i] == '+')) {
        neg = s[i] == '-';
        i++;
    }
    mp_obj_t v = parse_number(s + i, len - i, &used);
    if (used != 0 && neg) {
        v = int_limit(mp_unary_op(MP_UNARY_OP_NEGATIVE, v));
    }
    return v;
}

/******************************************************************************/
// Time

static mp_obj_t ticks_now(basic_t *B) {
    if (B->cb_ticks == mp_const_none) {
        return mp_call_function_n_kw(bas_g.f_ticks_ms, 0, 0, NULL);
    }
    // The host's own counter. ticks_add() and ticks_diff() take whatever they
    // are given for a counter value, without looking: so it is looked at here.
    mp_obj_t now = host_call(B, B->cb_ticks, 0, NULL);
    if (!mp_obj_is_small_int(now) || MP_OBJ_SMALL_INT_VALUE(now) < 0) {
        mp_raise_TypeError(MP_ERROR_TEXT("ticks_ms must give what time.ticks_ms() gives"));
    }
    return now;
}

// Milliseconds from now until `due`: negative if it has passed.
static mp_int_t ticks_left(mp_obj_t due, mp_obj_t now) {
    mp_obj_t a[2] = { due, now };
    return mp_obj_get_int(mp_call_function_n_kw(bas_g.f_ticks_diff, 2, 0, a));
}

// ticks_ms() at `secs` seconds from now.
static mp_obj_t ticks_after(basic_t *B, mp_obj_t secs) {
    need_num(B, secs);
    mp_int_t ms;
    if (op_true(MP_BINARY_OP_MORE, secs, MP_OBJ_NEW_SMALL_INT(WAIT_MAX_S))) {
        ms = (mp_int_t)WAIT_MAX_S * 1000;
    } else if (op_true(MP_BINARY_OP_LESS, secs, MP_OBJ_NEW_SMALL_INT(0))) {
        ms = 0;
    } else {
        mp_obj_t v = mp_binary_op(MP_BINARY_OP_MULTIPLY, secs, MP_OBJ_NEW_SMALL_INT(1000));
        ms = mp_obj_get_int(mp_call_function_n_kw(bas_g.f_int, 1, 0, &v));
    }
    mp_obj_t a[2] = { ticks_now(B), MP_OBJ_NEW_SMALL_INT(ms) };
    return mp_call_function_n_kw(bas_g.f_ticks_add, 2, 0, a);
}

// CLOCK: the milliseconds since the program was loaded.
//
// ticks_ms() is of no use to a program as it is. It starts again from zero
// when it reaches its limit, every 12 days on an ESP32, and a program that
// has `T = CLOCK` from before that moment would find `CLOCK - T` negative for
// the 12 days that follow. So its steps are added up here, in a number that
// has no such limit. A step is known for sure only if it is shorter than half
// that period: run() and tick() count the time as well, so that it is enough
// that one of them is called now and then, whatever the program does.
// `fold` is the least there must be to count: run() gives a minute, so as not
// to make a new number at each call, and CLOCK gives zero.
static mp_obj_t clock_count(basic_t *B, mp_int_t fold) {
    mp_obj_t now = ticks_now(B);
    mp_int_t step = ticks_left(now, B->clock_seen);
    if (step < 0) {
        // The counter went back, or too long went by to tell how long it
        // was: that time is lost, and the clock goes on from here.
        B->clock_seen = now;
    } else if (step > fold) {
        B->clock = mp_binary_op(MP_BINARY_OP_ADD, B->clock, MP_OBJ_NEW_SMALL_INT(step));
        B->clock_seen = now;
    }
    return B->clock;
}
#define CLOCK_FOLD_MS   (60000)

// (year, month, day, hour, minute, second, ...) of the local time. `running`
// says that it is a statement of the program that asks, and so that a callback
// which stops the program ends the statement there. The host may ask as well,
// with get() or vars(), of a program in any state: that is not the program
// calling.
static mp_obj_t time_tuple(basic_t *B, bool running) {
    if (B->cb_localtime == mp_const_none) {
        return mp_call_function_n_kw(bas_g.f_localtime, 0, 0, NULL);
    }
    if (running) {
        return host_call(B, B->cb_localtime, 0, NULL);
    }
    return mp_call_function_n_kw(B->cb_localtime, 0, 0, NULL);
}

// A whole number that the host gives. mp_obj_get_int() is not asked: built as
// a native module it takes the low bits of a number too big for it and says
// nothing, where in a firmware it raises an error.
static mp_int_t host_int(mp_obj_t v) {
    if (!mp_obj_is_small_int(v)) {
        mp_raise_TypeError(MP_ERROR_TEXT("a whole number is needed"));
    }
    return MP_OBJ_SMALL_INT_VALUE(v);
}

// One field of that tuple: a whole number, or it is refused. The tuple may be
// the host's own, and a field of it is a value in the program (HOUR) as well
// as two digits of a time string: what is not a number of the language, a
// string of any length for one, does not get in by here.
static mp_obj_t time_item(mp_obj_t t, int i) {
    mp_obj_t v = mp_obj_subscr(t, MP_OBJ_NEW_SMALL_INT(i), MP_OBJ_SENTINEL);
    (void)host_int(v);
    return v;
}

static void put_digits(char *buf, mp_obj_t v, int digits) {
    mp_uint_t n = (mp_uint_t)host_int(v);
    for (int i = digits - 1; i >= 0; i--) {
        buf[i] = (char)('0' + n % 10);
        n /= 10;
    }
}

// The read-only time strings. The first six are in the order of the fields of
// the tuple time.localtime() returns.
static const char sys_names[8][8] = {
    "$YEAR", "$MONTH", "$DAY", "$HOUR", "$MINUTE", "$SECOND", "$TIME", "$DATE",
};

// The value of the n-th time string: $TIME is hh:mm:ss, $DATE is dd/mm/yyyy
// and the others are one field of the date or the time.
static mp_obj_t sys_string(basic_t *B, int n, bool running) {
    mp_obj_t t = time_tuple(B, running);
    char buf[12];
    size_t len = 2;
    if (n == 6) {
        put_digits(buf, time_item(t, 3), 2);
        put_digits(buf + 3, time_item(t, 4), 2);
        put_digits(buf + 6, time_item(t, 5), 2);
        buf[2] = buf[5] = ':';
        len = 8;
    } else if (n == 7) {
        put_digits(buf, time_item(t, 2), 2);
        put_digits(buf + 3, time_item(t, 1), 2);
        put_digits(buf + 6, time_item(t, 0), 4);
        buf[2] = buf[5] = '/';
        len = 10;
    } else if (n == 0) {
        put_digits(buf, time_item(t, 0), 4);
        len = 4;
    } else {
        put_digits(buf, time_item(t, n), 2);
    }
    return mp_obj_new_str(buf, len);
}

/******************************************************************************/
// Tables that grow

#define TABLE_GROW(B, type, ptr, used, alloc, max, what) \
    do { \
        if ((B)->used >= (max)) { \
            bas_error((B), "Too many " what, NULL); \
        } \
        if ((B)->used == (B)->alloc) { \
            (B)->ptr = m_renew(type, (B)->ptr, (B)->alloc, (B)->alloc + 8); \
            (B)->alloc += 8; \
        } \
    } while (0)

/******************************************************************************/
// Variables

static mp_obj_t expr(basic_t *B, int minprec);

static int var_find(basic_t *B, const char *name, size_t len) {
    uint16_t h = name_hash(name, len);
    for (int i = 0; i < B->nvars; i++) {
        bvar_t *v = &B->vars[i];
        if (v->hash == h && v->len == len && same_name(v->name, name, len)) {
            return i;
        }
    }
    return -1;
}

// The variable the current token names. It is made the first time it is seen:
// X is a number, $X a string and @X a gate.
static int var_get(basic_t *B) {
    int i = var_find(B, B->token, B->toklen);
    if (i >= 0) {
        return i;
    }
    TABLE_GROW(B, bvar_t, vars, nvars, avars, VARS_MAX, "variables");
    bvar_t *v = &B->vars[B->nvars];
    v->name = B->tstart;
    v->len = (uint8_t)B->toklen;
    v->hash = name_hash(B->token, B->toklen);
    v->val = MP_OBJ_NEW_SMALL_INT(0);
    v->seen = MP_OBJ_NULL;
    v->pyname = MP_OBJ_NULL;
    v->kind = K_NUM;
    if (B->token[0] == '$') {
        v->kind = K_STR;
        v->val = B->empty;
        for (int n = 0; n < 8; n++) {
            const char *s = sys_names[n];
            size_t k = 0;
            while (k < B->toklen && s[k] && s[k] == B->token[k]) {
                k++;
            }
            if (s[k] == 0 && k == B->toklen) {
                v->kind = (uint8_t)(K_SYS + n);
            }
        }
    } else if (B->token[0] == '@') {
        v->kind = K_GATE;
        v->pyname = text_obj(B->token + 1, B->toklen - 1);
    }
    return B->nvars++;
}

// Tell the WHEN lines that name gate `idx` about its value. Returns true if
// the value is new to them, that is, if any of them is now due to run.
static bool gate_changed(basic_t *B, int idx, mp_obj_t v) {
    bvar_t *g = &B->vars[idx];
    if (g->seen != MP_OBJ_NULL && op_true(MP_BINARY_OP_EQUAL, g->seen, v)) {
        return false;
    }
    g->seen = v;
    bool any = false;
    for (int i = 0; i < B->ntrigs; i++) {
        if (B->trigs[i].var == idx) {
            B->whens[B->trigs[i].when].pending = 1;
            any = true;
        }
    }
    return any;
}

static mp_obj_t gate_read(basic_t *B, int idx) {
    if (B->cb_read != mp_const_none) {
        mp_obj_t v = norm_value(B, host_call(B, B->cb_read, 1, &B->vars[idx].pyname));
        B->vars[idx].val = v;
    }
    return B->vars[idx].val;
}

static void gate_write(basic_t *B, int idx, mp_obj_t v) {
    if (B->cb_write == mp_const_none) {
        bas_error(B, "Gates are read only", NULL);
    }
    mp_obj_t a[2] = { B->vars[idx].pyname, v };
    host_call(B, B->cb_write, 2, a);
    B->vars[idx].val = v;
    gate_changed(B, idx, v);
}

// An error about a variable: "%s" in the message is its name.
static MP_NORETURN void var_error(basic_t *B, const char *msg, int idx) {
    char name[NAME_LEN_MAX + 1];
    size_t n = B->vars[idx].len;
    case_copy(name, B->vars[idx].name, n, true);
    name[n] = 0;
    bas_error(B, msg, name);
}

// Arrays. An array is a number or string variable whose value is the list of
// its elements; DIM makes one, and so does the host with Basic.set(). The
// elements are numbered from 0. All the arrays of a program together have at
// most B->elems_max elements, which is how the host bounds their memory.

static bool is_array(mp_obj_t v) {
    return !mp_obj_is_small_int(v) && mp_obj_get_type(v) == &mp_type_list;
}

static size_t array_len(mp_obj_t v) {
    size_t len;
    mp_obj_t *items;
    mp_obj_get_array(v, &len, &items);
    return len;
}

// Would the arrays still be within the limit with variable `idx` an array of
// `n` elements?
static bool array_fits(basic_t *B, int idx, size_t n) {
    mp_obj_t cur = B->vars[idx].val;
    size_t others = B->elems - (is_array(cur) ? array_len(cur) : 0);
    return n <= B->elems_max && others <= B->elems_max - n;
}

// Give variable `idx` a value that is, or is not, an array, keeping count.
static void array_install(basic_t *B, int idx, mp_obj_t v) {
    mp_obj_t cur = B->vars[idx].val;
    B->elems -= is_array(cur) ? array_len(cur) : 0;
    B->elems += is_array(v) ? array_len(v) : 0;
    B->vars[idx].val = v;
}

// A number as an index: a float loses its fraction. -1 if it can not be one.
static mp_int_t index_of(basic_t *B, mp_obj_t v) {
    need_num(B, v);
    if (is_float(v)) {
        v = mp_call_function_n_kw(bas_g.f_int, 1, 0, &v);
    }
    if (!mp_obj_is_small_int(v) || MP_OBJ_SMALL_INT_VALUE(v) < 0 || MP_OBJ_SMALL_INT_VALUE(v) >= ELEMS_MAX) {
        return -1;
    }
    return MP_OBJ_SMALL_INT_VALUE(v);
}

// Where the value of a place is kept. The pointer is good until the next
// statement at most: use it at once.
static mp_obj_t *var_slot(basic_t *B, int ref) {
    int idx = REF_VAR(ref);
    mp_int_t elem = REF_ELEM(ref);
    bvar_t *v = &B->vars[idx];
    if (!is_array(v->val)) {
        if (elem >= 0) {
            var_error(B, "(%s) is not an array", idx);
        }
        return &v->val;
    }
    if (elem < 0) {
        var_error(B, "(%s) is an array: it needs an index", idx);
    }
    size_t len;
    mp_obj_t *items;
    mp_obj_get_array(v->val, &len, &items);
    if ((size_t)elem >= len) {
        var_error(B, "Index out of range (%s)", idx);
    }
    return &items[elem];
}

// The value is worked out before the place is looked for.
static void slot_set(basic_t *B, int ref, mp_obj_t v) {
    *var_slot(B, ref) = v;
}

// The place the current token, the name of a variable, stands for: the
// variable or, when an index in parentheses follows, an element of the array
// it is. The token after the place becomes the current one.
static int var_ref(basic_t *B) {
    int idx = var_get(B);
    get_token(B);
    if (!tok_is(B, '(')) {
        return idx;
    }
    if (!is_array(B->vars[idx].val)) {
        // Most often a word the host did not supply, or a mistyped name.
        var_error(B, "(%s) is not an array, a function or a command", idx);
    }
    get_token(B);
    mp_int_t elem = index_of(B, expr(B, P_OR));
    if (!tok_is(B, ')')) {
        bas_error(B, "Unbalanced parentheses", NULL);
    }
    if (elem < 0) {
        var_error(B, "Index out of range (%s)", idx);
    }
    int ref = idx | (int)((elem + 1) << REF_SHIFT);
    var_slot(B, ref);
    get_token(B);
    return ref;
}

static mp_obj_t var_read(basic_t *B, int ref) {
    uint8_t kind = B->vars[REF_VAR(ref)].kind;
    if (kind == K_GATE) {
        return gate_read(B, REF_VAR(ref));
    }
    if (kind >= K_SYS) {
        return sys_string(B, kind - K_SYS, true);
    }
    return *var_slot(B, ref);
}

static void var_assign(basic_t *B, int ref, mp_obj_t v) {
    uint8_t kind = B->vars[REF_VAR(ref)].kind;
    if (kind == K_NUM) {
        need_num(B, v);
        slot_set(B, ref, v);
    } else if (kind == K_STR) {
        if (!mp_obj_is_str(v)) {
            char nb[NUM_TEXT];
            size_t n;
            const char *s = val_text(B, v, nb, &n);
            v = mp_obj_new_str(s, n);
        }
        slot_set(B, ref, v);
    } else if (kind == K_GATE) {
        gate_write(B, REF_VAR(ref), v);
    } else {
        bas_error(B, "Variable is read only", NULL);
    }
}

// Read a place, which must be of a variable of one of the kinds in `mask`
// (bit n: kind n). An element of an array is a place too.
static int need_var(basic_t *B, unsigned int mask, const char *msg) {
    get_token(B);
    if (B->token_type == TT_VAR) {
        int ref = var_ref(B);
        putback(B);
        uint8_t kind = B->vars[REF_VAR(ref)].kind;
        if (mask & (1u << (kind > K_SYS ? K_SYS : kind))) {
            return ref;
        }
    }
    bas_error(B, msg, NULL);
}

#define M_NUM   (1u << K_NUM)
#define M_STR   (1u << K_STR)
#define M_GATE  (1u << K_GATE)

/******************************************************************************/
// Timers: assignments made by AFTER

static void timer_cancel(basic_t *B, int idx) {
    for (int i = 0; i < TIMERS_MAX; i++) {
        if (B->timers[i].var == idx) {
            B->timers[i].var = -1;
            B->timers[i].value = MP_OBJ_NULL;
        }
    }
}

static void timer_set(basic_t *B, int idx, mp_obj_t value, mp_obj_t secs) {
    if (B->vars[idx].kind == K_NUM) {
        need_num(B, value);
    }
    mp_obj_t due = ticks_after(B, secs);
    if (B->state == ST_STOPPED) {
        return;
    }
    timer_cancel(B, idx);
    for (int i = 0; i < TIMERS_MAX; i++) {
        if (B->timers[i].var < 0) {
            B->timers[i].var = (int16_t)idx;
            B->timers[i].value = value;
            B->timers[i].due = due;
            B->timers[i].line = B->cl;
            return;
        }
    }
    bas_error(B, "Too many AFTER timers", NULL);
}

// Make the assignments that are due. Returns the milliseconds until the next
// one, -1 if there is none.
static mp_int_t timers_service(basic_t *B) {
    mp_int_t next = -1;
    mp_obj_t now = MP_OBJ_NULL;
    for (int i = 0; i < TIMERS_MAX; i++) {
        btimer_t *t = &B->timers[i];
        if (t->var < 0) {
            continue;
        }
        if (now == MP_OBJ_NULL) {
            now = ticks_now(B);
        }
        mp_int_t left = ticks_left(t->due, now);
        if (left <= 0) {
            int idx = t->var;
            mp_obj_t value = t->value;
            const char *cl = B->cl;
            t->var = -1;
            t->value = MP_OBJ_NULL;
            // If the assignment fails (a gate the host will not write), the
            // error is told as the AFTER statement's, not as that of the
            // statement the program happens to be at.
            B->cl = t->line;
            var_assign(B, idx, value);
            B->cl = cl;
        } else if (next < 0 || left < next) {
            next = left;
        }
    }
    return next;
}

/******************************************************************************/
// Expressions
//
// The functions here are entered with the first token of what they parse
// already read, and return with the token that follows it read.

// Is the current token a binary operator? Returns its precedence, 0 if not.
static int binop_info(basic_t *B, int *op) {
    if (B->token_type == TT_CMD) {
        switch (B->tok) {
            case T_OR:
                *op = OP_OR;
                return P_OR;
            case T_AND:
                *op = OP_AND;
                return P_AND;
            case T_XOR:
                *op = OP_XOR;
                return P_XOR;
            case T_MIN:
                *op = OP_MIN;
                return P_MIN;
            case T_MAX:
                *op = OP_MAX;
                return P_MAX;
        }
        return 0;
    }
    if (B->token_type != TT_DELIM) {
        return 0;
    }
    char b = B->token[1];
    switch (B->token[0]) {
        case '=':
            *op = MP_BINARY_OP_EQUAL;
            return P_REL;
        case '<':
            if (b == '<') {
                *op = OP_SHL;
                return P_SHL;
            }
            *op = b == '>' ? MP_BINARY_OP_NOT_EQUAL : b == '=' ? MP_BINARY_OP_LESS_EQUAL : MP_BINARY_OP_LESS;
            return P_REL;
        case '>':
            if (b == '>') {
                *op = OP_SHR;
                return P_SHR;
            }
            *op = b == '=' ? MP_BINARY_OP_MORE_EQUAL : MP_BINARY_OP_MORE;
            return P_REL;
        case '|':
            *op = OP_BOR;
            return P_BOR;
        case '&':
            *op = OP_BAND;
            return P_BAND;
        case '+':
            *op = MP_BINARY_OP_ADD;
            return P_ADD;
        case '-':
            *op = MP_BINARY_OP_SUBTRACT;
            return P_ADD;
        case '*':
            *op = MP_BINARY_OP_MULTIPLY;
            return P_MUL;
        case '/':
            *op = MP_BINARY_OP_TRUE_DIVIDE;
            return P_MUL;
        case '%':
            *op = MP_BINARY_OP_MODULO;
            return P_MUL;
        case '^':
            *op = MP_BINARY_OP_POWER;
            return P_POW;
    }
    return 0;
}

static mp_obj_t apply(basic_t *B, int op, mp_obj_t l, mp_obj_t r) {
    bool ls = mp_obj_is_str(l), rs = mp_obj_is_str(r);
    switch (op) {
        case OP_OR:
            return new_bool(mp_obj_is_true(l) || mp_obj_is_true(r));
        case OP_AND:
            return new_bool(mp_obj_is_true(l) && mp_obj_is_true(r));
        case MP_BINARY_OP_EQUAL:
        case MP_BINARY_OP_NOT_EQUAL:
            if (ls != rs) {
                // A string and a number are never equal.
                return new_bool(op == MP_BINARY_OP_NOT_EQUAL);
            }
            return new_bool(op_true(op, l, r));
        case MP_BINARY_OP_LESS:
        case MP_BINARY_OP_MORE:
        case MP_BINARY_OP_LESS_EQUAL:
        case MP_BINARY_OP_MORE_EQUAL:
            if (ls != rs) {
                bas_error(B, "Can not compare a string and a number", NULL);
            }
            return new_bool(op_true(op, l, r));
        case MP_BINARY_OP_ADD:
        case MP_BINARY_OP_SUBTRACT:
        case MP_BINARY_OP_MULTIPLY:
            if (op == MP_BINARY_OP_ADD && ls && rs) {
                // Strings are joined.
                mp_obj_t s = mp_binary_op(MP_BINARY_OP_ADD, l, r);
                size_t n;
                mp_obj_str_get_data(s, &n);
                if (n > STR_MAX) {
                    bas_error(B, "String too big", NULL);
                }
                return s;
            }
            need_num(B, l);
            need_num(B, r);
            return int_limit(mp_binary_op(op, l, r));
        case MP_BINARY_OP_TRUE_DIVIDE:
            need_num(B, l);
            need_num(B, r);
            if (!mp_obj_is_true(r)) {
                // The original gave zero. A wrong number that looks right is
                // the worst thing to hand to whatever the program controls.
                bas_error(B, "Division by zero", NULL);
            }
            return mp_binary_op(op, l, r);
        case MP_BINARY_OP_MODULO: {
            // Of the whole parts, whatever their size: a counter of energy
            // or of milliseconds goes past 32 bits in a matter of weeks. The
            // remainder has the sign of what is divided, as it has in C.
            mp_obj_t a = to_whole(B, l), b = to_whole(B, r);
            if (!mp_obj_is_true(b)) {
                bas_error(B, "Division by zero", NULL);
            }
            bool neg = mp_obj_is_true(mp_binary_op(MP_BINARY_OP_LESS, a, MP_OBJ_NEW_SMALL_INT(0)));
            mp_obj_t m = mp_binary_op(MP_BINARY_OP_MODULO, mp_unary_op(MP_UNARY_OP_ABS, a), mp_unary_op(MP_UNARY_OP_ABS, b));
            return neg ? mp_unary_op(MP_UNARY_OP_NEGATIVE, m) : m;
        }
        case MP_BINARY_OP_POWER:
            need_num(B, l);
            need_num(B, r);
            if (!mp_obj_is_true(l) && mp_obj_is_true(mp_binary_op(MP_BINARY_OP_LESS, r, MP_OBJ_NEW_SMALL_INT(0)))) {
                // Zero to a negative power is one divided by zero, and is
                // said the way the division says it.
                bas_error(B, "Division by zero", NULL);
            }
            if (mp_obj_is_small_int(l) && mp_obj_is_small_int(r)) {
                mp_int_t e = MP_OBJ_SMALL_INT_VALUE(r);
                if (e >= 0 && e <= 63) {
                    return int_limit(mp_binary_op(op, l, r));
                }
            }
            l = mp_binary_op(op, to_float(l), to_float(r));
            if (!is_float(l)) {
                // Python answers with a complex number, which is no number
                // of the language: nothing could be done with it.
                bas_error(B, "Negative number to a power that is not whole", NULL);
            }
            return l;
        case OP_XOR:
            return new_i32(to_i32(B, l) ^ to_i32(B, r));
        case OP_BOR:
            return new_i32(to_i32(B, l) | to_i32(B, r));
        case OP_BAND:
            return new_i32(to_i32(B, l) & to_i32(B, r));
        case OP_SHL: {
            int32_t a = to_i32(B, l), n = to_count(B, r);
            return new_i32((n < 0 || n > 31) ? 0 : (int32_t)((uint32_t)a << n));
        }
        case OP_SHR: {
            int32_t a = to_i32(B, l), n = to_count(B, r);
            return new_i32(a >> (n < 0 ? 0 : n > 31 ? 31 : n));
        }
        case OP_MIN:
        case OP_MAX:
            need_num(B, l);
            need_num(B, r);
            return op_true(op == OP_MIN ? MP_BINARY_OP_LESS : MP_BINARY_OP_MORE, l, r) ? l : r;
    }
    return l;
}

// Can the current token start an expression?
static bool starts_expr(basic_t *B) {
    switch (B->token_type) {
        case TT_VAR:
        case TT_NUM:
        case TT_QUOTE:
            return true;
        case TT_DELIM:
            return tok_is(B, '(') || tok_is(B, '-') || tok_is(B, '+') || tok_is(B, '~');
        case TT_CMD:
            return B->tok == T_NOT || (B->tok >= T_ABS && B->tok <= T_WORD);
    }
    return false;
}

// Did a Python function return something to await, instead of a value? That
// is a coroutine (what calling an `async def` function gives) or an object
// made to be awaited.
static bool is_awaitable(mp_obj_t o) {
    if (o == mp_const_none || mp_obj_is_small_int(o) || mp_obj_is_str(o)) {
        return false;
    }
    const mp_obj_type_t *t = mp_obj_get_type(o);
    if (t == bas_g.t_float || t == bas_g.t_int) {
        return false;
    }
    mp_obj_t dest[2];
    mp_load_method_maybe(o, MP_QSTR_send, dest);
    if (dest[0] == MP_OBJ_NULL) {
        mp_load_method_maybe(o, MP_QSTR___next__, dest);
    }
    if (dest[0] == MP_OBJ_NULL) {
        mp_load_method_maybe(o, MP_QSTR___await__, dest);
    }
    return dest[0] != MP_OBJ_NULL;
}

// Call the word of the current token and return what the Python function
// returned. With `paren` the arguments are in parentheses (a word inside an
// expression), otherwise they go up to the end of the statement.
static mp_obj_t word_call(basic_t *B, bool paren) {
    mp_obj_t fun = B->words[B->word].fun;
    mp_obj_t args[ARGS_MAX];
    size_t n = 0;
    get_token(B);
    bool open = paren && tok_is(B, '(');
    bool have = paren ? open : starts_expr(B);
    if (open) {
        get_token(B);
        have = !tok_is(B, ')');
    }
    while (have) {
        if (n >= ARGS_MAX) {
            bas_error(B, "Too many arguments", NULL);
        }
        args[n++] = expr(B, P_OR);
        have = tok_is(B, ',');
        if (have) {
            get_token(B);
        }
    }
    if (open) {
        if (!tok_is(B, ')')) {
            bas_error(B, "Unbalanced parentheses", NULL);
        }
        get_token(B);
    }
    // A word without arguments: nothing was put in `args`, and with n == 0
    // nothing of it is read.
    // cppcheck-suppress uninitvar
    return host_call(B, fun, n, args);
}

static mp_obj_t primary(basic_t *B) {
    mp_obj_t v;
    switch (B->token_type) {
        case TT_DELIM:
            if (tok_is(B, '(')) {
                get_token(B);
                v = expr(B, P_OR);
                if (!tok_is(B, ')')) {
                    bas_error(B, "Unbalanced parentheses", NULL);
                }
                get_token(B);
                return v;
            }
            if (B->tok == T_EOL || B->tok == T_FINISHED) {
                bas_error(B, "Expression expected", NULL);
            }
            break;
        case TT_VAR:
            return var_read(B, var_ref(B));
        case TT_NUM: {
            size_t used;
            v = parse_number(B->token, B->toklen, &used);
            if (used != B->toklen) {
                bas_error(B, "Invalid number (%s)", B->token);
            }
            get_token(B);
            return v;
        }
        case TT_QUOTE:
            v = text_obj(B->token, B->toklen);
            get_token(B);
            return v;
        case TT_CMD:
            if (B->tok == T_WORD) {
                v = word_call(B, true);
                if (is_awaitable(v)) {
                    bas_error(B, "An async word must be the whole statement, or all that is assigned", NULL);
                }
                return norm_value(B, v);
            }
            if (B->tok == T_UBOUND) {
                // UBOUND(array): the number of its last element.
                get_token(B);
                bool open = tok_is(B, '(');
                if (open) {
                    get_token(B);
                }
                if (!open || B->token_type != TT_VAR) {
                    bas_error(B, "UBOUND needs the name of an array in parentheses", NULL);
                }
                int idx = var_get(B);
                if (!is_array(B->vars[idx].val)) {
                    var_error(B, "(%s) is not an array", idx);
                }
                get_token(B);
                if (!tok_is(B, ')')) {
                    bas_error(B, "Unbalanced parentheses", NULL);
                }
                get_token(B);
                return MP_OBJ_NEW_SMALL_INT((mp_int_t)array_len(B->vars[idx].val) - 1);
            }
            break;
    }
    bas_error(B, "(%s) is not a number or variable", B->token);
}

// Signs, functions and what they apply to.
static mp_obj_t prefix(basic_t *B) {
    if (tok_is(B, '-') || tok_is(B, '+') || tok_is(B, '~')) {
        char c = B->token[0];
        deeper(B);
        get_token(B);
        mp_obj_t v = prefix(B);
        B->depth--;
        if (c == '~') {
            return new_i32(~to_i32(B, v));
        }
        need_num(B, v);
        return c == '-' ? int_limit(mp_unary_op(MP_UNARY_OP_NEGATIVE, v)) : v;
    }
    if (B->token_type == TT_CMD && B->tok >= T_ABS && B->tok <= T_CLOCK) {
        uint8_t f = B->tok;
        get_token(B);
        if (f >= T_YEAR) {
            // These take no argument: one in parentheses is read and ignored,
            // as programs for the original wrote HOUR(0).
            if (tok_is(B, '(')) {
                get_token(B);
                if (!tok_is(B, ')')) {
                    expr(B, P_OR);
                }
                if (!tok_is(B, ')')) {
                    bas_error(B, "Unbalanced parentheses", NULL);
                }
                get_token(B);
            }
            if (f == T_CLOCK) {
                return clock_count(B, 0);
            }
            return time_item(time_tuple(B, true), f - T_YEAR);
        }
        mp_obj_t v = primary(B);
        need_num(B, v);
        mp_obj_t fun;
        switch (f) {
            case T_ABS:
                return int_limit(mp_unary_op(MP_UNARY_OP_ABS, v));
            case T_SIN:
                fun = bas_g.f_sin;
                break;
            case T_COS:
                fun = bas_g.f_cos;
                break;
            case T_FLOOR:
                fun = bas_g.f_floor;
                break;
            case T_SQRT:
                fun = bas_g.f_sqrt;
                break;
            case T_LOG:
                fun = bas_g.f_log10;
                break;
            default:
                fun = bas_g.f_log;
                break;
        }
        return int_limit(mp_call_function_n_kw(fun, 1, 0, &v));
    }
    return primary(B);
}

// The operators that follow a first operand that has been evaluated.
static mp_obj_t expr_tail(basic_t *B, mp_obj_t lhs, int minprec) {
    for (;;) {
        int op = 0;
        int prec = binop_info(B, &op);
        if (prec == 0 || prec < minprec) {
            return lhs;
        }
        get_token(B);
        // Operators of equal precedence go left to right, except ^.
        mp_obj_t rhs = expr(B, prec == P_POW ? prec : prec + 1);
        lhs = apply(B, op, lhs, rhs);
    }
}

static mp_obj_t expr(basic_t *B, int minprec) {
    deeper(B);
    mp_obj_t lhs;
    if (B->token_type == TT_CMD && B->tok == T_NOT) {
        // NOT applies to a whole comparison: NOT A = B is NOT (A = B).
        get_token(B);
        lhs = new_bool(!mp_obj_is_true(expr(B, P_REL)));
    } else {
        lhs = prefix(B);
    }
    lhs = expr_tail(B, lhs, minprec);
    B->depth--;
    return lhs;
}

// An expression, for statements: nothing is read before, and the token that
// follows the expression is given back.
static mp_obj_t get_exp(basic_t *B) {
    get_token(B);
    mp_obj_t v = expr(B, P_OR);
    putback(B);
    return v;
}

static mp_obj_t get_num(basic_t *B) {
    mp_obj_t v = get_exp(B);
    need_num(B, v);
    return v;
}

static size_t sbuf_add(basic_t *B, size_t len, const char *s, size_t n) {
    if (len + n > STR_MAX) {
        bas_error(B, "String too big", NULL);
    }
    BAS_MEMCPY(B->sbuf + len, s, n);
    return len + n;
}

static inline bool is_sep(basic_t *B) {
    return tok_is(B, ';') || tok_is(B, ',');
}

// A list as PRINT takes it: expressions separated by ';' or ',', whose texts
// are joined in B->sbuf. Returns the length. `first`, if not MP_OBJ_NULL, is
// the value of the first operand of the list, already evaluated.
static size_t list_build(basic_t *B, mp_obj_t first) {
    size_t len = 0;
    char nb[NUM_TEXT];
    for (;;) {
        mp_obj_t v = MP_OBJ_NULL;
        if (first != MP_OBJ_NULL) {
            v = expr_tail(B, first, P_OR);
            first = MP_OBJ_NULL;
        } else if (B->token_type == TT_QUOTE) {
            // A literal on its own is copied without making an object of it.
            const char *save = B->tstart;
            size_t n = B->toklen;
            int op;
            len = sbuf_add(B, len, B->token, n);
            get_token(B);
            if (binop_info(B, &op) != 0) {
                len -= n;
                B->prog = save;
                get_token(B);
                v = expr(B, P_OR);
            }
        } else if (starts_expr(B)) {
            v = expr(B, P_OR);
        } else if (!is_sep(B)) {
            break;
        }
        if (v != MP_OBJ_NULL) {
            size_t n;
            const char *s = val_text(B, v, nb, &n);
            len = sbuf_add(B, len, s, n);
        }
        if (!is_sep(B)) {
            break;
        }
        get_token(B);
    }
    return len;
}

/******************************************************************************/
// Output

static void emit(basic_t *B, const char *s, size_t len) {
    if (len == 0) {
        return;
    }
    if (B->cb_out != mp_const_none) {
        mp_obj_t text = text_obj(s, len);
        host_call(B, B->cb_out, 1, &text);
    } else {
        mp_plat_print.print_strn(mp_plat_print.data, s, len);
    }
}

/******************************************************************************/
// Statements
//
// These read their own tokens and give back the one they do not use.

// Put the result of a word, or of INPUT, where it belongs.
static void result_store(basic_t *B, mp_obj_t r, int dest) {
    if (dest == DEST_RESULT) {
        if (r == mp_const_none) {
            return;
        }
        r = norm_value(B, r);
        int idx = mp_obj_is_str(r) ? B->v_sresult : B->v_result;
        if (idx >= 0) {
            slot_set(B, idx, r);
        }
        return;
    }
    int ref = dest & ~DEST_INPUT;
    uint8_t kind = B->vars[REF_VAR(ref)].kind;
    if (r == mp_const_none && kind == K_STR) {
        r = B->empty;
    }
    r = norm_value(B, r);
    if ((dest & DEST_INPUT) && kind != K_STR && mp_obj_is_str(r)) {
        size_t n;
        const char *s = mp_obj_str_get_data(r, &n);
        r = text_to_num(B, s, n);
    }
    var_assign(B, ref, r);
}

// The same, for what a Python function has just returned: if it is an
// awaitable the program stops here until the host has awaited it.
static void result_take(basic_t *B, mp_obj_t r, int dest) {
    if (is_awaitable(r)) {
        if (state_to(B, ST_AWAITING)) {
            B->pending = r;
            B->pend_dest = dest;
        }
    } else {
        result_store(B, r, dest);
    }
}

static void exec_assign(basic_t *B) {
    get_token(B);
    int ref = var_ref(B);
    int idx = REF_VAR(ref);
    uint8_t kind = B->vars[idx].kind;
    if (kind >= K_SYS) {
        var_error(B, "(%s) is read only", idx);
    }
    if (!tok_is(B, '=')) {
        // A name that is not followed by '=' is most often a mistyped command.
        var_error(B, "Unknown command, or equals sign missing (%s)", idx);
    }
    get_token(B);
    mp_obj_t first = MP_OBJ_NULL, v;
    if (B->token_type == TT_CMD && B->tok == T_WORD) {
        // X = WORD(...): the word may be async, and then the assignment is
        // made when its result arrives.
        mp_obj_t r = word_call(B, true);
        if (is_awaitable(r)) {
            // Its value is not there yet, so nothing can be computed with it:
            // what is assigned later must be what the statement says. Refuse
            // now, before anything is awaited or stored.
            int op;
            if (binop_info(B, &op) != 0 || is_sep(B) || (B->token_type == TT_CMD && B->tok == T_AFTER)) {
                bas_error(B, "An async word must be the whole statement, or all that is assigned", NULL);
            }
            putback(B);
            result_take(B, r, ref);
            return;
        }
        first = (r == mp_const_none && kind == K_STR) ? B->empty : norm_value(B, r);
    }
    if (kind == K_STR) {
        // $X = list, as PRINT takes it.
        size_t n = list_build(B, first);
        v = text_obj(B->sbuf, n);
    } else if (first != MP_OBJ_NULL) {
        v = expr_tail(B, first, P_OR);
    } else {
        v = expr(B, P_OR);
    }
    if (B->token_type == TT_CMD && B->tok == T_AFTER && kind != K_STR) {
        if (ref != idx) {
            bas_error(B, "AFTER sets a variable, not an element of an array", NULL);
        }
        timer_set(B, idx, v, get_exp(B));
        return;
    }
    putback(B);
    var_assign(B, ref, v);
}

// DIM name(last) [, name(last)]...: make arrays whose elements are numbered
// from 0 to `last`, all of them 0 or "". An array that exists is made anew.
static void exec_dim(basic_t *B) {
    do {
        get_token(B);
        if (B->token_type != TT_VAR) {
            bas_error(B, "DIM needs the name of an array", NULL);
        }
        int idx = var_get(B);
        uint8_t kind = B->vars[idx].kind;
        if (kind > K_STR) {
            var_error(B, "(%s) can not be an array", idx);
        }
        get_token(B);
        if (!tok_is(B, '(')) {
            bas_error(B, "DIM needs the number of the last element in parentheses", NULL);
        }
        get_token(B);
        mp_int_t last = index_of(B, expr(B, P_OR));
        if (!tok_is(B, ')')) {
            bas_error(B, "Unbalanced parentheses", NULL);
        }
        if (last < 0 || !array_fits(B, idx, (size_t)last + 1)) {
            var_error(B, "Too many array elements (%s)", idx);
        }
        size_t n = (size_t)last + 1;
        mp_obj_t *items;
        mp_obj_t list = mp_obj_new_list(n, NULL);
        mp_obj_get_array(list, &n, &items);
        for (size_t i = 0; i < n; i++) {
            items[i] = kind == K_STR ? B->empty : MP_OBJ_NEW_SMALL_INT(0);
        }
        array_install(B, idx, list);
        get_token(B);
    } while (tok_is(B, ','));
    putback(B);
}

static void activity_end(basic_t *B) {
    B->ftos = 0;
    B->gtos = 0;
    state_to(B, ST_IDLE);
}

static void need_then(basic_t *B) {
    get_token(B);
    if (!(B->token_type == TT_CMD && B->tok == T_THEN)) {
        bas_error(B, "THEN expected", NULL);
    }
}

// An IF has two forms. When THEN ends the line it opens a block, which goes
// on to ENDIF and may have ELSEIF and ELSE parts, each starting a line:
//
//     IF A > 3 THEN
//         ...
//     ELSEIF A > 1 THEN
//         ...
//     ELSE
//         ...
//     ENDIF
//
// When something follows THEN, the IF is that line and no more, with an
// optional ELSE on the same line:
//
//     IF A > 3 THEN PRINT "big" ELSE PRINT "small"

// Does the line end after the THEN that was just read? A comment counts as
// the end. THEN is the current token before and after.
static bool then_ends_line(basic_t *B) {
    const char *then = B->tstart;
    get_token(B);
    bool ends = B->tok == T_EOL || B->tok == T_FINISHED || (B->token_type == TT_CMD && B->tok == T_REM);
    B->prog = then;
    get_token(B);
    return ends;
}

// Is the current token the first thing on its line?
static bool at_line_start(basic_t *B) {
    const char *p = B->tstart;
    while (p > B->text && (p[-1] == ' ' || p[-1] == '\t')) {
        p--;
    }
    return p == B->text || p[-1] == '\n' || p[-1] == '\r';
}

// Is the current token the first statement of its line? The label of the line
// may come before it. It is the current token before and after.
static bool heads_line(basic_t *B) {
    if (at_line_start(B)) {
        return true;
    }
    const char *here = B->tstart;
    const char *p = here;
    while (p > B->text && p[-1] != '\n' && p[-1] != '\r') {
        p--;
    }
    B->prog = p;
    get_token(B);                       // what the line starts with
    bool label = B->token_type == TT_NUM;
    get_token(B);                       // and what comes after that
    bool heads = label && B->tstart == here;
    B->prog = here;
    get_token(B);
    return heads;
}

// Skip the rest of one part of an IF block. With `to_else`, stop after
// whichever comes first of the block's ELSE, ELSEIF and ENDIF; without, after
// its ENDIF. Returns which of them it was.
static int skip_if_block(basic_t *B, bool to_else) {
    int nested = 1;
    for (;;) {
        skip_token(B);
        if (B->tok == T_FINISHED) {
            bas_error(B, "Block IF without ENDIF", NULL);
        }
        if (B->token_type != TT_CMD) {
            continue;
        }
        if (B->tok == T_IF) {
            // An IF inside what is skipped: a block of its own if its THEN
            // ends the line. If not, all of it is on this line.
            do {
                get_token(B);
            } while (B->tok != T_EOL && B->tok != T_FINISHED
                     && !(B->token_type == TT_CMD && (B->tok == T_THEN || B->tok == T_REM)));
            if (B->token_type == TT_CMD) {
                if (B->tok == T_THEN && then_ends_line(B)) {
                    nested++;
                } else {
                    find_eol(B);
                }
            }
        } else if (B->tok == T_ENDIF) {
            if (--nested == 0) {
                return T_ENDIF;
            }
        } else if ((B->tok == T_ELSE || B->tok == T_ELSEIF) && nested == 1 && to_else) {
            return B->tok;
        }
    }
}

// The condition of a single-line IF was false: go to what follows its ELSE,
// if it has one, or to the next line.
static void skip_line_if(basic_t *B) {
    int nested = 0;
    for (;;) {
        get_token(B);
        if (B->tok == T_EOL || B->tok == T_FINISHED) {
            return;
        }
        if (B->token_type != TT_CMD) {
            continue;
        }
        if (B->tok == T_REM) {
            find_eol(B);
            return;
        }
        if (B->tok == T_IF) {
            // An IF on the same line takes the next ELSE for itself.
            nested++;
        } else if (B->tok == T_ELSE && nested-- == 0) {
            return;
        }
    }
}

static void exec_if(basic_t *B) {
    mp_obj_t x = get_exp(B);
    need_then(B);
    if (mp_obj_is_true(x)) {
        return;
    }
    if (!then_ends_line(B)) {
        skip_line_if(B);
        return;
    }
    // A block: run the part of the first ELSEIF whose condition is true, or
    // the ELSE part, or nothing.
    while (skip_if_block(B, true) == T_ELSEIF) {
        B->cl = B->tstart;
        x = get_exp(B);
        need_then(B);
        if (mp_obj_is_true(x)) {
            return;
        }
    }
}

static void exec_when(basic_t *B) {
    if (!B->woken) {
        // Reached by the flow of the program, not woken by a gate: what was
        // running ends here, as at END. The line runs when it is woken, and
        // only then, or it would run twice when a program starts.
        activity_end(B);
        return;
    }
    B->woken = 0;
    mp_obj_t x = get_exp(B);
    need_then(B);
    if (!mp_obj_is_true(x)) {
        activity_end(B);
    }
}

// Skip to the NEXT of the loop the interpreter is in.
static void skip_loop(basic_t *B) {
    int nested = 1;
    for (;;) {
        skip_token(B);
        if (B->tok == T_FINISHED) {
            bas_error(B, "FOR without NEXT", NULL);
        }
        if (B->token_type != TT_CMD) {
            continue;
        }
        if (B->tok == T_FOR) {
            nested++;
        } else if (B->tok == T_NEXT && --nested == 0) {
            return;
        }
    }
}

static void exec_for(basic_t *B) {
    int idx = need_var(B, M_NUM | M_GATE, "FOR needs a numerical variable");
    if (idx != REF_VAR(idx)) {
        bas_error(B, "FOR needs a numerical variable", NULL);
    }
    get_token(B);
    if (!tok_is(B, '=')) {
        bas_error(B, "Equals sign expected", NULL);
    }
    mp_obj_t value = get_num(B);
    var_assign(B, idx, value);
    get_token(B);
    if (!(B->token_type == TT_CMD && B->tok == T_TO)) {
        bas_error(B, "TO expected", NULL);
    }
    mp_obj_t target = get_num(B);
    mp_obj_t step = MP_OBJ_NEW_SMALL_INT(1);
    get_token(B);
    if (B->token_type == TT_CMD && B->tok == T_STEP) {
        step = get_num(B);
    } else {
        putback(B);
    }
    if (!mp_obj_is_true(step)) {
        bas_error(B, "STEP value can not be zero", NULL);
    }
    bool up = op_true(MP_BINARY_OP_MORE, step, MP_OBJ_NEW_SMALL_INT(0));
    if (!op_true(up ? MP_BINARY_OP_LESS_EQUAL : MP_BINARY_OP_MORE_EQUAL, value, target)) {
        skip_loop(B);
        return;
    }
    // A loop that was left with GOTO and is entered again takes its old place.
    for (int i = 0; i < B->ftos; i++) {
        if (B->fstack[i].loc == B->prog) {
            B->ftos = (uint8_t)i;
            break;
        }
    }
    if (B->ftos >= FOR_NEST) {
        bas_error(B, "Too many nested FOR loops", NULL);
    }
    bfor_t *f = &B->fstack[B->ftos++];
    f->loc = B->prog;
    f->target = target;
    f->step = step;
    f->var = (uint16_t)idx;
}

static void exec_next(basic_t *B) {
    if (B->ftos == 0) {
        bas_error(B, "NEXT without FOR", NULL);
    }
    bfor_t *f = &B->fstack[B->ftos - 1];
    mp_obj_t v = int_limit(mp_binary_op(MP_BINARY_OP_ADD, *var_slot(B, f->var), f->step));
    var_assign(B, f->var, v);
    bool up = op_true(MP_BINARY_OP_MORE, f->step, MP_OBJ_NEW_SMALL_INT(0));
    if (op_true(up ? MP_BINARY_OP_MORE : MP_BINARY_OP_LESS, v, f->target)) {
        B->ftos--;
    } else {
        B->prog = f->loc;
    }
}

static void exec_exitfor(basic_t *B) {
    if (B->ftos == 0) {
        bas_error(B, "EXITFOR without FOR", NULL);
    }
    B->ftos--;
    skip_loop(B);
}

static const char *label_find(basic_t *B, const char *name, size_t len) {
    for (int i = 0; i < B->nlabels; i++) {
        if (B->labels[i].len == len && same_name(B->labels[i].name, name, len)) {
            return B->labels[i].target;
        }
    }
    return NULL;
}

// The destination of GOTO and GOSUB.
static const char *get_label(basic_t *B) {
    get_token(B);
    const char *loc = label_find(B, B->token, B->toklen);
    if (loc == NULL) {
        bas_error(B, "Undefined label (%s)", B->token);
    }
    return loc;
}

static void exec_gosub(basic_t *B) {
    const char *loc = get_label(B);
    if (B->gtos >= SUB_NEST) {
        bas_error(B, "Too many nested GOSUBs", NULL);
    }
    B->gstack[B->gtos++] = B->prog;
    B->prog = loc;
}

static void exec_return(basic_t *B) {
    if (B->gtos == 0) {
        bas_error(B, "RETURN without GOSUB", NULL);
    }
    B->prog = B->gstack[--B->gtos];
}

static void exec_push(basic_t *B) {
    mp_obj_t v = get_exp(B);
    if (B->vtos >= STACK_MAX) {
        bas_error(B, "Program stack overflow", NULL);
    }
    B->vstack[B->vtos++] = v;
}

static void exec_pop(basic_t *B) {
    int idx = need_var(B, M_NUM | M_STR | M_GATE, "POP needs a variable");
    if (B->vtos == 0) {
        bas_error(B, "Program stack underflow", NULL);
    }
    mp_obj_t v = B->vstack[--B->vtos];
    B->vstack[B->vtos] = MP_OBJ_NULL;
    if (B->vars[REF_VAR(idx)].kind == K_STR && !mp_obj_is_str(v)) {
        bas_error(B, "String expected", NULL);
    }
    var_assign(B, idx, v);
}

static void exec_print(basic_t *B) {
    get_token(B);
    size_t n = list_build(B, MP_OBJ_NULL);
    putback(B);
    emit(B, B->sbuf, n);
}

// INPUT ["prompt",] variable
static void exec_input(basic_t *B) {
    mp_obj_t prompt = B->empty;
    get_token(B);
    if (B->token_type == TT_QUOTE) {
        prompt = text_obj(B->token, B->toklen);
        expect_comma(B);
    } else {
        putback(B);
    }
    int idx = need_var(B, M_NUM | M_STR | M_GATE, "INPUT needs a variable");
    if (B->cb_input == mp_const_none) {
        bas_error(B, "INPUT is not available", NULL);
    }
    mp_obj_t r = host_call(B, B->cb_input, 1, &prompt);
    result_take(B, r, idx | DEST_INPUT);
}

static void exec_wait(basic_t *B) {
    B->wake = ticks_after(B, get_exp(B));
    state_to(B, ST_WAITING);
}

// SETBIT, RESETBIT and TOGGLEBIT variable, bit
static void exec_bit(basic_t *B, uint8_t what) {
    int idx = need_var(B, M_NUM | M_GATE, "Numerical variable expected");
    expect_comma(B);
    int32_t bit = to_count(B, get_exp(B));
    int32_t val = to_i32(B, var_read(B, idx));
    if (bit >= 0 && bit <= 31) {
        uint32_t mask = (uint32_t)1 << bit;
        uint32_t u = (uint32_t)val;
        u = what == T_SETBIT ? (u | mask) : what == T_RESETBIT ? (u & ~mask) : (u ^ mask);
        val = (int32_t)u;
    }
    var_assign(B, idx, new_i32(val));
}

// STRCPY destination, list
static void exec_strcpy(basic_t *B) {
    int idx = need_var(B, M_STR | M_GATE, "Destination string must be a gate or a string variable");
    expect_comma(B);
    get_token(B);
    size_t n = list_build(B, MP_OBJ_NULL);
    putback(B);
    var_assign(B, idx, text_obj(B->sbuf, n));
}

// STRCAT $destination, list
static void exec_strcat(basic_t *B) {
    int idx = need_var(B, M_STR, "String variable expected");
    expect_comma(B);
    get_token(B);
    size_t n = list_build(B, MP_OBJ_NULL);
    putback(B);
    size_t cur;
    const char *s = mp_obj_str_get_data(*var_slot(B, idx), &cur);
    if (cur + n > STR_MAX) {
        bas_error(B, "String too big", NULL);
    }
    for (size_t i = n; i > 0; i--) {
        B->sbuf[cur + i - 1] = B->sbuf[i - 1];
    }
    BAS_MEMCPY(B->sbuf, s, cur);
    slot_set(B, idx, text_obj(B->sbuf, cur + n));
}

// STRCMP variable, string, string: the variable gets -1, 0 or 1.
static void exec_strcmp(basic_t *B) {
    int idx = need_var(B, M_NUM, "Numerical variable expected");
    expect_comma(B);
    mp_obj_t a = get_exp(B);
    expect_comma(B);
    mp_obj_t b = get_exp(B);
    char na[NUM_TEXT], nb[NUM_TEXT];
    size_t la, lb;
    const char *sa = val_text(B, a, na, &la);
    const char *sb = val_text(B, b, nb, &lb);
    int r = 0;
    for (size_t i = 0; r == 0; i++) {
        if (i == la || i == lb) {
            r = la == lb ? 0 : la < lb ? -1 : 1;
            break;
        }
        if (sa[i] != sb[i]) {
            r = (unsigned char)sa[i] < (unsigned char)sb[i] ? -1 : 1;
        }
    }
    slot_set(B, idx, MP_OBJ_NEW_SMALL_INT(r));
}

// STRLEN variable, string: the number of characters.
static void exec_strlen(basic_t *B) {
    int idx = need_var(B, M_NUM, "Numerical variable expected");
    expect_comma(B);
    char nb[NUM_TEXT];
    size_t n;
    const char *s = val_text(B, get_exp(B), nb, &n);
    slot_set(B, idx, MP_OBJ_NEW_SMALL_INT(utf8_chars(s, n)));
}

// UCASE $variable and LCASE $variable
static void exec_case(basic_t *B, bool upper) {
    int idx = need_var(B, M_STR, "String variable expected");
    size_t n;
    const char *s = mp_obj_str_get_data(*var_slot(B, idx), &n);
    // No string of the language is longer, but nothing is written to sbuf
    // without its length being looked at.
    if (n > STR_MAX) {
        bas_error(B, "String too big", NULL);
    }
    case_copy(B->sbuf, s, n, upper);
    slot_set(B, idx, mp_obj_new_str(B->sbuf, n));
}

// MID $destination, string, first, count: `count` characters from the
// `first`, which counts from 1.
static void exec_mid(basic_t *B) {
    int idx = need_var(B, M_STR, "String variable expected");
    expect_comma(B);
    mp_obj_t src = get_exp(B);
    expect_comma(B);
    int32_t first = to_count(B, get_exp(B));
    expect_comma(B);
    int32_t count = to_count(B, get_exp(B));
    if (first <= 0 || count <= 0) {
        bas_error(B, "Parameter should be greater than 0", NULL);
    }
    char nb[NUM_TEXT];
    size_t n;
    const char *s = val_text(B, src, nb, &n);
    const char *end = s + n;
    while (--first > 0 && s < end) {
        s = utf8_next(s, end);
    }
    const char *stop = s;
    while (count-- > 0 && stop < end) {
        stop = utf8_next(stop, end);
    }
    // `src` may be a string made for this statement alone, and by now `s`
    // points into its middle: the piece is copied before an object is made
    // out of it. See text_obj_clean().
    size_t take = (size_t)(stop - s);
    if (take > STR_MAX) {
        bas_error(B, "String too big", NULL);
    }
    BAS_MEMCPY(B->sbuf, s, take);
    slot_set(B, idx, text_obj(B->sbuf, take));
}

// STR $destination, base, expression: base 8, 16 or, if anything else, 10.
static void exec_str(basic_t *B) {
    int idx = need_var(B, M_STR, "String variable expected");
    expect_comma(B);
    int32_t base = to_count(B, get_exp(B));
    expect_comma(B);
    mp_obj_t v = get_num(B);
    char nb[NUM_TEXT];
    size_t n;
    if (base == 8 || base == 16) {
        n = fmt_base(nb, (uint32_t)to_i32(B, v), (unsigned int)base);
    } else {
        if (is_float(v)) {
            // The whole part, if 64 bits hold it. A number larger than that
            // stays as it is and is written as PRINT writes it (1e+300): its
            // digits would not fit, and the first of them alone would read
            // as another number.
            v = int_limit(mp_call_function_n_kw(bas_g.f_int, 1, 0, &v));
        }
        const char *s = val_text(B, v, nb, &n);
        (void)s;
    }
    slot_set(B, idx, mp_obj_new_str(nb, n));
}

// VAL variable, base, string
static void exec_val(basic_t *B) {
    int idx = need_var(B, M_NUM, "Numerical variable expected");
    expect_comma(B);
    int32_t base = to_count(B, get_exp(B));
    expect_comma(B);
    char nb[NUM_TEXT];
    size_t n;
    const char *s = val_text(B, get_exp(B), nb, &n);
    mp_obj_t v;
    if (base == 8 || base == 16) {
        size_t i = 0;
        uint32_t u = 0;
        while (i < n && (s[i] == ' ' || s[i] == '\t')) {
            i++;
        }
        // One sign, a minus or a plus, as in base 10.
        bool neg = i < n && s[i] == '-';
        if (neg || (i < n && s[i] == '+')) {
            i++;
        }
        if (base == 16 && i + 1 < n && s[i] == '0' && (s[i + 1] | 0x20) == 'x') {
            i += 2;
        }
        for (; i < n; i++) {
            int d = hex_val(s[i]);
            if (d < 0 || d >= base) {
                break;
            }
            u = u * (uint32_t)base + (uint32_t)d;
        }
        v = new_i32((int32_t)(neg ? (uint32_t)0 - u : u));
    } else {
        v = text_to_num(B, s, n);
    }
    slot_set(B, idx, v);
}

static void exec_decimalpoint(basic_t *B) {
    get_token(B);
    if (B->token_type != TT_QUOTE || B->toklen != 1) {
        bas_error(B, "DECIMALPOINT needs a string of one character", NULL);
    }
    B->decpoint = B->token[0];
}

// A word used as a statement: its result goes to RESULT or $RESULT.
static void exec_word(basic_t *B) {
    mp_obj_t r = word_call(B, false);
    putback(B);
    result_take(B, r, DEST_RESULT);
}

// Execute the statement the current token starts. Returns false if the token
// does not start one.
static bool statement(basic_t *B) {
    switch (B->tok) {
        case T_REM:
            find_eol(B);
            break;
        case T_PRINT:
            exec_print(B);
            break;
        case T_INPUT:
            exec_input(B);
            break;
        case T_IF:
            exec_if(B);
            break;
        case T_ELSE:
            // Reached after the statements of a true condition: jump over the
            // rest, which is the rest of the block or, for the ELSE of a
            // single-line IF, the rest of the line.
            if (heads_line(B)) {
                skip_if_block(B, false);
            } else {
                find_eol(B);
            }
            break;
        case T_ELSEIF:
            skip_if_block(B, false);
            break;
        case T_ENDIF:
            break;
        case T_WHEN:
            exec_when(B);
            break;
        case T_FOR:
            exec_for(B);
            break;
        case T_NEXT:
            exec_next(B);
            break;
        case T_EXITFOR:
            exec_exitfor(B);
            break;
        case T_GOTO:
            B->prog = get_label(B);
            break;
        case T_GOSUB:
            exec_gosub(B);
            break;
        case T_RETURN:
            exec_return(B);
            break;
        case T_END:
            activity_end(B);
            break;
        case T_EXIT:
            bas_stop(B);
            break;
        case T_PUSH:
            exec_push(B);
            break;
        case T_POP:
            exec_pop(B);
            break;
        case T_WAIT:
            exec_wait(B);
            break;
        case T_NOAFTER:
            timer_cancel(B, need_var(B, M_NUM | M_GATE, "Variable expected"));
            break;
        case T_READGATE:
            gate_read(B, need_var(B, M_GATE, "Gate name expected"));
            break;
        case T_TRACEALL:
            B->trace = 1;
            break;
        case T_NOTRACE:
            B->trace = 0;
            break;
        case T_DECIMALPOINT:
            exec_decimalpoint(B);
            break;
        case T_DIM:
            exec_dim(B);
            break;
        case T_STRCPY:
            exec_strcpy(B);
            break;
        case T_STRCAT:
            exec_strcat(B);
            break;
        case T_STRCMP:
            exec_strcmp(B);
            break;
        case T_STRLEN:
            exec_strlen(B);
            break;
        case T_UCASE:
        case T_LCASE:
            exec_case(B, B->tok == T_UCASE);
            break;
        case T_MID:
            exec_mid(B);
            break;
        case T_STR:
            exec_str(B);
            break;
        case T_VAL:
            exec_val(B);
            break;
        case T_SETBIT:
        case T_RESETBIT:
        case T_TOGGLEBIT:
            exec_bit(B, B->tok);
            break;
        case T_WORD:
            exec_word(B);
            break;
        default:
            return false;
    }
    return true;
}

static void trace_line(basic_t *B) {
    const char *p = B->tstart;
    size_t n = 0;
    while (p[n] && p[n] != 0x1a && p[n] != '\r' && p[n] != '\n' && n < STR_MAX) {
        n++;
    }
    emit(B, p, n);
    emit(B, "\n", 1);
}

// Execute statements while the program is READY, `budget` of them at most
// (no limit if it is negative).
static void exec(basic_t *B, mp_int_t *budget) {
    while (B->state == ST_READY && *budget != 0) {
        B->depth = 0;
        B->cl = B->prog;
        get_token(B);
        B->cl = B->tstart;
        // The end of a line, and the number that labels one, are not
        // statements: they do not count.
        if (B->tok == T_EOL || (B->token_type == TT_NUM && at_line_start(B))) {
            continue;
        }
        if (*budget > 0) {
            (*budget)--;
        }
        if (B->trace && B->tok != T_FINISHED) {
            trace_line(B);
        }
        switch (B->token_type) {
            case TT_VAR:
                putback(B);
                exec_assign(B);
                continue;
            case TT_DELIM:
                if (B->tok == T_FINISHED) {
                    activity_end(B);
                    continue;
                }
                break;
            case TT_CMD:
                if (statement(B)) {
                    continue;
                }
                break;
        }
        bas_error(B, "Syntax error (%s)", B->token);
    }
}

/******************************************************************************/
// Loading a program

// Go through the whole program once, before anything runs: check that blocks
// are balanced, find the labels, make the variables and note which gates each
// WHEN line depends on.
static void load(basic_t *B) {
    int nif = 0, nfor = 0, paren = 0, when = -1;
    int line_ifs = 0;       // single-line IFs of this line that may still get an ELSE
    uint32_t elses = 0;     // the open IF blocks that have had their ELSE, a bit each
    uint8_t cond = T_NONE;  // the keyword whose THEN is still to come
    bool in_when = false, bol = true;
    B->prog = B->text;
    for (;;) {
        B->cl = B->prog;
        get_token(B);
        bool first = bol;   // the first token of its line
        bool eol = false;
        bol = false;
        switch (B->token_type) {
            case TT_NUM:
                if (first) {
                    if (label_find(B, B->token, B->toklen) != NULL) {
                        bas_error(B, "Duplicate label (%s)", B->token);
                    }
                    TABLE_GROW(B, blabel_t, labels, nlabels, alabels, LABELS_MAX, "labels");
                    blabel_t *l = &B->labels[B->nlabels++];
                    l->name = B->tstart;
                    l->len = (uint8_t)B->toklen;
                    l->target = B->prog;
                }
                break;
            case TT_VAR: {
                int idx = var_get(B);
                if (in_when && B->vars[idx].kind == K_GATE) {
                    bool known = false;
                    for (int i = 0; i < B->ntrigs; i++) {
                        known = known || (B->trigs[i].var == idx && B->trigs[i].when == when);
                    }
                    if (!known) {
                        TABLE_GROW(B, btrig_t, trigs, ntrigs, atrigs, TRIGS_MAX, "gates in WHEN lines");
                        B->trigs[B->ntrigs].var = (uint16_t)idx;
                        B->trigs[B->ntrigs++].when = (uint16_t)when;
                    }
                }
                break;
            }
            case TT_DELIM:
                if (B->tok == T_EOL || B->tok == T_FINISHED) {
                    eol = true;
                } else if (tok_is(B, '(')) {
                    paren++;
                } else if (tok_is(B, ')') && --paren < 0) {
                    bas_error(B, "Unbalanced parentheses", NULL);
                }
                break;
            case TT_CMD:
                switch (B->tok) {
                    case T_REM:
                        find_eol(B);
                        eol = true;
                        break;
                    case T_IF:
                    case T_ELSEIF:
                    case T_WHEN:
                        if (cond != T_NONE) {
                            bas_error(B, "THEN expected", NULL);
                        }
                        cond = B->tok;
                        if (B->tok == T_WHEN) {
                            TABLE_GROW(B, bwhen_t, whens, nwhens, awhens, WHENS_MAX, "WHEN lines");
                            when = B->nwhens++;
                            B->whens[when].line = B->tstart;
                            B->whens[when].pending = 0;
                            in_when = true;
                        } else if (B->tok == T_ELSEIF) {
                            if (!heads_line(B)) {
                                bas_error(B, "ELSEIF must start a line", NULL);
                            }
                            if (nif == 0) {
                                bas_error(B, "ELSE, ELSEIF or ENDIF without IF", NULL);
                            }
                            if (elses & (1u << (nif - 1))) {
                                bas_error(B, "ELSEIF after ELSE", NULL);
                            }
                        }
                        break;
                    case T_THEN:
                        if (cond == T_NONE) {
                            bas_error(B, "THEN without IF or WHEN", NULL);
                        }
                        if (cond == T_IF) {
                            if (!then_ends_line(B)) {
                                line_ifs++;
                            } else if (line_ifs != 0) {
                                bas_error(B, "A block IF can not start inside a single-line IF", NULL);
                            } else {
                                if (nif >= IF_NEST) {
                                    bas_error(B, "Too many nested IF blocks", NULL);
                                }
                                elses &= ~(1u << nif);
                                nif++;
                            }
                        }
                        cond = T_NONE;
                        in_when = false;
                        break;
                    case T_ELSE:
                        if (heads_line(B)) {
                            // The ELSE of a block.
                            if (nif == 0) {
                                bas_error(B, "ELSE, ELSEIF or ENDIF without IF", NULL);
                            }
                            if (elses & (1u << (nif - 1))) {
                                bas_error(B, "ELSE after ELSE", NULL);
                            }
                            elses |= 1u << (nif - 1);
                        } else if (line_ifs-- == 0) {
                            bas_error(B, "ELSE without IF", NULL);
                        }
                        break;
                    case T_ENDIF:
                        if (!heads_line(B)) {
                            bas_error(B, "ENDIF must start a line", NULL);
                        }
                        if (--nif < 0) {
                            bas_error(B, "ELSE, ELSEIF or ENDIF without IF", NULL);
                        }
                        break;
                    case T_FOR:
                        nfor++;
                        break;
                    case T_NEXT:
                        if (--nfor < 0) {
                            bas_error(B, "NEXT without FOR", NULL);
                        }
                        break;
                }
                break;
        }
        if (eol) {
            if (cond != T_NONE) {
                bas_error(B, "THEN expected", NULL);
            }
            if (paren != 0) {
                bas_error(B, "Unbalanced parentheses", NULL);
            }
            cond = T_NONE;
            line_ifs = 0;
            in_when = false;
            bol = true;
            if (B->tok == T_FINISHED) {
                break;
            }
        }
    }
    B->cl = NULL;
    if (nfor != 0) {
        bas_error(B, "FOR without NEXT", NULL);
    }
    if (nif != 0) {
        bas_error(B, "IF without ENDIF", NULL);
    }
    // Every label a GOTO or GOSUB names must exist.
    B->prog = B->text;
    for (;;) {
        B->cl = B->prog;
        skip_token(B);
        if (B->tok == T_FINISHED) {
            break;
        }
        if (B->token_type == TT_CMD && (B->tok == T_GOTO || B->tok == T_GOSUB)) {
            get_label(B);
        }
    }
    B->v_result = (int16_t)var_find(B, "RESULT", 6);
    B->v_sresult = (int16_t)var_find(B, "$RESULT", 7);
    B->prog = B->text;
    B->cl = B->text;
    B->state = ST_READY;
}

/******************************************************************************/
// Running

// The WHEN line to run now, -1 if none is due. Lines that are due take
// turns: the search starts after the one that ran last, so that a line that
// is woken again every time it runs (a reading that never rests) cannot keep
// the others from running. When none is due the turn goes back to the first,
// and lines that are woken together run in the order they are written.
#if WHENS_MAX > 255
#error "when_turn does not hold the number of a WHEN line"
#endif
static int when_pending(basic_t *B) {
    int w = B->when_turn;
    for (int i = 0; i < B->nwhens; i++, w++) {
        if (w >= B->nwhens) {
            w = 0;
        }
        if (B->whens[w].pending) {
            B->when_turn = (uint8_t)(w + 1);
            return w;
        }
    }
    B->when_turn = 0;
    return -1;
}

// What Basic.run() does and returns: None if there is nothing to do until
// something happens, the milliseconds to wait before the next call, or the
// awaitable the program waits for.
static mp_obj_t run_inner(basic_t *B, mp_int_t budget) {
    for (;;) {
        mp_int_t next = timers_service(B);
        if (B->state == ST_WAITING) {
            mp_int_t left = ticks_left(B->wake, ticks_now(B));
            if (left > 0) {
                return MP_OBJ_NEW_SMALL_INT(next >= 0 && next < left ? next : left);
            }
            state_to(B, ST_READY);
        }
        if (B->state == ST_IDLE) {
            int w = when_pending(B);
            if (w >= 0) {
                B->whens[w].pending = 0;
                B->prog = B->whens[w].line;
                B->woken = 1;
                B->state = ST_READY;
            } else if (B->nwhens == 0 && next < 0) {
                // Nothing can make this program run again.
                bas_stop(B);
            } else {
                return next >= 0 ? MP_OBJ_NEW_SMALL_INT(next) : mp_const_none;
            }
        }
        if (B->state == ST_AWAITING) {
            return B->pending;
        }
        if (B->state == ST_STOPPED) {
            return mp_const_none;
        }
        if (budget == 0) {
            return MP_OBJ_NEW_SMALL_INT(0);
        }
        exec(B, &budget);
    }
}

// An exception left the program: stop it. If the exception is not ours it
// came from Python (a word, a callback, an operation of the runtime) and is
// reported as BasicError(message, line, exception). What is not an Exception
// (KeyboardInterrupt, SystemExit, a cancelled task) goes through as it is.
static MP_NORETURN void run_failed(basic_t *B, mp_obj_t exc, uint8_t busy, const char *at) {
    // `busy` is what it was before the call that failed: poll() may be
    // called by a word, from inside a run() that goes on after it.
    B->busy = busy;
    bas_stop(B);
    if (mp_obj_get_type(exc) != &BAS_ERROR_TYPE) {
        mp_obj_t a[3] = { exc, MP_OBJ_FROM_PTR(&mp_type_Exception), exc };
        if (mp_obj_is_true(mp_call_function_n_kw(bas_g.f_isinstance, 2, 0, a))) {
            // Its text, or the name of its type if it has none: an exception
            // of the host's own may even fail when asked for it.
            size_t n = 0;
            nlr_buf_t nlr;
            if (nlr_push(&nlr) == 0) {
                a[0] = mp_call_function_n_kw(MP_OBJ_FROM_PTR(&mp_type_str), 1, 0, &exc);
                mp_obj_str_get_data(a[0], &n);
                nlr_pop();
            }
            if (n == 0) {
                a[0] = MP_OBJ_NEW_QSTR(mp_obj_get_type(exc)->name);
            }
            a[1] = mp_obj_new_int(line_of(B, at));
            error_raise(3, a, exc);
        }
    }
    nlr_raise(exc);
}

// A method did not run to its end. Was that because the host stopped the
// program from inside it? Then there is no error to tell: the method returns
// as it does for a program that is stopped.
static bool stopped_inside(basic_t *B) {
    bool was = B->quit;
    B->quit = 0;
    return was;
}

// Every method starts here: so that is where the stack is looked at.
static basic_t *get_self(mp_obj_t self_in) {
    basic_t *B = (basic_t *)MP_OBJ_TO_PTR(self_in);
    STACK_CHECK(B->stack);
    // Counted again from here at every call: another thread has another stack.
    B->stack_low = (uintptr_t)__builtin_frame_address(0);
    // Set only for the moment it takes abandon() to get back to the method
    // that is running: never when a method starts.
    B->quit = 0;
    return B;
}

static mp_obj_t basic_run(size_t n_args, const mp_obj_t *args) {
    basic_t *B = get_self(args[0]);
    mp_int_t budget = n_args > 1 ? host_int(args[1]) : DEFAULT_STEPS;
    if (B->busy) {
        mp_raise_msg(&mp_type_RuntimeError, MP_ERROR_TEXT("program is already running"));
    }
    B->busy = 1;
    nlr_buf_t nlr;
    if (nlr_push(&nlr) == 0) {
        clock_count(B, CLOCK_FOLD_MS);
        mp_obj_t r = run_inner(B, budget);
        nlr_pop();
        B->busy = 0;
        return r;
    }
    if (stopped_inside(B)) {
        B->busy = 0;
        return mp_const_none;
    }
    run_failed(B, MP_OBJ_FROM_PTR(nlr.ret_val), 0, B->cl);
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(basic_run_obj, 1, 2, basic_run);

// Basic.resume(value): the result of the awaitable run() returned. An
// exception instance means that awaiting it failed.
static mp_obj_t basic_resume(mp_obj_t self_in, mp_obj_t value) {
    basic_t *B = get_self(self_in);
    if (B->state != ST_AWAITING || B->busy) {
        mp_raise_msg(&mp_type_RuntimeError, MP_ERROR_TEXT("program is not waiting for a result"));
    }
    int dest = B->pend_dest;
    B->pending = MP_OBJ_NULL;
    B->state = ST_READY;
    B->busy = 1;
    nlr_buf_t nlr;
    if (nlr_push(&nlr) == 0) {
        mp_obj_t a[2] = { value, MP_OBJ_FROM_PTR(&mp_type_Exception) };
        if (mp_obj_is_true(mp_call_function_n_kw(bas_g.f_isinstance, 2, 0, a))) {
            nlr_raise(value);
        }
        result_store(B, value, dest);
        nlr_pop();
        B->busy = 0;
        return mp_const_none;
    }
    if (stopped_inside(B)) {
        B->busy = 0;
        return mp_const_none;
    }
    run_failed(B, MP_OBJ_FROM_PTR(nlr.ret_val), 0, B->cl);
}
static MP_DEFINE_CONST_FUN_OBJ_2(basic_resume_obj, basic_resume);

// The gate the host calls `name`, -1 if the program does not use it.
static int gate_find(basic_t *B, mp_obj_t name) {
    size_t len;
    const char *s = mp_obj_str_get_data(name, &len);
    for (int i = 0; i < B->nvars; i++) {
        bvar_t *v = &B->vars[i];
        if (v->kind == K_GATE && v->len == len + 1 && same_name(v->name + 1, s, len)) {
            return i;
        }
    }
    return -1;
}

// Basic.update(name, value): the host tells that a gate has a new value.
// Returns True if WHEN lines are now due, that is, if run() has work to do.
static mp_obj_t basic_update(mp_obj_t self_in, mp_obj_t name, mp_obj_t value) {
    basic_t *B = get_self(self_in);
    int idx = gate_find(B, name);
    if (idx < 0 || B->state == ST_STOPPED) {
        return mp_const_false;
    }
    value = host_value(value);
    if (value == MP_OBJ_NULL) {
        mp_raise_TypeError(MP_ERROR_TEXT("a gate holds a number or a str"));
    }
    B->vars[idx].val = value;
    return mp_obj_new_bool(gate_changed(B, idx, value));
}
static MP_DEFINE_CONST_FUN_OBJ_3(basic_update_obj, basic_update);

// Basic.poll(): read, with the `read` callback, the gates that WHEN lines
// name. Returns True if any of them changed. A callback that fails stops the
// program with BasicError, as it does when the program itself reads a gate.
static mp_obj_t basic_poll(mp_obj_t self_in) {
    basic_t *B = get_self(self_in);
    if (B->cb_read == mp_const_none || B->state == ST_STOPPED) {
        return mp_const_false;
    }
    uint8_t busy = B->busy;
    const char *cl = B->cl;
    nlr_buf_t nlr;
    if (nlr_push(&nlr) == 0) {
        bool any = false;
        for (int i = 0; i < B->nvars; i++) {
            int when = -1;
            for (int j = 0; j < B->ntrigs && when < 0; j++) {
                if (B->trigs[j].var == i) {
                    when = B->trigs[j].when;
                }
            }
            if (when < 0) {
                continue;
            }
            // If it cannot be read, the error is told as the first WHEN
            // line's that names it: the program may be anywhere just now.
            B->cl = B->whens[when].line;
            mp_obj_t v = norm_value(B, host_call(B, B->cb_read, 1, &B->vars[i].pyname));
            B->vars[i].val = v;
            any = gate_changed(B, i, v) || any;
        }
        B->cl = cl;
        nlr_pop();
        return mp_obj_new_bool(any);
    }
    // A word may have called poll(): the statement it belongs to is still the
    // one in progress, and what it does next is told with its own line.
    const char *at = B->cl;
    B->cl = cl;
    if (stopped_inside(B)) {
        return mp_const_false;
    }
    run_failed(B, MP_OBJ_FROM_PTR(nlr.ret_val), busy, at);
}
static MP_DEFINE_CONST_FUN_OBJ_1(basic_poll_obj, basic_poll);

// Basic.tick(): make the AFTER assignments that are due. Returns the
// milliseconds to the next one, None if none is waiting. run() does this
// itself: tick() is for the time a program spends awaiting a word, when
// nobody calls run().
static mp_obj_t basic_tick(mp_obj_t self_in) {
    basic_t *B = get_self(self_in);
    if (B->busy) {
        mp_raise_msg(&mp_type_RuntimeError, MP_ERROR_TEXT("program is already running"));
    }
    B->busy = 1;
    nlr_buf_t nlr;
    if (nlr_push(&nlr) == 0) {
        clock_count(B, CLOCK_FOLD_MS);
        mp_int_t next = timers_service(B);
        nlr_pop();
        B->busy = 0;
        return next < 0 ? mp_const_none : mp_obj_new_int(next);
    }
    if (stopped_inside(B)) {
        B->busy = 0;
        return mp_const_none;
    }
    run_failed(B, MP_OBJ_FROM_PTR(nlr.ret_val), 0, B->cl);
}
static MP_DEFINE_CONST_FUN_OBJ_1(basic_tick_obj, basic_tick);

// Basic.gates(): the names of the gates the program uses.
static mp_obj_t basic_gates(mp_obj_t self_in) {
    basic_t *B = get_self(self_in);
    mp_obj_t list = mp_obj_new_list(0, NULL);
    for (int i = 0; i < B->nvars; i++) {
        if (B->vars[i].kind == K_GATE) {
            mp_obj_list_append(list, B->vars[i].pyname);
        }
    }
    return list;
}
static MP_DEFINE_CONST_FUN_OBJ_1(basic_gates_obj, basic_gates);

static int api_var(basic_t *B, mp_obj_t name) {
    size_t len;
    const char *s = mp_obj_str_get_data(name, &len);
    int idx = var_find(B, s, len);
    if (idx < 0) {
        mp_raise_msg(&mp_type_KeyError, MP_ERROR_TEXT("the program has no such variable"));
    }
    return idx;
}

// The value of a variable for the host. An array is given as a new list, so
// that nothing the host does to it reaches the program.
static mp_obj_t api_value(basic_t *B, int idx) {
    uint8_t kind = B->vars[idx].kind;
    mp_obj_t v = B->vars[idx].val;
    if (kind >= K_SYS) {
        return sys_string(B, kind - K_SYS, false);
    }
    if (is_array(v)) {
        size_t n;
        mp_obj_t *items;
        mp_obj_get_array(v, &n, &items);
        return mp_obj_new_list(n, items);
    }
    return v;
}

// Basic.get(name): the value of a variable, named as in the program.
static mp_obj_t basic_get(mp_obj_t self_in, mp_obj_t name) {
    basic_t *B = get_self(self_in);
    return api_value(B, api_var(B, name));
}
static MP_DEFINE_CONST_FUN_OBJ_2(basic_get_obj, basic_get);

// Basic.set(name, value): give a value to a number or string variable. A
// list or tuple makes the variable an array with those elements.
static mp_obj_t basic_set(mp_obj_t self_in, mp_obj_t name, mp_obj_t value) {
    basic_t *B = get_self(self_in);
    int idx = api_var(B, name);
    uint8_t kind = B->vars[idx].kind;
    if (kind > K_STR) {
        mp_raise_ValueError(MP_ERROR_TEXT("only number and string variables can be set"));
    }
    const mp_obj_type_t *type = mp_obj_get_type(value);
    size_t n = 1;
    mp_obj_t *items = &value;
    if (type == &mp_type_list || type == &mp_type_tuple) {
        // A list of our own, which starts as a copy of what was given.
        mp_obj_get_array(value, &n, &items);
        value = mp_obj_new_list(n, items);
        mp_obj_get_array(value, &n, &items);
        if (!array_fits(B, idx, n)) {
            mp_raise_ValueError(MP_ERROR_TEXT("too many array elements"));
        }
    }
    for (size_t i = 0; i < n; i++) {
        items[i] = host_value(items[i]);
        if (items[i] == MP_OBJ_NULL || (kind == K_STR) != mp_obj_is_str(items[i])) {
            mp_raise_TypeError(MP_ERROR_TEXT("value does not fit the variable"));
        }
    }
    array_install(B, idx, value);
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_3(basic_set_obj, basic_set);

// Basic.vars(): a dict of all the variables.
static mp_obj_t basic_vars(mp_obj_t self_in) {
    basic_t *B = get_self(self_in);
    mp_obj_t dict = mp_obj_new_dict(B->nvars);
    char name[NAME_LEN_MAX + 1];
    for (int i = 0; i < B->nvars; i++) {
        bvar_t *v = &B->vars[i];
        case_copy(name, v->name, v->len, true);
        mp_obj_dict_store(dict, text_obj(name, v->len), api_value(B, i));
    }
    return dict;
}
static MP_DEFINE_CONST_FUN_OBJ_1(basic_vars_obj, basic_vars);

// Basic.state(): READY, WAITING, AWAITING, IDLE or STOPPED.
static mp_obj_t basic_state(mp_obj_t self_in) {
    return MP_OBJ_NEW_SMALL_INT(get_self(self_in)->state);
}
static MP_DEFINE_CONST_FUN_OBJ_1(basic_state_obj, basic_state);

// Basic.line(): the line of the statement last executed.
static mp_obj_t basic_line(mp_obj_t self_in) {
    basic_t *B = get_self(self_in);
    return mp_obj_new_int(line_of(B, B->cl));
}
static MP_DEFINE_CONST_FUN_OBJ_1(basic_line_obj, basic_line);

// Basic.stop(): end the program, as EXIT does. It may be called from inside
// what the program called, and the program does nothing more: see host_call().
static mp_obj_t basic_stop(mp_obj_t self_in) {
    bas_stop(get_self(self_in));
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_1(basic_stop_obj, basic_stop);

// Add the words of one module: a dict of name -> callable.
static void words_add(basic_t *B, mp_obj_t module) {
    mp_obj_t items = mp_call_function_n_kw(mp_load_attr(module, MP_QSTR_items), 0, 0, NULL);
    items = mp_call_function_n_kw(MP_OBJ_FROM_PTR(&mp_type_list), 1, 0, &items);
    size_t n, two;
    mp_obj_t *item, *kv;
    mp_obj_get_array(items, &n, &item);
    for (size_t i = 0; i < n; i++) {
        mp_obj_get_array(item[i], &two, &kv);
        if (two != 2) {
            // What a dict gives is pairs: this is not one, whatever it is.
            mp_raise_TypeError(MP_ERROR_TEXT("a word is a name and a function"));
        }
        if (!mp_obj_is_str(kv[0])) {
            mp_raise_TypeError(MP_ERROR_TEXT("the name of a word must be a str"));
        }
        size_t len;
        const char *name = mp_obj_str_get_data(kv[0], &len);
        bool ok = len > 0 && len <= NAME_LEN_MAX && is_name_start(name[0]);
        for (size_t k = 0; ok && k < len; k++) {
            ok = !is_delim(name[k]);
        }
        if (!ok) {
            mp_raise_ValueError(MP_ERROR_TEXT("invalid name for a word"));
        }
        if (kw_lookup(name, len) != T_NONE) {
            mp_raise_ValueError(MP_ERROR_TEXT("a word has the name of a BASIC keyword"));
        }
        if (B->nwords >= WORDS_MAX) {
            mp_raise_ValueError(MP_ERROR_TEXT("too many words"));
        }
        if (B->nwords == B->awords) {
            B->words = m_renew(bword_t, B->words, B->awords, B->awords + 8);
            B->awords += 8;
        }
        bword_t *w = &B->words[B->nwords++];
        w->key = kv[0];
        w->fun = kv[1];
        w->name = name;
        w->len = (uint8_t)len;
    }
}

// Basic(program, *, read=None, write=None, out=None, input=None,
//       localtime=None, modules=None, elements=1000)
static mp_obj_t basic_make_new(const mp_obj_type_t *type, size_t n_args, size_t n_kw, const mp_obj_t *args) {
    if (n_args != 1) {
        mp_raise_TypeError(MP_ERROR_TEXT("Basic takes the program and keyword options"));
    }
    mp_obj_t stack = STACK_PROBE();
    STACK_CHECK(stack);
    bas_globals_init();
    mp_obj_t src = args[0];
    if (!(mp_obj_is_str(src) || mp_obj_get_type(src) == bas_g.t_bytes)) {
        mp_raise_TypeError(MP_ERROR_TEXT("the program must be a str or bytes"));
    }
    basic_t *B = mp_obj_malloc(basic_t, type);
    BAS_MEMSET((char *)B + sizeof(mp_obj_base_t), 0, sizeof(basic_t) - sizeof(mp_obj_base_t));
    B->stack = stack;
    B->stack_low = (uintptr_t)-1;
    // The text of a str or bytes object ends with a zero byte, which is what
    // tells the interpreter where the program ends.
    size_t src_len;
    B->source = src;
    B->text = mp_obj_str_get_data(src, &src_len);
    if (src_len >= 3 && (unsigned char)B->text[0] == 0xef && (unsigned char)B->text[1] == 0xbb
        && (unsigned char)B->text[2] == 0xbf) {
        // The byte order mark some editors put at the start of a UTF-8 file.
        B->text += 3;
    }
    B->cb_read = B->cb_write = B->cb_out = B->cb_input = B->cb_localtime = B->cb_ticks = mp_const_none;
    B->modules = mp_const_none;
    B->fmt_g = mp_obj_new_str("%g", 2);
    B->empty = mp_obj_new_str("", 0);
    B->decpoint = '.';
    B->elems_max = ELEMS_DEFAULT;
    B->state = ST_STOPPED;
    for (int i = 0; i < TIMERS_MAX; i++) {
        B->timers[i].var = -1;
    }
    for (size_t i = 0; i < n_kw; i++) {
        mp_obj_t k = args[n_args + 2 * i], v = args[n_args + 2 * i + 1];
        if (k == MP_OBJ_NEW_QSTR(MP_QSTR_read)) {
            B->cb_read = v;
        } else if (k == MP_OBJ_NEW_QSTR(MP_QSTR_write)) {
            B->cb_write = v;
        } else if (k == MP_OBJ_NEW_QSTR(MP_QSTR_out)) {
            B->cb_out = v;
        } else if (k == MP_OBJ_NEW_QSTR(MP_QSTR_input)) {
            B->cb_input = v;
        } else if (k == MP_OBJ_NEW_QSTR(MP_QSTR_localtime)) {
            B->cb_localtime = v;
        } else if (k == MP_OBJ_NEW_QSTR(MP_QSTR_ticks_ms)) {
            B->cb_ticks = v;
        } else if (k == MP_OBJ_NEW_QSTR(MP_QSTR_modules)) {
            B->modules = v;
        } else if (k == MP_OBJ_NEW_QSTR(MP_QSTR_elements)) {
            mp_int_t n = host_int(v);
            if (n < 0 || n > ELEMS_MAX) {
                mp_raise_ValueError(MP_ERROR_TEXT("elements must be from 0 to 1000000"));
            }
            B->elems_max = (uint32_t)n;
        } else {
            mp_raise_TypeError(MP_ERROR_TEXT("unexpected keyword argument"));
        }
    }
    if (B->modules != mp_const_none) {
        // One module (a dict) or a list of them.
        mp_obj_t dest[2];
        mp_load_method_maybe(B->modules, MP_QSTR_items, dest);
        if (dest[0] != MP_OBJ_NULL) {
            words_add(B, B->modules);
        } else {
            mp_obj_t list = mp_call_function_n_kw(MP_OBJ_FROM_PTR(&mp_type_list), 1, 0, &B->modules);
            size_t n;
            mp_obj_t *item;
            mp_obj_get_array(list, &n, &item);
            B->modules = list;
            for (size_t i = 0; i < n; i++) {
                words_add(B, item[i]);
            }
        }
    }
    B->clock = MP_OBJ_NEW_SMALL_INT(0);
    load(B);
    // Once the program is loaded: until then it is STOPPED, and a program
    // that is stopped does not call the host, not even for the time.
    B->clock_seen = ticks_now(B);
    return MP_OBJ_FROM_PTR(B);
}

/******************************************************************************/
// The module

#if MPBASIC_NATMOD

mp_map_elem_t bas_locals_table[12];
static MP_DEFINE_CONST_DICT(bas_locals, bas_locals_table);
mp_obj_full_type_t bas_type;

#define BAS_METHOD(i, name) \
    bas_locals_table[i] = (mp_map_elem_t) { MP_OBJ_NEW_QSTR(MP_QSTR_##name), MP_OBJ_FROM_PTR(&basic_##name##_obj) }

mp_obj_t mpy_init(mp_obj_fun_bc_t *self, size_t n_args, size_t n_kw, mp_obj_t *args) {
    MP_DYNRUNTIME_INIT_ENTRY

    mp_obj_exception_init(&bas_error_type, MP_QSTR_BasicError, &mp_type_Exception);

    BAS_METHOD(0, run);
    BAS_METHOD(1, resume);
    BAS_METHOD(2, update);
    BAS_METHOD(3, poll);
    BAS_METHOD(4, gates);
    BAS_METHOD(5, get);
    BAS_METHOD(6, set);
    BAS_METHOD(7, vars);
    BAS_METHOD(8, state);
    BAS_METHOD(9, line);
    BAS_METHOD(10, stop);
    BAS_METHOD(11, tick);
    bas_type.base.type = &mp_type_type;
    bas_type.flags = MP_TYPE_FLAG_NONE;
    bas_type.name = MP_QSTR_Basic;
    MP_OBJ_TYPE_SET_SLOT(&bas_type, make_new, basic_make_new, 0);
    MP_OBJ_TYPE_SET_SLOT(&bas_type, locals_dict, &bas_locals, 1);

    mp_store_global(MP_QSTR_Basic, MP_OBJ_FROM_PTR(&bas_type));
    mp_store_global(MP_QSTR_BasicError, MP_OBJ_FROM_PTR(&bas_error_type));
    mp_store_global(MP_QSTR_READY, MP_OBJ_NEW_SMALL_INT(ST_READY));
    mp_store_global(MP_QSTR_WAITING, MP_OBJ_NEW_SMALL_INT(ST_WAITING));
    mp_store_global(MP_QSTR_AWAITING, MP_OBJ_NEW_SMALL_INT(ST_AWAITING));
    mp_store_global(MP_QSTR_IDLE, MP_OBJ_NEW_SMALL_INT(ST_IDLE));
    mp_store_global(MP_QSTR_STOPPED, MP_OBJ_NEW_SMALL_INT(ST_STOPPED));

    MP_DYNRUNTIME_INIT_EXIT
}

#else // !MPBASIC_NATMOD

static const mp_rom_map_elem_t bas_locals_table[] = {
    { MP_ROM_QSTR(MP_QSTR_run), MP_ROM_PTR(&basic_run_obj) },
    { MP_ROM_QSTR(MP_QSTR_resume), MP_ROM_PTR(&basic_resume_obj) },
    { MP_ROM_QSTR(MP_QSTR_update), MP_ROM_PTR(&basic_update_obj) },
    { MP_ROM_QSTR(MP_QSTR_poll), MP_ROM_PTR(&basic_poll_obj) },
    { MP_ROM_QSTR(MP_QSTR_gates), MP_ROM_PTR(&basic_gates_obj) },
    { MP_ROM_QSTR(MP_QSTR_get), MP_ROM_PTR(&basic_get_obj) },
    { MP_ROM_QSTR(MP_QSTR_set), MP_ROM_PTR(&basic_set_obj) },
    { MP_ROM_QSTR(MP_QSTR_vars), MP_ROM_PTR(&basic_vars_obj) },
    { MP_ROM_QSTR(MP_QSTR_state), MP_ROM_PTR(&basic_state_obj) },
    { MP_ROM_QSTR(MP_QSTR_line), MP_ROM_PTR(&basic_line_obj) },
    { MP_ROM_QSTR(MP_QSTR_stop), MP_ROM_PTR(&basic_stop_obj) },
    { MP_ROM_QSTR(MP_QSTR_tick), MP_ROM_PTR(&basic_tick_obj) },
};
static MP_DEFINE_CONST_DICT(bas_locals, bas_locals_table);

static MP_DEFINE_CONST_OBJ_TYPE(
    bas_type,
    MP_QSTR_Basic,
    MP_TYPE_FLAG_NONE,
    make_new, basic_make_new,
    locals_dict, &bas_locals
    );

static const mp_rom_map_elem_t bas_module_globals_table[] = {
    { MP_ROM_QSTR(MP_QSTR___name__), MP_ROM_QSTR(MP_QSTR__mpbasic) },
    { MP_ROM_QSTR(MP_QSTR_Basic), MP_ROM_PTR(&bas_type) },
    { MP_ROM_QSTR(MP_QSTR_BasicError), MP_ROM_PTR(&mp_type_BasicError) },
    { MP_ROM_QSTR(MP_QSTR_READY), MP_ROM_INT(ST_READY) },
    { MP_ROM_QSTR(MP_QSTR_WAITING), MP_ROM_INT(ST_WAITING) },
    { MP_ROM_QSTR(MP_QSTR_AWAITING), MP_ROM_INT(ST_AWAITING) },
    { MP_ROM_QSTR(MP_QSTR_IDLE), MP_ROM_INT(ST_IDLE) },
    { MP_ROM_QSTR(MP_QSTR_STOPPED), MP_ROM_INT(ST_STOPPED) },
};
static MP_DEFINE_CONST_DICT(bas_module_globals, bas_module_globals_table);

const mp_obj_module_t mpbasic_user_cmodule = {
    .base = { &mp_type_module },
    .globals = (mp_obj_dict_t *)&bas_module_globals,
};

MP_REGISTER_MODULE(MP_QSTR__mpbasic, mpbasic_user_cmodule);

#endif
