#ifndef FILTER_H
#define FILTER_H

/* 域名列表（线程安全：加载/匹配可在重载时与请求处理并发）。
 * 实例化设计，可同时创建多份（黑/白名单、二级代理名单等）。
 * 过滤模式（off/blacklist/whitelist）由调用方自行判断。 */

enum { FILTER_OFF = 0, FILTER_BLACKLIST = 1, FILTER_WHITELIST = 2 };

typedef struct filter_list filter_list;

filter_list *filter_create(void);
void filter_destroy(filter_list *f);

/* 清空列表（重载前调用） */
void filter_clear(filter_list *f);

/* 追加载入列表文件：每行一个域名，# 开头为注释，支持 *.example.com 写法。
 * 条目自动包含其全部子域名。返回载入条数；-1 = 文件打开失败。 */
int  filter_load(filter_list *f, const wchar_t *path);

/* 域名是否命中列表（精确或子域名，大小写不敏感）。0 = 未命中。 */
int  filter_match(filter_list *f, const char *host);

#endif /* FILTER_H */
