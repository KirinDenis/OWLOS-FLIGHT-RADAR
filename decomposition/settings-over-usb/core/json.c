#include "json.h"
#include <ctype.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

/* finds "key": in a flat object and leaves p after the colon. every quote it stops at opens a text, so a key's name
 * inside another text ("name":"ssid") is skipped with that text */
static const char *field(const char *json, const char *key)
{
    size_t kl = strlen(key);
    const char *p = json;
    while ((p = strchr(p, '"')) != NULL) {
        p++;
        if (!strncmp(p, key, kl) && p[kl] == '"') {
            p += kl + 1;
            while (*p == ' ') {
                p++;
            }
            if (*p != ':') {
                continue;                              /* a value that reads like the key: go on after it */
            }
            p++;
            while (*p == ' ') {
                p++;
            }
            return p;
        }
        while (*p && *p != '"') {                      /* the rest of this text, past \" in it */
            if (*p == '\\' && p[1]) {
                p++;
            }
            p++;
        }
        if (*p) {
            p++;
        }
    }
    return NULL;
}

int json_has(const char *json, const char *key)
{
    return field(json, key) != NULL;
}

/* up to n hex digits at p: their count, the value in *v */
static int hex_digits(const char *p, int n, unsigned *v)
{
    int k = 0;
    *v = 0;
    while (k < n && isxdigit((unsigned char)p[k])) {
        char d = p[k];
        *v = *v * 16 + (unsigned)(d <= '9' ? d - '0' : (d | 32) - 'a' + 10);   /* one hex digit's value */
        k++;
    }
    return k;
}

int json_str(const char *json, const char *key, char *out, int cap)
{
    const char *p = field(json, key);
    if (!p || *p != '"') {
        return 0;
    }
    p++;
    int n = 0, cut = 0;
    while (*p && *p != '"') {
        char ch = *p++;
        if (ch == '\\' && *p == 'u') {                 /* a letter written as its number, back to UTF-8 */
            /* up to four hex digits and no further: a text cut short after \u was read past its end before, and a
             * short one like \u12" took the closing quote with it */
            unsigned cp;
            int k = hex_digits(p + 1, 4, &cp);
            p += 1 + k;
            if (k == 0) {
                continue;                              /* \u and no number: left out */
            }
            /* a letter past the first 65536 comes as two (a surrogate pair): one letter of four bytes */
            if (cp >= 0xD800 && cp <= 0xDBFF && p[0] == '\\' && p[1] == 'u') {
                unsigned lo;
                int k2 = hex_digits(p + 2, 4, &lo);
                if (k2 == 4 && lo >= 0xDC00 && lo <= 0xDFFF) {
                    cp = 0x10000u + ((cp - 0xD800u) << 10) + (lo - 0xDC00u);   /* the pair's two halves, joined */
                    p += 2 + k2;
                }
            }
            if (cp == 0 || (cp >= 0xD800 && cp <= 0xDFFF)) {
                continue;                              /* a half alone, and \u0000 that would end the text: left out */
            }
            char u8[4];
            int len = cp < 0x80 ? 1 : cp < 0x800 ? 2 : cp < 0x10000 ? 3 : 4;   /* bytes of UTF-8 it takes */
            if (len == 1) {
                u8[0] = (char)cp;
            } else if (len == 2) {
                u8[0] = (char)(0xC0 | cp >> 6);        /* the top 5 bits */
                u8[1] = (char)(0x80 | (cp & 63));      /* the low 6 */
            } else if (len == 3) {
                u8[0] = (char)(0xE0 | cp >> 12);       /* the top 4 bits */
                u8[1] = (char)(0x80 | (cp >> 6 & 63));
                u8[2] = (char)(0x80 | (cp & 63));
            } else {
                u8[0] = (char)(0xF0 | cp >> 18);       /* the top 3 bits */
                u8[1] = (char)(0x80 | (cp >> 12 & 63));
                u8[2] = (char)(0x80 | (cp >> 6 & 63));
                u8[3] = (char)(0x80 | (cp & 63));
            }
            /* none after one that did not fit: a shorter letter that fitted after it would leave a hole */
            if (!cut && n + len < cap) {
                memcpy(out + n, u8, (size_t)len);
                n += len;
            } else {
                cut = 1;
            }
            continue;
        }
        if (ch == '\\' && *p) {
            ch = *p++;
            if (ch == 'n') {
                ch = '\n';
            } else if (ch == 't') {
                ch = '\t';
            } else if (ch == 'r') {                    /* as JSON.stringify writes them: a network's name may hold */
                ch = '\r';                             /* any byte */
            } else if (ch == 'b') {
                ch = '\b';
            } else if (ch == 'f') {
                ch = '\f';
            }                                          /* \" \\ \/ are the letter itself */
        }
        if (!cut && n < cap - 1) {
            out[n++] = ch;
        } else {
            cut = 1;
        }
    }
    if (*p != '"') {                                   /* no closing quote: a text cut short is not a value */
        out[0] = 0;
        return 0;
    }
    /* cut where a letter of two to four bytes falls: none of it, not its first bytes */
    if (cut) {
        int i = n;
        while (i > 0 && ((unsigned char)out[i - 1] & 0xC0) == 0x80) {   /* back over the bytes that go on a letter */
            i--;
        }
        if (i > 0 && ((unsigned char)out[i - 1] & 0x80)) {             /* its first byte says how long it is */
            unsigned lead = (unsigned char)out[i - 1];
            int len = lead >= 0xF0 ? 4 : lead >= 0xE0 ? 3 : lead >= 0xC0 ? 2 : 1;
            if (n - (i - 1) < len) {
                n = i - 1;
            }
        }
    }
    out[n] = 0;
    return cut ? 2 : 1;
}

int json_num(const char *json, const char *key, double *out)
{
    const char *p = field(json, key);
    if (!p || (*p != '-' && (*p < '0' || *p > '9'))) {
        return 0;
    }
    char *end;
    double v = strtod(p, &end);
    /* a number, and in tens: "-" alone read as 0 before, and strtod reads 0x10 as 16 */
    if (end == p) {
        return 0;
    }
    for (const char *q = p; q < end; q++) {
        if (*q == 'x' || *q == 'X') {
            return 0;
        }
    }
    if (!isfinite(v)) {                                /* a NaN home would pass every range check */
        return 0;
    }
    *out = v;
    return 1;
}

int json_whole(const char *json)
{
    const char *p = json;
    while (*p == ' ') {
        p++;
    }
    if (*p != '{') {
        return 0;
    }
    int depth = 0;
    for (; *p; p++) {
        if (*p == '"') {                               /* a text, to its closing quote, past \" and \\ in it */
            p++;
            while (*p && *p != '"') {
                if (*p == '\\' && p[1]) {
                    p++;
                }
                p++;
            }
            if (!*p) {
                return 0;
            }
        } else if (*p == '{' || *p == '[') {
            depth++;
        } else if ((*p == '}' || *p == ']') && --depth == 0) {
            p++;
            while (*p == ' ') {
                p++;
            }
            return *p == 0;
        }
    }
    return 0;
}

int json_put_str(char *out, size_t cap, const char *s)
{
    static const char HEX[] = "0123456789abcdef";
    size_t n = strlen(out), start = n;
    if (n + 1 >= cap) {
        return 0;
    }
    out[n++] = '"';
    for (; *s; s++) {
        unsigned char c = (unsigned char)*s;
        char e = c == '"' ? '"' : c == '\\' ? '\\' : c == '\n' ? 'n' : c == '\r' ? 'r' : c == '\t' ? 't'
               : c == '\b' ? 'b' : c == '\f' ? 'f' : 0;
        if (n + 7 >= cap) {                            /* room for the longest, \u00XX, and the closing quote */
            out[start] = 0;
            return 0;
        }
        if (e) {
            out[n++] = '\\';
            out[n++] = e;
        } else if (c < 0x20 || c == 0x7f) {            /* any other control letter as its number: it comes back whole */
            out[n++] = '\\';
            out[n++] = 'u';
            out[n++] = '0';
            out[n++] = '0';
            out[n++] = HEX[c >> 4];
            out[n++] = HEX[c & 15];
        } else {
            out[n++] = (char)c;                        /* UTF-8 as it is */
        }
    }
    out[n++] = '"';
    out[n] = 0;
    return 1;
}
