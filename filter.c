/* 域名列表：精确 + 子域名匹配（example.com 可匹配 a.example.com）。
 * 每个实例自带临界区，重载与并发查询安全。 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include "filter.h"

#define FILTER_MAX_BYTES (1024 * 1024)

struct filter_list {
    CRITICAL_SECTION lock;
    char **ent;
    int n, cap;
};

static void lower_ascii(char *s) {
    for (; *s; s++)
        if (*s >= 'A' && *s <= 'Z') *s += 32;
}

filter_list *filter_create(void) {
    filter_list *f = malloc(sizeof *f);
    if (!f) return NULL;
    InitializeCriticalSection(&f->lock);
    f->ent = NULL;
    f->n = f->cap = 0;
    return f;
}

void filter_destroy(filter_list *f) {
    if (!f) return;
    filter_clear(f);
    DeleteCriticalSection(&f->lock);
    free(f);
}

void filter_clear(filter_list *f) {
    int i;
    if (!f) return;
    EnterCriticalSection(&f->lock);
    for (i = 0; i < f->n; i++) free(f->ent[i]);
    free(f->ent);
    f->ent = NULL;
    f->n = f->cap = 0;
    LeaveCriticalSection(&f->lock);
}

/* 追加一条：1=成功 0=忽略 -1=内存失败。raw 区间 [raw, raw+len)。 */
static int add_entry(filter_list *f, const char *raw, size_t len) {
    size_t a = 0, b = len, i;
    char *e;
    while (a < b && (raw[a] == ' ' || raw[a] == '\t' || raw[a] == '\r')) a++;
    while (b > a && (raw[b - 1] == ' ' || raw[b - 1] == '\t' || raw[b - 1] == '\r')) b--;
    if (b - a == 0 || b - a > 253) return 0;
    if (raw[a] == '#') return 0; /* 注释行 */
    for (i = a; i < b; i++)
        if (raw[i] == '/' || raw[i] == ' ' || raw[i] == '\t' ||
            raw[i] == '\r' || raw[i] == '\n') return 0;
    if (b - a > 2 && raw[a] == '*' && raw[a + 1] == '.') a += 2; /* *.x → x */

    if (f->n == f->cap) {
        int ncap = f->cap ? f->cap * 2 : 64;
        char **ne = realloc(f->ent, (size_t)ncap * sizeof *ne);
        if (!ne) return -1;
        f->ent = ne;
        f->cap = ncap;
    }
    e = malloc(b - a + 1);
    if (!e) return -1;
    memcpy(e, raw + a, b - a);
    e[b - a] = 0;
    lower_ascii(e);
    f->ent[f->n++] = e;
    return 1;
}

int filter_load(filter_list *f, const wchar_t *path) {
    FILE *fp;
    char *buf;
    size_t len, pos;
    int added = 0;

    if (!f) return -1;
    fp = _wfopen(path, L"rb");
    if (!fp) return -1;
    buf = malloc(FILTER_MAX_BYTES + 1);
    if (!buf) { fclose(fp); return -1; }
    len = fread(buf, 1, FILTER_MAX_BYTES, fp);
    fclose(fp);
    buf[len] = 0;

    pos = (len >= 3 && (unsigned char)buf[0] == 0xEF &&
           (unsigned char)buf[1] == 0xBB && (unsigned char)buf[2] == 0xBF) ? 3 : 0;

    EnterCriticalSection(&f->lock);
    while (pos < len) {
        size_t nl = pos;
        int r;
        while (nl < len && buf[nl] != '\n') nl++;
        r = add_entry(f, buf + pos, nl - pos);
        if (r < 0) break;
        if (r > 0) added++;
        pos = nl + 1;
    }
    LeaveCriticalSection(&f->lock);
    free(buf);
    return added;
}

int filter_match(filter_list *f, const char *host) {
    char h[256];
    size_t hl, i;
    int found = 0;

    if (!f || !host || !*host) return 0;
    hl = strlen(host);
    if (hl >= sizeof h) return 0; /* 超长域名不参与匹配 */
    memcpy(h, host, hl + 1);
    lower_ascii(h);
    if (hl && h[hl - 1] == '.') h[--hl] = 0; /* FQDN 结尾点 */

    EnterCriticalSection(&f->lock);
    for (i = 0; i < (size_t)f->n; i++) {
        size_t el = strlen(f->ent[i]);
        if (el == 0 || el > hl) continue;
        if (!strcmp(h + hl - el, f->ent[i]) && (el == hl || h[hl - el - 1] == '.')) {
            found = 1;
            break;
        }
    }
    LeaveCriticalSection(&f->lock);
    return found;
}
