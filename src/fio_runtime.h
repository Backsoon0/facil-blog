#ifndef FACIL_BLOG_FIO_RUNTIME_H
#define FACIL_BLOG_FIO_RUNTIME_H

/* Always define FIO_EXTERN so symbols have external linkage across TUs.
 * src/fio_runtime.c additionally defines FIO_EXTERN_COMPLETE to emit definitions. */
#define FIO_EXTERN

#define FIO_HTTP
#define FIO_FIOBJ
#define FIO_CLI
#define FIO_TIME
#include "../third_party/fio-stl.h"

#endif /* FACIL_BLOG_FIO_RUNTIME_H */
