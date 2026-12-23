#ifndef PROXY_H
#define PROXY_H

#include "net_compat.h"

#define PROXY_DEFAULT_PORT 8080

/* 设置日志回调（会被工作线程调用，需线程安全；NULL 表示丢弃日志） */
void proxy_set_log(void (*fn)(const char *line));

/* 访问日志回调：每个代理请求一行摘要（如 "CONNECT example.com:443 BLOCKED"）。
 * 工作线程调用，需线程安全；NULL 表示关闭。 */
void proxy_set_access_log(void (*fn)(const char *line));

/* 域名过滤回调：请求发出前以目标 host 调用，返回 1 = 拦截（回 403）。
 * 工作线程调用，需线程安全；NULL 表示不过滤。 */
void proxy_set_filter(int (*fn)(const char *host));

/* 二级代理路由回调：命中时返回 1 并把上游 "host:port" 写入 out，返回 0 = 直连。
 * 工作线程调用，需线程安全；NULL = 全部直连。 */
void proxy_set_upstream(int (*fn)(const char *host, char *out, int outsz));

/* 解析 "host:port" / "host" / "[IPv6]:port"（port 缺省取 def_port）。
 * 返回 1 = 成功；port 需调用方再校验 1-65535。 */
int proxy_parse_authority(const char *a, char *host, size_t hsz, int *port, int def_port);

/* 在 port 启动监听与工作线程。bind_lan 非 0 时监听 0.0.0.0（局域网可用），
 * 否则仅监听 127.0.0.1。
 * 成功返回 0；失败返回 -1 并把原因写入 errbuf。 */
int proxy_start(int port, int bind_lan, char *errbuf, int errbuf_len);

/* 停止监听（已建立的连接会继续服务到自然结束） */
void proxy_stop(void);

/* 当前监听端口；未运行返回 -1 */
int proxy_port(void);

#endif /* PROXY_H */
