#ifndef VARION_HTTP1_HTTP_SERIALIZER_H
#define VARION_HTTP1_HTTP_SERIALIZER_H

#include "php.h"

zend_string *varion_http1_serialize_response(
    zend_string *version,
    zend_long status_code,
    zend_string *reason_phrase,
    zval *headers,
    zend_string *body
);

#endif /* VARION_HTTP1_HTTP_SERIALIZER_H */
