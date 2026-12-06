/*
 * bidtool - bid deadline tracker
 * Copyright (c) 2026 Copper Consulting Agency, Baton Rouge, LA.
 *
 * A C11 command-line tool for the real bidding workflow of Copper
 * Consulting Agency. It reads bids and prints the bids due within N
 * days and/or matching a keyword.
 *
 * Two data modes (business tool first, portfolio piece second):
 *   --data <bids.json>  LIVE DATA: reads the synced bids file in the
 *                       ops JSON shape (a flat array of objects with
 *                       id, title, agency, due (RFC3339), kind,
 *                       status and optional notes/file/priority).
 *                       This is how live bids from the procurement
 *                       portals are used: LaPAC listings are public
 *                       and flow into the synced file; BidNet Direct,
 *                       BidExpress and Source Louisiana / SupplierOne
 *                       are login-gated, so their bids reach the tool
 *                       only as rows imported into that file. The tool
 *                       never logs in to a portal and never fetches
 *                       anything over the network.
 *   (no --data)         SAMPLE DATA: the bundled bids.csv is used.
 *                       It is fictional sample data, clearly labeled
 *                       as such, for offline demo and testing only.
 *   The active mode and entry count are printed on stderr.
 *
 * CSV format (header row required):
 *   id,title,agency,due_date,amount,category
 *   due_date is YYYY-MM-DD; amount is a plain number (USD).
 *   Fields may be double-quoted; quoted fields may contain commas.
 *
 * Usage:
 *   bidtool [options] [--data bids.json | csv-file]
 *     --days N       only show bids due within N days (0 = due today)
 *     --keyword STR  only show bids whose title, agency or category
 *                    contains STR (case-insensitive)
 *     --as-of DATE   reference date YYYY-MM-DD (default: today)
 *     --data FILE    read live bids from a JSON file in the ops shape
 *     --help         print usage
 *   csv-file defaults to "bids.csv" in the current directory.
 *
 * The tool never submits a bid anywhere.
 *
 * Exit status: 0 on success, 1 on usage / file / data errors.
 * No external dependencies; C11 standard library only.
 */

#define _POSIX_C_SOURCE 200809L

#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define MAX_FIELDS 6
#define MAX_LINE 2048

/* Parse a YYYY-MM-DD date into a time_t at noon local time (noon avoids
 * daylight-saving boundary problems when differencing whole days). */
static int parse_date(const char *s, time_t *out)
{
    int y, m, d;
    struct tm tmv;

    if (sscanf(s, "%d-%d-%d", &y, &m, &d) != 3)
        return -1;
    if (y < 1900 || m < 1 || m > 12 || d < 1 || d > 31)
        return -1;
    memset(&tmv, 0, sizeof tmv);
    tmv.tm_year = y - 1900;
    tmv.tm_mon = m - 1;
    tmv.tm_mday = d;
    tmv.tm_hour = 12;
    tmv.tm_isdst = -1;
    *out = mktime(&tmv);
    return (*out == (time_t)-1) ? -1 : 0;
}

/* Whole days from `from` to `to` (negative if `to` is in the past). */
static long days_between(time_t from, time_t to)
{
    double diff = difftime(to, from);
    long days = (long)(diff / 86400.0);
    /* Round to nearest whole day to absorb any DST hour. */
    if (diff >= 0 && diff - (double)days * 86400.0 >= 43200.0)
        days++;
    else if (diff < 0 && (double)days * 86400.0 - diff >= 43200.0)
        days--;
    return days;
}

/*
 * Split one CSV record into fields, honouring double-quoted fields
 * ("" inside a quoted field is a literal quote). The line buffer is
 * modified in place; field pointers point into it. Returns field count.
 */
static int split_csv(char *line, char **fields, int max_fields)
{
    int n = 0;
    char *p = line;

    while (*p != '\0' && n < max_fields) {
        /* Skip leading whitespace before a field. */
        while (*p == ' ' || *p == '\t')
            p++;
        fields[n] = p;
        if (*p == '"') {
            char *dst = p;
            p++; /* opening quote */
            while (*p != '\0') {
                if (*p == '"') {
                    if (*(p + 1) == '"') {
                        *dst++ = '"';
                        p += 2;
                    } else {
                        p++; /* closing quote */
                        break;
                    }
                } else {
                    *dst++ = *p++;
                }
            }
            *dst = '\0';
            /* Skip to the next comma. */
            while (*p != '\0' && *p != ',')
                p++;
        } else {
            while (*p != '\0' && *p != ',' && *p != '\n' && *p != '\r')
                p++;
        }
        if (*p == ',')
            *p++ = '\0';
        /* Trim trailing whitespace / CR-LF from the field. */
        size_t len = strlen(fields[n]);
        while (len > 0 && (fields[n][len - 1] == ' ' ||
                           fields[n][len - 1] == '\t' ||
                           fields[n][len - 1] == '\n' ||
                           fields[n][len - 1] == '\r'))
            fields[n][--len] = '\0';
        n++;
        if (*p == '\n' || *p == '\r')
            break;
    }
    return n;
}

/* Case-insensitive substring search. Returns 1 if needle is in haystack. */
static int contains_ci(const char *haystack, const char *needle)
{
    size_t nlen = strlen(needle);
    size_t hlen = strlen(haystack);
    size_t i, j;

    if (nlen == 0)
        return 1;
    if (nlen > hlen)
        return 0;
    for (i = 0; i + nlen <= hlen; i++) {
        for (j = 0; j < nlen; j++) {
            if (tolower((unsigned char)haystack[i + j]) !=
                tolower((unsigned char)needle[j]))
                break;
        }
        if (j == nlen)
            return 1;
    }
    return 0;
}

static void usage(const char *prog)
{
    fprintf(stderr,
        "Usage: %s [--days N] [--keyword STR] [--as-of YYYY-MM-DD] [--data FILE] [csv-file]\n"
        "  --days N       show only bids due within N days of the reference date\n"
        "  --keyword STR  show only bids matching STR in title, agency or category\n"
        "  --as-of DATE   reference date (default: today)\n"
        "  --data FILE    read LIVE bids from a JSON file in the ops shape\n"
        "                 (flat array of {id,title,agency,due,kind,status,...});\n"
        "                 without it, the bundled sample CSV is used instead\n"
        "  csv-file       bids CSV to read (default: bids.csv)\n",
        prog);
}

/* ------------------------------------------------------------------ */
/* Shared bid record: one entry from either the CSV or the JSON file. */
/* ------------------------------------------------------------------ */

typedef struct {
    char *id;
    char *title;
    char *agency;
    char *due_date;   /* YYYY-MM-DD */
    double amount;    /* CSV only; has_amount == 0 for JSON entries */
    int has_amount;
    char *category;   /* CSV category, or JSON kind */
    char *status;     /* JSON only; NULL for CSV entries */
} Bid;

typedef struct {
    Bid *items;
    size_t count;
    size_t cap;
} BidVec;

static int bidvec_push(BidVec *v, Bid *b)
{
    if (v->count == v->cap) {
        size_t ncap = v->cap == 0 ? 16 : v->cap * 2;
        Bid *nitems = realloc(v->items, ncap * sizeof *nitems);
        if (nitems == NULL)
            return -1;
        v->items = nitems;
        v->cap = ncap;
    }
    v->items[v->count++] = *b;
    return 0;
}

static void bid_free(Bid *b)
{
    free(b->id);
    free(b->title);
    free(b->agency);
    free(b->due_date);
    free(b->category);
    free(b->status);
}

static void bidvec_free(BidVec *v)
{
    size_t i;
    for (i = 0; i < v->count; i++)
        bid_free(&v->items[i]);
    free(v->items);
    v->items = NULL;
    v->count = v->cap = 0;
}

static char *xstrdup(const char *s)
{
    size_t n = strlen(s) + 1;
    char *d = malloc(n);
    if (d != NULL)
        memcpy(d, s, n);
    return d;
}

/* ------------------------------------------------------------------ */
/* CSV loader (bundled sample data, or any CSV of the same shape).    */
/* ------------------------------------------------------------------ */

static int load_csv(const char *path, BidVec *out)
{
    FILE *fp = fopen(path, "r");
    char line[MAX_LINE];
    char *fields[MAX_FIELDS];
    int lineno = 0;

    if (fp == NULL) {
        fprintf(stderr, "bidtool: cannot open '%s'\n", path);
        return 1;
    }

    /* Header row (skip leading '#' comment lines). */
    do {
        if (fgets(line, sizeof line, fp) == NULL) {
            fprintf(stderr, "bidtool: '%s' is empty\n", path);
            fclose(fp);
            return 1;
        }
        lineno++;
    } while (line[0] == '#');

    while (fgets(line, sizeof line, fp) != NULL) {
        int nfields;
        time_t due;
        double amount;
        char *end;
        Bid b;

        lineno++;
        if (line[0] == '\n' || line[0] == '\r' || line[0] == '#')
            continue; /* blank line or comment */

        nfields = split_csv(line, fields, MAX_FIELDS);
        if (nfields < MAX_FIELDS) {
            fprintf(stderr, "bidtool: line %d: expected 6 fields, got %d\n",
                    lineno, nfields);
            fclose(fp);
            return 1;
        }
        if (parse_date(fields[3], &due) != 0) {
            fprintf(stderr, "bidtool: line %d: bad due date '%s'\n",
                    lineno, fields[3]);
            fclose(fp);
            return 1;
        }
        amount = strtod(fields[4], &end);
        if (end == fields[4] || *end != '\0') {
            fprintf(stderr, "bidtool: line %d: bad amount '%s'\n",
                    lineno, fields[4]);
            fclose(fp);
            return 1;
        }

        memset(&b, 0, sizeof b);
        b.id = xstrdup(fields[0]);
        b.title = xstrdup(fields[1]);
        b.agency = xstrdup(fields[2]);
        b.due_date = xstrdup(fields[3]);
        b.amount = amount;
        b.has_amount = 1;
        b.category = xstrdup(fields[5]);
        b.status = NULL;
        if (b.id == NULL || b.title == NULL || b.agency == NULL ||
            b.due_date == NULL || b.category == NULL) {
            fprintf(stderr, "bidtool: out of memory\n");
            bid_free(&b);
            fclose(fp);
            return 1;
        }
        if (bidvec_push(out, &b) != 0) {
            fprintf(stderr, "bidtool: out of memory\n");
            bid_free(&b);
            fclose(fp);
            return 1;
        }
    }

    fclose(fp);
    return 0;
}

/* ------------------------------------------------------------------ */
/* Minimal JSON reader for the ops bids file.                         */
/*                                                                    */
/* The ops file is a flat array of objects with known string fields   */
/* (id, title, agency, due, kind, status, notes, file) and one        */
/* optional boolean (priority). Unknown fields are skipped; missing   */
/* optional fields are tolerated; a missing required field or any     */
/* malformed JSON fails with a clear error. Standard library only.    */
/* ------------------------------------------------------------------ */

typedef struct {
    const char *p;    /* current parse position */
    const char *path; /* file path, for error messages */
    char err[256];
} Json;

static int json_fail(Json *j, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(j->err, sizeof j->err, fmt, ap);
    va_end(ap);
    return -1;
}

static void json_ws(Json *j)
{
    while (*j->p == ' ' || *j->p == '\t' || *j->p == '\n' || *j->p == '\r')
        j->p++;
}

/* Append one byte to a growable buffer; returns -1 on allocation failure. */
static int buf_putc(char **buf, size_t *len, size_t *cap, char c)
{
    if (*len + 1 >= *cap) {
        size_t ncap = *cap == 0 ? 32 : *cap * 2;
        char *nb = realloc(*buf, ncap);
        if (nb == NULL)
            return -1;
        *buf = nb;
        *cap = ncap;
    }
    (*buf)[(*len)++] = c;
    return 0;
}

/* Append one Unicode code point as UTF-8. */
static int buf_put_utf8(char **buf, size_t *len, size_t *cap, unsigned cp)
{
    char enc[4];
    int n = 0;
    if (cp < 0x80) {
        enc[n++] = (char)cp;
    } else if (cp < 0x800) {
        enc[n++] = (char)(0xC0 | (cp >> 6));
        enc[n++] = (char)(0x80 | (cp & 0x3F));
    } else if (cp < 0x10000) {
        enc[n++] = (char)(0xE0 | (cp >> 12));
        enc[n++] = (char)(0x80 | ((cp >> 6) & 0x3F));
        enc[n++] = (char)(0x80 | (cp & 0x3F));
    } else {
        enc[n++] = (char)(0xF0 | (cp >> 18));
        enc[n++] = (char)(0x80 | ((cp >> 12) & 0x3F));
        enc[n++] = (char)(0x80 | ((cp >> 6) & 0x3F));
        enc[n++] = (char)(0x80 | (cp & 0x3F));
    }
    for (int i = 0; i < n; i++)
        if (buf_putc(buf, len, cap, enc[i]) != 0)
            return -1;
    return 0;
}

/* Parse exactly 4 hex digits after \u; returns -1 on bad input. */
static int json_hex4(Json *j, unsigned *out)
{
    unsigned v = 0;
    for (int i = 0; i < 4; i++) {
        char c = j->p[i];
        v <<= 4;
        if (c >= '0' && c <= '9')
            v |= (unsigned)(c - '0');
        else if (c >= 'a' && c <= 'f')
            v |= (unsigned)(c - 'a' + 10);
        else if (c >= 'A' && c <= 'F')
            v |= (unsigned)(c - 'A' + 10);
        else
            return -1;
    }
    j->p += 4;
    *out = v;
    return 0;
}

/* Parse a JSON string (j->p at the opening quote). Returns a malloc'd
 * string, or NULL on error (j->err is set). Handles all escapes,
 * including \uXXXX and surrogate pairs. */
static char *json_parse_string(Json *j)
{
    char *buf = NULL;
    size_t len = 0, cap = 0;

    if (*j->p != '"') {
        json_fail(j, "expected a string");
        return NULL;
    }
    j->p++;
    for (;;) {
        unsigned char c = (unsigned char)*j->p;
        if (c == '\0') {
            json_fail(j, "unterminated string");
            goto fail;
        }
        if (c == '"') {
            j->p++;
            break;
        }
        if (c == '\\') {
            j->p++;
            switch (*j->p) {
            case '"':  if (buf_putc(&buf, &len, &cap, '"') != 0) goto oom; j->p++; break;
            case '\\': if (buf_putc(&buf, &len, &cap, '\\') != 0) goto oom; j->p++; break;
            case '/':  if (buf_putc(&buf, &len, &cap, '/') != 0) goto oom; j->p++; break;
            case 'b':  if (buf_putc(&buf, &len, &cap, '\b') != 0) goto oom; j->p++; break;
            case 'f':  if (buf_putc(&buf, &len, &cap, '\f') != 0) goto oom; j->p++; break;
            case 'n':  if (buf_putc(&buf, &len, &cap, '\n') != 0) goto oom; j->p++; break;
            case 'r':  if (buf_putc(&buf, &len, &cap, '\r') != 0) goto oom; j->p++; break;
            case 't':  if (buf_putc(&buf, &len, &cap, '\t') != 0) goto oom; j->p++; break;
            case 'u': {
                unsigned cp;
                j->p++;
                if (json_hex4(j, &cp) != 0) {
                    json_fail(j, "bad \\u escape");
                    goto fail;
                }
                if (cp >= 0xD800 && cp <= 0xDBFF) {
                    /* High surrogate: expect a low surrogate. */
                    unsigned lo;
                    if (j->p[0] != '\\' || j->p[1] != 'u') {
                        json_fail(j, "unpaired high surrogate in \\u escape");
                        goto fail;
                    }
                    j->p += 2;
                    if (json_hex4(j, &lo) != 0 ||
                        lo < 0xDC00 || lo > 0xDFFF) {
                        json_fail(j, "bad low surrogate in \\u escape");
                        goto fail;
                    }
                    cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
                } else if (cp >= 0xDC00 && cp <= 0xDFFF) {
                    json_fail(j, "unpaired low surrogate in \\u escape");
                    goto fail;
                }
                if (buf_put_utf8(&buf, &len, &cap, cp) != 0)
                    goto oom;
                break;
            }
            default:
                json_fail(j, "bad escape '\\%c'", *j->p ? *j->p : '?');
                goto fail;
            }
            continue;
        }
        if (c < 0x20) {
            json_fail(j, "unescaped control character in string");
            goto fail;
        }
        if (buf_putc(&buf, &len, &cap, (char)c) != 0)
            goto oom;
        j->p++;
    }
    if (buf_putc(&buf, &len, &cap, '\0') != 0)
        goto oom;
    return buf;

oom:
    json_fail(j, "out of memory");
fail:
    free(buf);
    return NULL;
}

/* Skip any JSON value (string, number, true/false/null, object, array). */
static int json_skip_value(Json *j)
{
    json_ws(j);
    switch (*j->p) {
    case '"': {
        char *s = json_parse_string(j);
        if (s == NULL)
            return -1;
        free(s);
        return 0;
    }
    case '{': {
        j->p++;
        json_ws(j);
        if (*j->p == '}') {
            j->p++;
            return 0;
        }
        for (;;) {
            char *key;
            json_ws(j);
            if (*j->p != '"')
                return json_fail(j, "expected an object key string");
            key = json_parse_string(j);
            if (key == NULL)
                return -1;
            free(key);
            json_ws(j);
            if (*j->p != ':')
                return json_fail(j, "expected ':' after object key");
            j->p++;
            if (json_skip_value(j) != 0)
                return -1;
            json_ws(j);
            if (*j->p == ',') {
                j->p++;
                continue;
            }
            if (*j->p == '}') {
                j->p++;
                return 0;
            }
            return json_fail(j, "expected ',' or '}' in object");
        }
    }
    case '[': {
        j->p++;
        json_ws(j);
        if (*j->p == ']') {
            j->p++;
            return 0;
        }
        for (;;) {
            if (json_skip_value(j) != 0)
                return -1;
            json_ws(j);
            if (*j->p == ',') {
                j->p++;
                continue;
            }
            if (*j->p == ']') {
                j->p++;
                return 0;
            }
            return json_fail(j, "expected ',' or ']' in array");
        }
    }
    default:
        break;
    }
    if (strncmp(j->p, "true", 4) == 0) {
        j->p += 4;
        return 0;
    }
    if (strncmp(j->p, "false", 5) == 0) {
        j->p += 5;
        return 0;
    }
    if (strncmp(j->p, "null", 4) == 0) {
        j->p += 4;
        return 0;
    }
    /* Number: [-]digits[.digits][eE[+-]digits] */
    {
        const char *start = j->p;
        if (*j->p == '-')
            j->p++;
        if (!isdigit((unsigned char)*j->p))
            return json_fail(j, "malformed value");
        while (isdigit((unsigned char)*j->p))
            j->p++;
        if (*j->p == '.') {
            j->p++;
            if (!isdigit((unsigned char)*j->p))
                return json_fail(j, "malformed number");
            while (isdigit((unsigned char)*j->p))
                j->p++;
        }
        if (*j->p == 'e' || *j->p == 'E') {
            j->p++;
            if (*j->p == '+' || *j->p == '-')
                j->p++;
            if (!isdigit((unsigned char)*j->p))
                return json_fail(j, "malformed number");
            while (isdigit((unsigned char)*j->p))
                j->p++;
        }
        (void)start;
        return 0;
    }
}

/* Parse one bid object (j->p at '{'). Required: id, title, agency, due.
 * Optional: kind, status, notes, file, priority. Unknown fields are
 * skipped. `index` is the 0-based entry number, for error messages. */
static int json_parse_bid(Json *j, Bid *b, size_t index)
{
    memset(b, 0, sizeof *b);

    if (*j->p != '{')
        return json_fail(j, "entry %zu: expected '{'", index);
    j->p++;
    json_ws(j);
    if (*j->p == '}') {
        j->p++;
        return json_fail(j, "entry %zu: empty object, missing required "
                            "fields id/title/agency/due", index);
    }
    for (;;) {
        char *key;
        json_ws(j);
        if (*j->p != '"')
            return json_fail(j, "entry %zu: expected an object key string",
                             index);
        key = json_parse_string(j);
        if (key == NULL)
            return -1;
        json_ws(j);
        if (*j->p != ':') {
            free(key);
            return json_fail(j, "entry %zu: expected ':' after key", index);
        }
        j->p++;
        json_ws(j);
        if (strcmp(key, "id") == 0 || strcmp(key, "title") == 0 ||
            strcmp(key, "agency") == 0 || strcmp(key, "due") == 0 ||
            strcmp(key, "kind") == 0 || strcmp(key, "status") == 0 ||
            strcmp(key, "notes") == 0 || strcmp(key, "file") == 0) {
            char *val;
            char **slot = NULL;
            if (*j->p != '"') {
                int rc = json_fail(j, "entry %zu: field \"%s\" must be a string",
                                   index, key);
                free(key);
                return rc;
            }
            val = json_parse_string(j);
            if (val == NULL) {
                free(key);
                return -1;
            }
            if (strcmp(key, "id") == 0) slot = &b->id;
            else if (strcmp(key, "title") == 0) slot = &b->title;
            else if (strcmp(key, "agency") == 0) slot = &b->agency;
            else if (strcmp(key, "due") == 0) slot = &b->due_date;
            else if (strcmp(key, "kind") == 0) slot = &b->category;
            else if (strcmp(key, "status") == 0) slot = &b->status;
            /* notes / file are read and discarded. */
            if (slot != NULL) {
                free(*slot);
                *slot = val;
            } else {
                free(val);
            }
        } else if (strcmp(key, "priority") == 0) {
            /* Optional boolean; any valid JSON value is accepted. */
            if (json_skip_value(j) != 0) {
                free(key);
                return -1;
            }
        } else {
            /* Unknown field: skip its value. */
            if (json_skip_value(j) != 0) {
                free(key);
                return -1;
            }
        }
        free(key);
        json_ws(j);
        if (*j->p == ',') {
            j->p++;
            continue;
        }
        if (*j->p == '}') {
            j->p++;
            break;
        }
        return json_fail(j, "entry %zu: expected ',' or '}' in object",
                         index);
    }

    if (b->id == NULL)
        return json_fail(j, "entry %zu: missing required field \"id\"", index);
    if (b->title == NULL)
        return json_fail(j, "entry %zu: missing required field \"title\"", index);
    if (b->agency == NULL)
        return json_fail(j, "entry %zu: missing required field \"agency\"", index);
    if (b->due_date == NULL)
        return json_fail(j, "entry %zu: missing required field \"due\"", index);
    /* due is RFC3339 ("2026-12-09T10:00:00-06:00"); keep the date part. */
    if (strlen(b->due_date) < 10 || b->due_date[4] != '-' ||
        b->due_date[7] != '-') {
        return json_fail(j, "entry %zu: bad due date '%s' (want RFC3339)",
                         index, b->due_date);
    }
    {
        time_t due;
        char datepart[11];
        memcpy(datepart, b->due_date, 10);
        datepart[10] = '\0';
        if (parse_date(datepart, &due) != 0) {
            return json_fail(j, "entry %zu: bad due date '%s'",
                             index, b->due_date);
        }
        free(b->due_date);
        b->due_date = xstrdup(datepart);
        if (b->due_date == NULL)
            return json_fail(j, "out of memory");
    }
    if (b->category == NULL) {
        b->category = xstrdup("");
        if (b->category == NULL)
            return json_fail(j, "out of memory");
    }
    b->has_amount = 0;
    b->amount = 0.0;
    return 0;
}

/* Read the whole file, parse the top-level array of bid objects. */
static int load_json(const char *path, BidVec *out)
{
    FILE *fp = fopen(path, "r");
    long size;
    char *text;
    Json j;
    size_t index = 0;
    int rc = 1;

    if (fp == NULL) {
        fprintf(stderr, "bidtool: cannot open '%s'\n", path);
        return 1;
    }
    if (fseek(fp, 0, SEEK_END) != 0) {
        fprintf(stderr, "bidtool: cannot read '%s'\n", path);
        fclose(fp);
        return 1;
    }
    size = ftell(fp);
    if (size < 0) {
        fprintf(stderr, "bidtool: cannot read '%s'\n", path);
        fclose(fp);
        return 1;
    }
    rewind(fp);
    text = malloc((size_t)size + 1);
    if (text == NULL) {
        fprintf(stderr, "bidtool: out of memory\n");
        fclose(fp);
        return 1;
    }
    if (size > 0 && fread(text, 1, (size_t)size, fp) != (size_t)size) {
        fprintf(stderr, "bidtool: cannot read '%s'\n", path);
        free(text);
        fclose(fp);
        return 1;
    }
    text[size] = '\0';
    fclose(fp);

    j.p = text;
    j.path = path;
    j.err[0] = '\0';

    json_ws(&j);
    if (*j.p != '[') {
        fprintf(stderr, "bidtool: '%s': expected a JSON array of bids\n", path);
        goto done;
    }
    j.p++;
    json_ws(&j);
    if (*j.p == ']') {
        j.p++;
        json_ws(&j);
        if (*j.p != '\0') {
            fprintf(stderr, "bidtool: '%s': trailing data after JSON array\n",
                    path);
            goto done;
        }
        rc = 0;
        goto done;
    }
    for (;;) {
        Bid b;
        json_ws(&j);
        if (json_parse_bid(&j, &b, index) != 0) {
            fprintf(stderr, "bidtool: '%s': %s\n", path, j.err);
            bid_free(&b);
            goto done;
        }
        if (bidvec_push(out, &b) != 0) {
            fprintf(stderr, "bidtool: out of memory\n");
            bid_free(&b);
            goto done;
        }
        index++;
        json_ws(&j);
        if (*j.p == ',') {
            j.p++;
            continue;
        }
        if (*j.p == ']') {
            j.p++;
            break;
        }
        fprintf(stderr, "bidtool: '%s': expected ',' or ']' after entry %zu\n",
                path, index - 1);
        goto done;
    }
    json_ws(&j);
    if (*j.p != '\0') {
        fprintf(stderr, "bidtool: '%s': trailing data after JSON array\n",
                path);
        goto done;
    }
    rc = 0;

done:
    free(text);
    return rc;
}

/* ------------------------------------------------------------------ */

int main(int argc, char **argv)
{
    const char *csv_path = "bids.csv";
    const char *data_path = NULL;
    const char *keyword = NULL;
    const char *as_of = NULL;
    long max_days = -1; /* -1 = no deadline filter */
    int csv_given = 0;
    time_t ref_time;
    BidVec bids = {0};
    int shown = 0;
    int i;

    for (i = 1; i < argc; i++) {
        const char *arg = argv[i];
        if (strcmp(arg, "--help") == 0 || strcmp(arg, "-h") == 0) {
            usage(argv[0]);
            return 0;
        } else if (strcmp(arg, "--days") == 0) {
            char *end;
            if (++i >= argc) {
                fprintf(stderr, "bidtool: --days needs a number\n");
                return 1;
            }
            max_days = strtol(argv[i], &end, 10);
            if (*end != '\0' || max_days < 0) {
                fprintf(stderr, "bidtool: --days needs a non-negative integer\n");
                return 1;
            }
        } else if (strcmp(arg, "--keyword") == 0) {
            if (++i >= argc) {
                fprintf(stderr, "bidtool: --keyword needs a string\n");
                return 1;
            }
            keyword = argv[i];
        } else if (strcmp(arg, "--as-of") == 0) {
            if (++i >= argc) {
                fprintf(stderr, "bidtool: --as-of needs a YYYY-MM-DD date\n");
                return 1;
            }
            as_of = argv[i];
        } else if (strcmp(arg, "--data") == 0) {
            if (++i >= argc) {
                fprintf(stderr, "bidtool: --data needs a path to a bids JSON file\n");
                return 1;
            }
            data_path = argv[i];
        } else if (strncmp(arg, "--data=", 7) == 0) {
            data_path = arg + 7;
            if (*data_path == '\0') {
                fprintf(stderr, "bidtool: --data needs a path to a bids JSON file\n");
                return 1;
            }
        } else if (arg[0] == '-') {
            fprintf(stderr, "bidtool: unknown option '%s'\n", arg);
            usage(argv[0]);
            return 1;
        } else {
            csv_path = arg;
            csv_given = 1;
        }
    }

    if (data_path != NULL && csv_given) {
        fprintf(stderr,
                "bidtool: cannot combine --data with a CSV file argument\n");
        return 1;
    }

    if (as_of != NULL) {
        if (parse_date(as_of, &ref_time) != 0) {
            fprintf(stderr, "bidtool: bad --as-of date '%s' (use YYYY-MM-DD)\n", as_of);
            return 1;
        }
    } else {
        time_t now = time(NULL);
        struct tm today;
        if (now == (time_t)-1 || localtime_r(&now, &today) == NULL) {
            fprintf(stderr, "bidtool: cannot read current time\n");
            return 1;
        }
        today.tm_hour = 12;
        today.tm_min = 0;
        today.tm_sec = 0;
        ref_time = mktime(&today);
    }

    if (data_path != NULL) {
        if (load_json(data_path, &bids) != 0) {
            bidvec_free(&bids);
            return 1;
        }
        fprintf(stderr, "LIVE DATA: %zu entries from %s\n",
                bids.count, data_path);
    } else {
        if (load_csv(csv_path, &bids) != 0) {
            bidvec_free(&bids);
            return 1;
        }
        if (!csv_given || strcmp(csv_path, "bids.csv") == 0)
            fprintf(stderr,
                    "SAMPLE DATA: %zu entries from %s "
                    "(bundled sample CSV — not live bids)\n",
                    bids.count, csv_path);
        else
            fprintf(stderr, "CSV DATA: %zu entries from %s\n",
                    bids.count, csv_path);
    }

    for (size_t k = 0; k < bids.count; k++) {
        Bid *b = &bids.items[k];
        time_t due;
        long days_left;

        if (parse_date(b->due_date, &due) != 0) {
            fprintf(stderr, "bidtool: bad due date '%s'\n", b->due_date);
            bidvec_free(&bids);
            return 1;
        }
        days_left = days_between(ref_time, due);
        if (max_days >= 0 && (days_left < 0 || days_left > max_days))
            continue;
        if (keyword != NULL &&
            !contains_ci(b->title, keyword) &&
            !contains_ci(b->agency, keyword) &&
            !contains_ci(b->category, keyword))
            continue;

        if (b->has_amount) {
            printf("%s | %s | %s | due %s (in %ld day%s) | $%.2f\n",
                   b->id, b->title, b->agency, b->due_date,
                   days_left, days_left == 1 ? "" : "s", b->amount);
        } else {
            printf("%s | %s | %s | due %s (in %ld day%s) | %s | status: %s\n",
                   b->id, b->title, b->agency, b->due_date,
                   days_left, days_left == 1 ? "" : "s", b->category,
                   b->status != NULL ? b->status : "unknown");
        }
        shown++;
    }

    printf("%d bid(s) shown.\n", shown);
    bidvec_free(&bids);
    return 0;
}
