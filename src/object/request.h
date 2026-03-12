#ifndef VARION_HTTP1_OBJECT_REQUEST_H
#define VARION_HTTP1_OBJECT_REQUEST_H

#include "php.h"

typedef struct _varion_http1_request_object {
    zend_string *method;
    zend_string *target;
    zend_string *version;
    zval headers;
    zend_string *body;
    zend_object std;
} varion_http1_request_object;

extern zend_class_entry *varion_http1_request_ce;

static inline varion_http1_request_object *varion_http1_request_from_obj(zend_object *obj)
{
    return (varion_http1_request_object *)((char *)(obj) - XtOffsetOf(varion_http1_request_object, std));
}

#define Z_VARION_HTTP1_REQUEST_OBJ_P(zv) varion_http1_request_from_obj(Z_OBJ_P((zv)))

int varion_http1_register_request_class(INIT_FUNC_ARGS);

#endif /* VARION_HTTP1_OBJECT_REQUEST_H */
