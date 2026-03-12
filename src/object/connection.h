#ifndef VARION_HTTP1_OBJECT_CONNECTION_H
#define VARION_HTTP1_OBJECT_CONNECTION_H

#include "php.h"
#include "main/php_streams.h"

typedef struct _varion_http1_connection_object {
    php_stream *stream;
    zend_bool is_open;
    zend_bool blocking;
    double timeout_seconds;
    zend_object std;
} varion_http1_connection_object;

extern zend_class_entry *varion_http1_connection_ce;

static inline varion_http1_connection_object *varion_http1_connection_from_obj(zend_object *obj)
{
    return (varion_http1_connection_object *)((char *)(obj) - XtOffsetOf(varion_http1_connection_object, std));
}

#define Z_VARION_HTTP1_CONNECTION_OBJ_P(zv) varion_http1_connection_from_obj(Z_OBJ_P((zv)))

int varion_http1_register_connection_class(INIT_FUNC_ARGS);

#endif /* VARION_HTTP1_OBJECT_CONNECTION_H */
