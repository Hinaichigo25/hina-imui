/* ui_term.h - a terminal's screen: what a program's output makes of rows and columns of letters. See ui_term.c. */
#ifndef HINA_IMUI_TERM_H
#define HINA_IMUI_TERM_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define TERM_DEFAULT 0xff000000u /* a color that is the theme's own: the text's, or the background's */
enum { TERM_BOLD = 1, TERM_UNDER = 2, TERM_INVERSE = 4, TERM_REST = 8 /* the second half of a wide letter */ };
typedef struct term_cell { uint32_t ch, fg, bg; uint8_t attr; } term_cell; /* fg, bg: 0xRRGGBB or TERM_DEFAULT */
typedef void (*term_reply_fn)(void *ud, const char *bytes, size_t n);      /* what the screen answers the program */

typedef struct term {
    int cols, rows;
    term_cell *grid, *main, *alt;   /* rows * cols each. grid: the one in use. alt: what full-screen programs draw on */
    int cx, cy;                     /* the cursor */
    bool wrap_next;                 /* it is behind the last column: the next letter starts a new line */
    int top, bottom;                /* the rows that scroll, both included */
    uint32_t fg, bg;                /* what is written from now on looks like this */
    uint8_t attr;
    int saved_x, saved_y;
    uint32_t saved_fg, saved_bg;
    uint8_t saved_attr;
    bool cursor_on, app_cursor, paste_marks, autowrap;
    term_cell **old;                /* lines that scrolled out at the top, the oldest at old_first, in a ring */
    int *old_n, old_cap, old_len, old_first;
    int state, args[16], nargs;     /* reading an escape sequence */
    bool arg_seen;
    char lead, inter;
    char text[256];                 /* a title on its way */
    int ntext;
    uint32_t rune;                  /* a UTF-8 letter on its way */
    int rune_left;
    char title[128];
    term_reply_fn reply;
    void *ud;
} term;

term *term_new(int cols, int rows, term_reply_fn reply, void *ud);
void term_free(term *t);
void term_feed(term *t, const char *bytes, size_t n);
void term_resize(term *t, int cols, int rows);
/* Lines are counted from the oldest one kept: first those that scrolled out, then the rows of the screen. */
static inline int term_lines(const term *t) { return (t->grid == t->main ? t->old_len : 0) + t->rows; }
const term_cell *term_line(const term *t, int line, int *n); /* n: how many cells it has; the rest is empty */
int term_width(uint32_t rune);                               /* 0, 1 or 2 columns */
#endif
