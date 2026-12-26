#include <string.h>

#include "md.h"

#define MD_DIM   "\033[2m"
#define MD_BOLD  "\033[1m"
#define MD_UL    "\033[4m"
#define MD_CYAN  "\033[36m"
#define MD_RESET "\033[0m"

void md_init(md_state *st, int color)
{
    memset(st, 0, sizeof *st);
    st->color = color;
    st->at_line_start = 1;
}

static void restore_modes(const md_state *st, buf_t *out)
{
    if (st->bold)
        buf_puts(out, MD_BOLD);
    if (st->ul)
        buf_puts(out, MD_UL);
    if (st->code || st->codeblock)
        buf_puts(out, MD_DIM);
}

static void flush_run(md_state *st, buf_t *out)
{
    size_t n = st->npend;
    char ch = st->pend[0];

    st->npend = 0;
    if (n == 0)
        return;

    if (ch == '`') {
        if (n == 3 && st->pend_ls && !st->code) {
            if (!st->codeblock) {
                /* opening fence: bordered top */
                buf_puts(out, MD_DIM);
                buf_puts(out, "┌");
                /* language tag follows on the same line; just leave fence visible */
                buf_puts(out, "─ ");
                buf_puts(out, "```");
                st->codeblock = 1;
                return;
            } else {
                buf_puts(out, MD_DIM);
                buf_puts(out, "\n└");
                buf_puts(out, MD_RESET);
                st->codeblock = 0;
                restore_modes(st, out);
                return;
            }
            return;
        }
        if (st->codeblock || n != 1) {
            while (n--)
                buf_putc(out, '`');
            return;
        }
        if (!st->code) {
            buf_puts(out, MD_DIM);
            buf_putc(out, '`');
            st->code = 1;
        } else {
            buf_putc(out, '`');
            buf_puts(out, MD_RESET);
            st->code = 0;
            restore_modes(st, out);
        }
        return;
    }

    /* '*' run */
    if (st->codeblock || st->code) {
        while (n--)
            buf_putc(out, '*');
        return;
    }
    if (n == 2) {
        if (!st->bold) {
            buf_puts(out, MD_BOLD);
            buf_puts(out, "**");
            st->bold = 1;
        } else {
            buf_puts(out, "**");
            buf_puts(out, MD_RESET);
            st->bold = 0;
            restore_modes(st, out);
        }
    } else {
        buf_puts(out, MD_DIM);
        buf_putc(out, '*');
        buf_puts(out, MD_RESET);
        restore_modes(st, out);
    }
}

void md_feed(md_state *st, const char *s, size_t n, buf_t *out)
{
    size_t i;

    if (!st->color) {
        buf_append(out, s, n);
        return;
    }
    for (i = 0; i < n; i++) {
        char c = s[i];

        if (st->npend) {
            size_t max = st->pend[0] == '`' ? 3 : 2;

            if (c == st->pend[0] && st->npend < max) {
                st->pend[st->npend++] = c;
                if (st->npend == max)
                    flush_run(st, out);
                continue;
            }
            flush_run(st, out);
        }
        if (c == '`' || c == '*') {
            st->pend[0] = c;
            st->npend = 1;
            st->pend_ls = st->at_line_start;
            st->at_line_start = 0;
            if (c == '*' && (st->codeblock || st->code)) {
                st->npend = 0;
                buf_putc(out, '*');
            }
            continue;
        }
        if (c == '_' && !st->codeblock && !st->code) {
            buf_puts(out, MD_DIM);
            buf_putc(out, '_');
            buf_puts(out, MD_RESET);
            restore_modes(st, out);
            st->at_line_start = 0;
            continue;
        }
        /* headings at line start */
        if (st->at_line_start && c == '#' && !st->codeblock) {
            /* count */
            /* emit bold+underline for the rest of the line */
            buf_puts(out, MD_BOLD);
            buf_puts(out, MD_UL);
            st->bold = 1;
            st->ul = 1;
            st->at_line_start = 0;
            buf_putc(out, c);
            continue;
        }
        /* code block content lines: prefix with │ */
        if (st->codeblock && st->at_line_start && c != '`') {
            buf_puts(out, MD_DIM);
            buf_puts(out, "│ ");
            buf_puts(out, MD_RESET);
            restore_modes(st, out);
            st->at_line_start = 0;
            /* don't consume; fall through to emit c */
        }
        if (c == '\n') {
            if (st->ul) {
                buf_puts(out, MD_RESET);
                st->ul = 0;
                if (st->bold) { st->bold = 0; }
                restore_modes(st, out);
            }
            st->at_line_start = 1;
        } else {
            st->at_line_start = 0;
        }
        buf_putc(out, c);
    }
}

void md_finish(md_state *st, buf_t *out)
{
    if (!st->color)
        return;
    flush_run(st, out);
    if (st->bold || st->code || st->codeblock || st->ul)
        buf_puts(out, MD_RESET);
    st->bold = st->code = st->codeblock = st->ul = 0;
    st->at_line_start = 1;
}
