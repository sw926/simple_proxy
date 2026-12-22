/* 二级代理路由状态：上游 "host:port" + 命中即走上游的域名白名单。
 * g_lock 保护地址与列表指针，替换时先在锁外准备好新列表再原子换入。 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include "routing.h"
#include "filter.h"
#include "proxy.h"

static CRITICAL_SECTION g_lock;
static int g_inited;
static filter_list *g_list;
static char g_addr[600]; /* 规范化 "host:port"（IPv6 带方括号） */

void routing_init(void) {
    if (!g_inited) {
        InitializeCriticalSection(&g_lock);
        g_inited = 1;
    }
}

static int loopback_host(const char *h) {
    return !strcmp(h, "127.0.0.1") || !strcmp(h, "localhost") ||
           !strcmp(h, "::1") || !strcmp(h, "[::1]");
}

/* 停用并清空（配置无效/关闭时调用） */
static void disable(void) {
    filter_list *old;
    EnterCriticalSection(&g_lock);
    g_addr[0] = 0;
    old = g_list;
    g_list = NULL;
    LeaveCriticalSection(&g_lock);
    filter_destroy(old);
}

int routing_set(const char *addr, const wchar_t *listfile, int self_port,
                char *errbuf, int errbuf_len) {
    char host[512];
    int port, loaded = 0, ok = 0;
    filter_list *nl = NULL, *old = NULL;

    if (!g_inited) routing_init();
    if (errbuf && errbuf_len > 0) errbuf[0] = 0;

    if (!addr || !addr[0]) { /* 留空 = 关闭 */
        disable();
        return 0;
    }

    if (!proxy_parse_authority(addr, host, sizeof host, &port, 0) ||
        port < 1 || port > 65535) {
        if (errbuf) snprintf(errbuf, errbuf_len, "二级代理地址无效: %s", addr);
        goto fail;
    }
    if (port == self_port && loopback_host(host)) {
        if (errbuf) snprintf(errbuf, errbuf_len, "二级代理不能指向本程序自身");
        goto fail;
    }
    nl = filter_create();
    if (!nl) {
        if (errbuf) snprintf(errbuf, errbuf_len, "内存不足，二级代理未启用");
        goto fail;
    }
    if (listfile && listfile[0]) {
        loaded = filter_load(nl, listfile);
        if (loaded < 0) loaded = 0; /* 名单缺失/打不开 → 空名单（全部直连） */
    }

    EnterCriticalSection(&g_lock);
    if (strchr(host, ':'))
        snprintf(g_addr, sizeof g_addr, "[%s]:%d", host, port);
    else
        snprintf(g_addr, sizeof g_addr, "%s:%d", host, port);
    old = g_list;
    g_list = nl;
    LeaveCriticalSection(&g_lock);
    filter_destroy(old);
    nl = NULL;
    ok = 1;

fail:
    if (!ok) disable();
    filter_destroy(nl);
    return ok ? loaded : -1;
}

int routing_lookup(const char *host, char *out, int outsz) {
    int hit = 0;
    if (!g_inited || !host || !*host || !out || outsz <= 0) return 0;
    EnterCriticalSection(&g_lock);
    if (g_addr[0] && g_list && filter_match(g_list, host)) {
        snprintf(out, (size_t)outsz, "%s", g_addr);
        hit = 1;
    }
    LeaveCriticalSection(&g_lock);
    return hit;
}
