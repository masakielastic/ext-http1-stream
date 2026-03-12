#ifdef HAVE_CONFIG_H
# include "config.h"
#endif

#include "php.h"
#include "src/http/serializer.h"

#include "Zend/zend_smart_str.h"

static zend_bool varion_http1_value_has_chunked_token(const char *value, size_t len)
{
    const char *cursor = value;
    const char *end = value + len;

    while (cursor < end) {
        const char *token_start = cursor;
        const char *token_end = NULL;
        size_t token_len = 0;

        while (token_start < end && (token_start[0] == ' ' || token_start[0] == '\t' || token_start[0] == ',')) {
            token_start++;
        }
        if (token_start >= end) {
            break;
        }

        token_end = token_start;
        while (token_end < end && token_end[0] != ',') {
            token_end++;
        }

        token_len = (size_t) (token_end - token_start);
        while (token_len > 0 && (token_start[token_len - 1] == ' ' || token_start[token_len - 1] == '\t')) {
            token_len--;
        }

        if (token_len == sizeof("chunked") - 1 &&
            zend_binary_strcasecmp(token_start, token_len, "chunked", sizeof("chunked") - 1) == 0) {
            return 1;
        }

        cursor = (token_end < end) ? token_end + 1 : end;
    }

    return 0;
}

static zend_bool varion_http1_headers_use_chunked(zval *headers)
{
    zval *value = NULL;
    zend_string *key = NULL;

    ZEND_HASH_FOREACH_STR_KEY_VAL(Z_ARRVAL_P(headers), key, value) {
        zend_string *value_str = NULL;
        if (key == NULL) {
            continue;
        }
        if (zend_binary_strcasecmp(ZSTR_VAL(key), ZSTR_LEN(key), "Transfer-Encoding", sizeof("Transfer-Encoding") - 1) != 0) {
            continue;
        }

        value_str = zval_get_string(value);
        if (varion_http1_value_has_chunked_token(ZSTR_VAL(value_str), ZSTR_LEN(value_str))) {
            zend_string_release(value_str);
            return 1;
        }
        zend_string_release(value_str);
    } ZEND_HASH_FOREACH_END();

    return 0;
}

zend_string *varion_http1_serialize_response(
    zend_string *version,
    zend_long status_code,
    zend_string *reason_phrase,
    zval *headers,
    zend_string *body
)
{
    smart_str buffer = {0};
    zval *value = NULL;
    zend_string *key = NULL;
    zend_bool use_chunked = varion_http1_headers_use_chunked(headers);

    smart_str_appends(&buffer, "HTTP/");
    smart_str_append(&buffer, version);
    smart_str_appendc(&buffer, ' ');
    smart_str_append_long(&buffer, status_code);
    smart_str_appendc(&buffer, ' ');
    smart_str_append(&buffer, reason_phrase);
    smart_str_appends(&buffer, "\r\n");

    ZEND_HASH_FOREACH_STR_KEY_VAL(Z_ARRVAL_P(headers), key, value) {
        zend_string *value_str = NULL;
        if (key == NULL) {
            continue;
        }
        if (use_chunked &&
            zend_binary_strcasecmp(ZSTR_VAL(key), ZSTR_LEN(key), "Content-Length", sizeof("Content-Length") - 1) == 0) {
            continue;
        }

        value_str = zval_get_string(value);

        smart_str_append(&buffer, key);
        smart_str_appends(&buffer, ": ");
        smart_str_append(&buffer, value_str);
        smart_str_appends(&buffer, "\r\n");

        zend_string_release(value_str);
    } ZEND_HASH_FOREACH_END();

    smart_str_appends(&buffer, "\r\n");
    if (use_chunked) {
        if (ZSTR_LEN(body) > 0) {
            smart_str_append_printf(&buffer, "%zx", ZSTR_LEN(body));
            smart_str_appends(&buffer, "\r\n");
            smart_str_append(&buffer, body);
            smart_str_appends(&buffer, "\r\n");
        }
        smart_str_appends(&buffer, "0\r\n\r\n");
    } else if (ZSTR_LEN(body) > 0) {
        smart_str_append(&buffer, body);
    }

    smart_str_0(&buffer);
    if (buffer.s == NULL) {
        return zend_string_init("", 0, 0);
    }

    return buffer.s;
}
