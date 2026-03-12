#ifdef HAVE_CONFIG_H
# include "config.h"
#endif

#include "php.h"
#include "src/http/serializer.h"

#include "Zend/zend_smart_str.h"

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

        value_str = zval_get_string(value);

        smart_str_append(&buffer, key);
        smart_str_appends(&buffer, ": ");
        smart_str_append(&buffer, value_str);
        smart_str_appends(&buffer, "\r\n");

        zend_string_release(value_str);
    } ZEND_HASH_FOREACH_END();

    smart_str_appends(&buffer, "\r\n");
    if (ZSTR_LEN(body) > 0) {
        smart_str_append(&buffer, body);
    }

    smart_str_0(&buffer);
    if (buffer.s == NULL) {
        return zend_string_init("", 0, 0);
    }

    return buffer.s;
}
