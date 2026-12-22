#ifndef ROUTING_H
#define ROUTING_H

/* 二级代理路由：一个上游地址 + 域名白名单。状态带锁整体替换，
 * 查询（工作线程）与重载（主线程）并发安全。 */

void routing_init(void);

/* 设置/关闭二级代理。addr 为 "host:port"（UTF-8；NULL/空 = 关闭）；
 * listfile 为白名单文件（宽字符，可 NULL）。self_port 用于防回环。
 * 返回载入的名单条数（关闭时 0）；-1 = 配置无效并已禁用，原因在 errbuf。 */
int  routing_set(const char *addr, const wchar_t *listfile, int self_port,
                 char *errbuf, int errbuf_len);

/* proxy 回调：host 命中白名单时返回 1 并把 "host:port" 写入 out */
int  routing_lookup(const char *host, char *out, int outsz);

#endif /* ROUTING_H */
