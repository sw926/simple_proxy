/* CI 测试入口：控制台版代理（仅 Windows），供自动化测试驱动。
 * 用法: test_proxy.exe [-p port] [-b local|all] [-m off|blacklist|whitelist]
 *                      [-l 名单文件] [-a 访问日志文件]
 *                      [-u 二级代理host:port] [-L 二级代理名单]
 * 运行 120 秒后自动退出。 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "proxy.h"
#include "filter.h"
#include "routing.h"

static FILE *g_acc;
static filter_list *g_blk;
static int g_mode = FILTER_OFF;

static void access_writer(const char *line) {
    if (g_acc) {
        fputs(line, g_acc);
        fputc('\n', g_acc);
        fflush(g_acc);
    }
}

/* 黑/白名单判定（与 tray 的 block_check_cb 同语义） */
static int test_block_cb(const char *host) {
    int hit;
    if (g_mode == FILTER_OFF || !host || !*host) return 0;
    if (strlen(host) >= 256) return g_mode == FILTER_BLACKLIST ? 0 : 1;
    hit = filter_match(g_blk, host);
    return g_mode == FILTER_BLACKLIST ? hit : !hit;
}

static void log_stderr(const char *line) {
    fprintf(stderr, "[proxy] %s\n", line);
}

static void usage(void) {
    fprintf(stderr,
            "usage: test_proxy.exe [-p port] [-b local|all] "
            "[-m off|blacklist|whitelist] [-l listfile] [-a accesslog] "
            "[-u upstream_host:port] [-L upstream_listfile]\n");
}

int main(int argc, char **argv) {
    int port = PROXY_DEFAULT_PORT, bind_lan = 0, i;
    const char *mode_s = "off", *list = NULL, *acc = NULL;
    const char *upaddr = NULL, *uplist = NULL;
    char err[160];

    for (i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "-p") && i + 1 < argc) port = atoi(argv[++i]);
        else if (!strcmp(argv[i], "-b") && i + 1 < argc) bind_lan = !strcmp(argv[++i], "all");
        else if (!strcmp(argv[i], "-m") && i + 1 < argc) mode_s = argv[++i];
        else if (!strcmp(argv[i], "-l") && i + 1 < argc) list = argv[++i];
        else if (!strcmp(argv[i], "-a") && i + 1 < argc) acc = argv[++i];
        else if (!strcmp(argv[i], "-u") && i + 1 < argc) upaddr = argv[++i];
        else if (!strcmp(argv[i], "-L") && i + 1 < argc) uplist = argv[++i];
        else { usage(); return 1; }
    }
    if (port < 1 || port > 65535) { usage(); return 1; }
    if (nc_init() != 0) return 1;

    if (acc) {
        g_acc = fopen(acc, "w");
        proxy_set_access_log(access_writer);
    }
    g_blk = filter_create();
    if (list && strcmp(mode_s, "off") != 0) {
        wchar_t wpath[1024];
        int n;
        g_mode = !strcmp(mode_s, "blacklist") ? FILTER_BLACKLIST
                 : !strcmp(mode_s, "whitelist") ? FILTER_WHITELIST : FILTER_OFF;
        MultiByteToWideChar(CP_UTF8, 0, list, -1, wpath, 1024);
        n = filter_load(g_blk, wpath);
        fprintf(stderr, "filter mode=%s loaded=%d\n", mode_s, n);
        proxy_set_filter(test_block_cb);
    }
    routing_init();
    if (upaddr && upaddr[0]) {
        wchar_t wl[1024];
        int rn;
        if (uplist && uplist[0])
            MultiByteToWideChar(CP_UTF8, 0, uplist, -1, wl, 1024);
        rn = routing_set(upaddr, uplist && uplist[0] ? wl : NULL,
                         port, err, (int)sizeof err);
        fprintf(stderr, "upstream=%s loaded=%d\n", upaddr, rn);
        if (rn >= 0) proxy_set_upstream(routing_lookup);
        else fprintf(stderr, "%s\n", err);
    }

    proxy_set_log(log_stderr);
    if (proxy_start(port, bind_lan, err, sizeof err) != 0) {
        fprintf(stderr, "%s\n", err);
        return 1;
    }
    fprintf(stderr, "test_proxy listening on %s:%d\n",
            bind_lan ? "0.0.0.0" : "127.0.0.1", port);
    fflush(stderr);

    Sleep(120000);

    proxy_stop();
    nc_cleanup();
    return 0;
}
