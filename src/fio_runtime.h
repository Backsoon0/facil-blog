#ifndef FACIL_BLOG_FIO_RUNTIME_H
#define FACIL_BLOG_FIO_RUNTIME_H

/* Always define FIO_EXTERN so symbols have external linkage across TUs.
 * src/fio_runtime.c additionally defines FIO_EXTERN_COMPLETE to emit definitions. */
#define FIO_EXTERN

/* Disable built-in TLS / OpenSSL auto-detection by default (TLS is terminated
 * at Cloud Run / Caddy / CDN). Pass -DBLOG_ENABLE_TLS to re-enable. */
#ifndef BLOG_ENABLE_TLS
#ifndef FIO_NO_TLS
#define FIO_NO_TLS 1
#endif
#endif

#define FIO_HTTP
#define FIO_FIOBJ
#define FIO_CLI
#define FIO_TIME
#include "../third_party/fio-stl.h"

#endif /* FACIL_BLOG_FIO_RUNTIME_H */
