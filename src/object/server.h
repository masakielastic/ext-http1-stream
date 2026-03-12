#ifndef VARION_HTTP1_OBJECT_SERVER_H
#define VARION_HTTP1_OBJECT_SERVER_H

#include "php.h"
#include "main/php_streams.h"

typedef struct _varion_http1_server_object {
    zend_string *address;
    zend_long port;
    zend_long backlog;
    php_stream *listener;
    zend_bool is_listening;
    zend_object std;
} varion_http1_server_object;

extern zend_class_entry *varion_http1_server_ce;

static inline varion_http1_server_object *varion_http1_server_from_obj(zend_object *obj)
{
    return (varion_http1_server_object *)((char *)(obj) - XtOffsetOf(varion_http1_server_object, std));
}

#define Z_VARION_HTTP1_SERVER_OBJ_P(zv) varion_http1_server_from_obj(Z_OBJ_P((zv)))

int varion_http1_register_server_class(INIT_FUNC_ARGS);

#endif /* VARION_HTTP1_OBJECT_SERVER_H */
