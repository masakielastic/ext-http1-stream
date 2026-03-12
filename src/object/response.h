#ifndef VARION_HTTP1_OBJECT_RESPONSE_H
#define VARION_HTTP1_OBJECT_RESPONSE_H

#include "php.h"

typedef struct _varion_http1_response_object {
    zend_long status_code;
    zend_string *reason_phrase;
    zend_string *version;
    zval headers;
    zend_string *body;
    zend_object std;
} varion_http1_response_object;

extern zend_class_entry *varion_http1_response_ce;

static inline varion_http1_response_object *varion_http1_response_from_obj(zend_object *obj)
{
    return (varion_http1_response_object *)((char *)(obj) - XtOffsetOf(varion_http1_response_object, std));
}

#define Z_VARION_HTTP1_RESPONSE_OBJ_P(zv) varion_http1_response_from_obj(Z_OBJ_P((zv)))

int varion_http1_register_response_class(INIT_FUNC_ARGS);

#endif /* VARION_HTTP1_OBJECT_RESPONSE_H */
