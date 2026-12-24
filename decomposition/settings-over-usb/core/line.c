#include "line.h"
#include <string.h>
#include "port.h"

void line_wipe(void *p, size_t n)
{
    volatile unsigned char *b = p;                     /* through a volatile pointer: a plain memset of a buffer that
                                                          is not read again may be left out by the compiler */
    while (n--) {
        *b++ = 0;
    }
}

void line_take(line_t *l, unsigned char ch, line_fn fn)
{
    if (ch == '\r' || ch == 0) {                       /* a zero is no letter of a line: the junk of a restart has them,
                                                          and one kept would end the line before its command */
        return;
    }
    if (ch == '\n') {
        if (l->drop) {                                 /* the end of the one too long: the next line is a line again */
            l->drop = 0;
            l->n = 0;
            return;
        }
        l->buf[l->n] = 0;
        /* opening the port can restart a board, and a few stray bytes of the restart sit in front of the first line.
         * glued on, they hid its command: so the line starts where "OWLOS " is */
        const char *at = strstr(l->buf, "OWLOS ");
        if (l->n > 0 && fn) {                          /* an empty line is skipped: the page sends one before each line */
            fn(at ? at : l->buf);
        }
        line_wipe(l->buf, (size_t)l->n);
        l->n = 0;
        return;
    }
    if (l->drop) {
        return;
    }
    if (l->n < CONSOLE_LINE_MAX) {
        l->buf[l->n++] = (char)ch;
        return;
    }
    /* too long for anything we know: all of it goes, to its end. dropping only its front would run the rest of it as
     * a line of its own. said as an ERR, since a page that sent a SET waits for an OK or an ERR */
    line_wipe(l->buf, (size_t)l->n);
    l->n = 0;
    l->drop = 1;
    port_say("OWLOS ERR a line longer than 1023 bytes, not read");
}
