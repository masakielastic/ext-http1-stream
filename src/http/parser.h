#ifndef VARION_HTTP1_HTTP_PARSER_H
#define VARION_HTTP1_HTTP_PARSER_H

#include "php.h"

typedef struct _varion_http1_parsed_request {
    zend_string *method;
    zend_string *target;
    zend_string *version;
    zval headers;
    zend_string *body;
} varion_http1_parsed_request;

typedef struct _varion_http1_parsed_response {
    zend_long status_code;
    zend_string *reason_phrase;
    zend_string *version;
    zval headers;
    zend_string *body;
} varion_http1_parsed_response;

typedef enum _varion_http1_chunked_state {
    VARION_HTTP1_CHUNKED_INVALID = -1,
    VARION_HTTP1_CHUNKED_INCOMPLETE = 0,
    VARION_HTTP1_CHUNKED_COMPLETE = 1
} varion_http1_chunked_state;

void varion_http1_parsed_request_destroy(varion_http1_parsed_request *parsed);
int varion_http1_parse_request(zend_string *raw, varion_http1_parsed_request *out, zend_string **error_message);
void varion_http1_parsed_response_destroy(varion_http1_parsed_response *parsed);
int varion_http1_parse_response(zend_string *raw, varion_http1_parsed_response *out, zend_string **error_message);
varion_http1_chunked_state varion_http1_chunked_body_inspect(
    const char *body,
    size_t len,
    size_t *consumed,
    zend_string **error_message
);
int varion_http1_decode_chunked_body(
    const char *body,
    size_t len,
    zend_string **decoded,
    zend_string **error_message
);

#endif /* VARION_HTTP1_HTTP_PARSER_H */
