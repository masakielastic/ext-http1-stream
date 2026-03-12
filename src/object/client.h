#ifndef VARION_HTTP1_OBJECT_CLIENT_H
#define VARION_HTTP1_OBJECT_CLIENT_H

#include "php.h"
#include "main/php_streams.h"

typedef struct _varion_http1_client_object {
    double timeout_seconds;
    zend_bool keep_alive;
    php_stream *persistent_stream;
    zend_string *persistent_endpoint;
    zend_object std;
} varion_http1_client_object;

extern zend_class_entry *varion_http1_client_ce;

static inline varion_http1_client_object *varion_http1_client_from_obj(zend_object *obj)
{
    return (varion_http1_client_object *)((char *)(obj) - XtOffsetOf(varion_http1_client_object, std));
}

#define Z_VARION_HTTP1_CLIENT_OBJ_P(zv) varion_http1_client_from_obj(Z_OBJ_P((zv)))

int varion_http1_register_client_class(INIT_FUNC_ARGS);

#endif /* VARION_HTTP1_OBJECT_CLIENT_H */
