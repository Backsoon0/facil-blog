---
title: 在 C 语言中优雅地处理 HTTP 与内存安全
pubDate: 2026-12-08
description: 聊聊 facil.io 的二进制安全字符串 fio_bstr、引用计数对象 FIOBJ 以及零拷贝响应发送的设计哲学。
draft: false
---

写 C 语言 Web 服务时，最容易出问题的往往不是路由逻辑，而是字符串拼接和内存生命周期管理。传统 `strcat` / `snprintf` 一旦忘记计算缓冲区大小，就会埋下截断或越界隐患。

## 二进制安全字符串 `fio_bstr`

facil.io 提供的 `fio_bstr` 是一种带头部元数据（长度与容量）的动态字符串，同时又保持了与普通 `char *` 的兼容：

```c
char *html = fio_bstr_write(NULL, "<h1>", 4);
html = fio_bstr_write(html, "Hello, World", 12);
html = fio_bstr_write(html, "</h1>", 5);

/* 直接把所有权交给 HTTP 响应，发送完毕后自动调用 fio_bstr_free */
fio_http_write(h,
               .buf = html,
               .len = fio_bstr_len(html),
               .dealloc = (void (*)(void *))fio_bstr_free,
               .copy = 0,
               .finish = 1);
```

这里最优雅的设计是 `.copy = 0` 与 `.dealloc` 的配合：框架直接零拷贝发送你拼好的 HTML 缓冲区，在底层套接字写完（哪怕连接中途断开）后自动释放内存。

## 用 FIOBJ 解析配置

读取 `config.json` 也不需要引入额外的 JSON 库，直接使用 facil.io 内置的 `fiobj_json_parse` 和类 JavaScript 路径查询 `fiobj_json_find`：

```c
size_t consumed = 0;
FIOBJ root = fiobj_json_parse2(json_text, json_len, &consumed);
FIOBJ title = fiobj_json_find(root, FIO_STR_INFO1("site.title"));
if (FIOBJ_TYPE_IS(title, FIOBJ_T_STRING)) {
  fio_str_info_s s = fiobj2cstr(title);
  printf("Site title: %.*s\n", (int)s.len, s.buf);
}
fiobj_free(root);
```

## 关于性能与克制

![晨雾中的雪山与松林 — 宁静而轻盈（CC0）](/images/misty-mountain.jpg)

即使开启了实时模板渲染、动态 Gzip 压缩和每秒一次的文件变更检测，这个二进制程序在本地响应单个页面的延迟依然在亚毫秒级。技术选型的意义，有时就是用最少的抽象换取最清晰的掌控感。
