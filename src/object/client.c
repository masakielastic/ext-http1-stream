#ifdef HAVE_CONFIG_H
# include "config.h"
#endif

#include "php.h"
#include "Zend/zend_exceptions.h"
#include "Zend/zend_smart_str.h"
#include "src/exception.h"
#include "src/http/parser.h"
#include "src/object/client.h"
#include "src/object/response.h"

#include "ext/standard/url.h"

#include <limits.h>
#include <sys/time.h>

#define VARION_HTTP1_CLIENT_READ_CHUNK 4096
#define VARION_HTTP1_CLIENT_MAX_RESPONSE_SIZE (8 * 1024 * 1024)

zend_class_entry *varion_http1_client_ce = NULL;
static zend_object_handlers varion_http1_client_object_handlers;

ZEND_BEGIN_ARG_INFO_EX(arginfo_varion_http1_client___construct, 0, 0, 0)
    ZEND_ARG_TYPE_INFO(0, timeoutSeconds, IS_DOUBLE, 1)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_varion_http1_client_get_timeout, 0, 0, IS_DOUBLE, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_varion_http1_client_set_timeout, 0, 1, IS_VOID, 0)
    ZEND_ARG_TYPE_INFO(0, timeoutSeconds, IS_DOUBLE, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_varion_http1_client_set_keep_alive, 0, 1, IS_VOID, 0)
    ZEND_ARG_TYPE_INFO(0, enabled, _IS_BOOL, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_varion_http1_client_is_keep_alive, 0, 0, _IS_BOOL, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_varion_http1_client_close, 0, 0, IS_VOID, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_OBJ_INFO_EX(arginfo_varion_http1_client_request, 0, 2, Varion\\Http1\\Response, 0)
    ZEND_ARG_TYPE_INFO(0, method, IS_STRING, 0)
    ZEND_ARG_TYPE_INFO(0, url, IS_STRING, 0)
    ZEND_ARG_ARRAY_INFO(0, headers, 1)
    ZEND_ARG_TYPE_INFO(0, body, IS_STRING, 1)
ZEND_END_ARG_INFO()

static void varion_http1_client_close_persistent_stream(varion_http1_client_object *obj)
{
    if (obj->persistent_stream != NULL) {
        php_stream_close(obj->persistent_stream);
        obj->persistent_stream = NULL;
    }
    if (obj->persistent_endpoint != NULL) {
        zend_string_release(obj->persistent_endpoint);
        obj->persistent_endpoint = NULL;
    }
}

static int varion_http1_client_make_timeval(double timeout_seconds, struct timeval *tv, int arg_no)
{
    if (timeout_seconds < 0) {
        zend_argument_value_error(arg_no, "must be greater than or equal to 0");
        return FAILURE;
    }

    tv->tv_sec = (time_t) timeout_seconds;
    tv->tv_usec = (suseconds_t) ((timeout_seconds - (double) tv->tv_sec) * 1000000.0);
    if (tv->tv_usec < 0) {
        tv->tv_usec = 0;
    } else if (tv->tv_usec >= 1000000) {
        tv->tv_sec += tv->tv_usec / 1000000;
        tv->tv_usec %= 1000000;
    }

    return SUCCESS;
}

static const char *varion_http1_client_find_header_terminator(const char *buf, size_t len)
{
    size_t i;
    if (len < 4) {
        return NULL;
    }

    for (i = 0; i + 3 < len; i++) {
        if (buf[i] == '\r' && buf[i + 1] == '\n' && buf[i + 2] == '\r' && buf[i + 3] == '\n') {
            return buf + i;
        }
    }

    return NULL;
}

static void varion_http1_client_trim_lws(const char **start, size_t *len)
{
    while (*len > 0 && ((*start)[0] == ' ' || (*start)[0] == '\t')) {
        (*start)++;
        (*len)--;
    }
    while (*len > 0 && ((*start)[*len - 1] == ' ' || (*start)[*len - 1] == '\t')) {
        (*len)--;
    }
}

static zend_bool varion_http1_client_value_has_chunked_token(const char *value, size_t len)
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
        varion_http1_client_trim_lws(&token_start, &token_len);
        if (token_len == sizeof("chunked") - 1 &&
            zend_binary_strcasecmp(token_start, token_len, "chunked", sizeof("chunked") - 1) == 0) {
            return 1;
        }

        cursor = (token_end < end) ? token_end + 1 : end;
    }

    return 0;
}

static zend_bool varion_http1_client_value_has_token(const char *value, size_t len, const char *token, size_t token_len)
{
    const char *cursor = value;
    const char *end = value + len;

    while (cursor < end) {
        const char *token_start = cursor;
        const char *token_end = NULL;
        size_t current_len = 0;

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

        current_len = (size_t) (token_end - token_start);
        varion_http1_client_trim_lws(&token_start, &current_len);
        if (current_len == token_len && zend_binary_strcasecmp(token_start, current_len, token, token_len) == 0) {
            return 1;
        }

        cursor = (token_end < end) ? token_end + 1 : end;
    }

    return 0;
}

static int varion_http1_client_parse_content_length(
    const char *head_start,
    size_t head_len,
    zend_bool *has_content_length,
    size_t *content_length,
    zend_bool *is_chunked,
    zend_string **error_message
)
{
    const char *cursor = head_start;
    const char *head_end = head_start + head_len;
    const char *line_end = NULL;

    *has_content_length = 0;
    *content_length = 0;
    *is_chunked = 0;

    while (cursor < head_end) {
        const char *colon = NULL;
        const char *name = NULL;
        const char *value = NULL;
        size_t name_len = 0;
        size_t value_len = 0;
        size_t parsed_len = 0;
        size_t i;

        line_end = memchr(cursor, '\n', (size_t) (head_end - cursor));
        if (line_end == NULL) {
            line_end = head_end;
        } else {
            if (line_end > cursor && line_end[-1] == '\r') {
                line_end--;
            }
        }

        if (line_end == cursor) {
            break;
        }

        colon = memchr(cursor, ':', (size_t) (line_end - cursor));
        if (colon == NULL) {
            *error_message = zend_string_init("Malformed header line", sizeof("Malformed header line") - 1, 0);
            return FAILURE;
        }

        name = cursor;
        name_len = (size_t) (colon - cursor);
        value = colon + 1;
        value_len = (size_t) (line_end - value);
        varion_http1_client_trim_lws(&name, &name_len);
        varion_http1_client_trim_lws(&value, &value_len);

        if (name_len == sizeof("Content-Length") - 1 &&
            zend_binary_strcasecmp(name, name_len, "Content-Length", sizeof("Content-Length") - 1) == 0) {
            if (value_len == 0) {
                *error_message = zend_string_init("Invalid Content-Length", sizeof("Invalid Content-Length") - 1, 0);
                return FAILURE;
            }

            for (i = 0; i < value_len; i++) {
                char ch = value[i];
                if (ch < '0' || ch > '9') {
                    *error_message = zend_string_init("Invalid Content-Length", sizeof("Invalid Content-Length") - 1, 0);
                    return FAILURE;
                }
                if (parsed_len > (SIZE_MAX / 10)) {
                    *error_message = zend_string_init("Content-Length is too large", sizeof("Content-Length is too large") - 1, 0);
                    return FAILURE;
                }
                parsed_len = (parsed_len * 10) + (size_t) (ch - '0');
            }

            *has_content_length = 1;
            *content_length = parsed_len;
        } else if (name_len == sizeof("Transfer-Encoding") - 1 &&
                   zend_binary_strcasecmp(name, name_len, "Transfer-Encoding", sizeof("Transfer-Encoding") - 1) == 0 &&
                   varion_http1_client_value_has_chunked_token(value, value_len)) {
            *is_chunked = 1;
        }

        cursor = (line_end < head_end) ? line_end + 1 : head_end;
        if (cursor < head_end && cursor[0] == '\n') {
            cursor++;
        }
    }

    return SUCCESS;
}

static int varion_http1_client_write_all(php_stream *stream, zend_string *payload)
{
    const char *ptr = ZSTR_VAL(payload);
    size_t remaining = ZSTR_LEN(payload);

    while (remaining > 0) {
        ssize_t bytes = php_stream_write(stream, ptr, remaining);
        if (bytes <= 0) {
            return FAILURE;
        }
        ptr += bytes;
        remaining -= (size_t) bytes;
    }

    return SUCCESS;
}

static int varion_http1_client_read_response_payload(php_stream *stream, zend_string **payload, zend_string **error_message)
{
    smart_str buffer = {0};
    zend_bool has_content_length = 0;
    zend_bool is_chunked = 0;
    size_t content_length = 0;
    size_t expected_total_len = 0;
    size_t header_len = 0;
    size_t chunked_consumed = 0;
    zend_bool header_parsed = 0;

    while (1) {
        char chunk[VARION_HTTP1_CLIENT_READ_CHUNK];
        ssize_t bytes_read = php_stream_read(stream, chunk, sizeof(chunk));

        if (bytes_read < 0) {
            *error_message = zend_string_init("Failed to read response from stream", sizeof("Failed to read response from stream") - 1, 0);
            smart_str_free(&buffer);
            return FAILURE;
        }

        if (bytes_read == 0) {
            break;
        }

        smart_str_appendl(&buffer, chunk, (size_t) bytes_read);

        if (buffer.s != NULL && ZSTR_LEN(buffer.s) > VARION_HTTP1_CLIENT_MAX_RESPONSE_SIZE) {
            *error_message = zend_string_init("Response exceeds maximum allowed size", sizeof("Response exceeds maximum allowed size") - 1, 0);
            smart_str_free(&buffer);
            return FAILURE;
        }

        if (!header_parsed && buffer.s != NULL) {
            const char *head_end = varion_http1_client_find_header_terminator(ZSTR_VAL(buffer.s), ZSTR_LEN(buffer.s));
            if (head_end != NULL) {
                header_len = (size_t) (head_end - ZSTR_VAL(buffer.s));
                if (varion_http1_client_parse_content_length(
                        ZSTR_VAL(buffer.s),
                        header_len,
                        &has_content_length,
                        &content_length,
                        &is_chunked,
                        error_message
                    ) != SUCCESS) {
                    smart_str_free(&buffer);
                    return FAILURE;
                }

                expected_total_len = header_len + 4 + (has_content_length ? content_length : 0);
                header_parsed = 1;
            }
        }

        if (header_parsed && buffer.s != NULL) {
            if (has_content_length && ZSTR_LEN(buffer.s) >= expected_total_len) {
                break;
            }
            if (is_chunked) {
                const char *body = ZSTR_VAL(buffer.s) + header_len + 4;
                size_t body_len = ZSTR_LEN(buffer.s) - (header_len + 4);
                varion_http1_chunked_state chunked_state = varion_http1_chunked_body_inspect(
                    body,
                    body_len,
                    &chunked_consumed,
                    error_message
                );

                if (chunked_state == VARION_HTTP1_CHUNKED_INVALID) {
                    smart_str_free(&buffer);
                    return FAILURE;
                }
                if (chunked_state == VARION_HTTP1_CHUNKED_COMPLETE) {
                    expected_total_len = header_len + 4 + chunked_consumed;
                    if (ZSTR_LEN(buffer.s) >= expected_total_len) {
                        break;
                    }
                }
            }
        }
    }

    if (buffer.s == NULL || ZSTR_LEN(buffer.s) == 0) {
        *error_message = zend_string_init("Received empty response", sizeof("Received empty response") - 1, 0);
        smart_str_free(&buffer);
        return FAILURE;
    }

    if (!header_parsed) {
        *error_message = zend_string_init("Malformed response: missing header/body separator", sizeof("Malformed response: missing header/body separator") - 1, 0);
        smart_str_free(&buffer);
        return FAILURE;
    }

    if (has_content_length && ZSTR_LEN(buffer.s) < expected_total_len) {
        *error_message = zend_string_init("Incomplete response body", sizeof("Incomplete response body") - 1, 0);
        smart_str_free(&buffer);
        return FAILURE;
    }
    if (is_chunked) {
        const char *body = ZSTR_VAL(buffer.s) + header_len + 4;
        size_t body_len = ZSTR_LEN(buffer.s) - (header_len + 4);
        varion_http1_chunked_state chunked_state = varion_http1_chunked_body_inspect(
            body,
            body_len,
            &chunked_consumed,
            error_message
        );

        if (chunked_state == VARION_HTTP1_CHUNKED_INVALID) {
            smart_str_free(&buffer);
            return FAILURE;
        }
        if (chunked_state != VARION_HTTP1_CHUNKED_COMPLETE) {
            *error_message = zend_string_init("Incomplete chunked response body", sizeof("Incomplete chunked response body") - 1, 0);
            smart_str_free(&buffer);
            return FAILURE;
        }
        expected_total_len = header_len + 4 + chunked_consumed;
    }

    smart_str_0(&buffer);
    if ((has_content_length || is_chunked) && ZSTR_LEN(buffer.s) > expected_total_len) {
        zend_string *truncated = zend_string_init(ZSTR_VAL(buffer.s), expected_total_len, 0);
        zend_string_release(buffer.s);
        buffer.s = truncated;
    }

    *payload = buffer.s;
    return SUCCESS;
}

PHP_METHOD(Varion_Http1_Client, __construct)
{
    varion_http1_client_object *obj = Z_VARION_HTTP1_CLIENT_OBJ_P(ZEND_THIS);
    double timeout_seconds = 5.0;

    ZEND_PARSE_PARAMETERS_START(0, 1)
        Z_PARAM_OPTIONAL
        Z_PARAM_DOUBLE(timeout_seconds)
    ZEND_PARSE_PARAMETERS_END();

    if (timeout_seconds < 0) {
        zend_argument_value_error(1, "must be greater than or equal to 0");
        RETURN_THROWS();
    }

    obj->timeout_seconds = timeout_seconds;
}

PHP_METHOD(Varion_Http1_Client, getTimeout)
{
    varion_http1_client_object *obj = Z_VARION_HTTP1_CLIENT_OBJ_P(ZEND_THIS);
    ZEND_PARSE_PARAMETERS_NONE();

    RETURN_DOUBLE(obj->timeout_seconds);
}

PHP_METHOD(Varion_Http1_Client, setTimeout)
{
    varion_http1_client_object *obj = Z_VARION_HTTP1_CLIENT_OBJ_P(ZEND_THIS);
    double timeout_seconds = 0.0;

    ZEND_PARSE_PARAMETERS_START(1, 1)
        Z_PARAM_DOUBLE(timeout_seconds)
    ZEND_PARSE_PARAMETERS_END();

    if (timeout_seconds < 0) {
        zend_argument_value_error(1, "must be greater than or equal to 0");
        RETURN_THROWS();
    }

    obj->timeout_seconds = timeout_seconds;
}

PHP_METHOD(Varion_Http1_Client, setKeepAlive)
{
    varion_http1_client_object *obj = Z_VARION_HTTP1_CLIENT_OBJ_P(ZEND_THIS);
    zend_bool enabled = 0;

    ZEND_PARSE_PARAMETERS_START(1, 1)
        Z_PARAM_BOOL(enabled)
    ZEND_PARSE_PARAMETERS_END();

    obj->keep_alive = enabled ? 1 : 0;
    if (!obj->keep_alive) {
        varion_http1_client_close_persistent_stream(obj);
    }
}

PHP_METHOD(Varion_Http1_Client, isKeepAlive)
{
    varion_http1_client_object *obj = Z_VARION_HTTP1_CLIENT_OBJ_P(ZEND_THIS);
    ZEND_PARSE_PARAMETERS_NONE();

    RETURN_BOOL(obj->keep_alive);
}

PHP_METHOD(Varion_Http1_Client, close)
{
    varion_http1_client_object *obj = Z_VARION_HTTP1_CLIENT_OBJ_P(ZEND_THIS);
    ZEND_PARSE_PARAMETERS_NONE();

    varion_http1_client_close_persistent_stream(obj);
}

PHP_METHOD(Varion_Http1_Client, request)
{
    varion_http1_client_object *obj = Z_VARION_HTTP1_CLIENT_OBJ_P(ZEND_THIS);
    zend_string *method = NULL;
    zend_string *url = NULL;
    zval *headers = NULL;
    zend_string *body = NULL;
    php_url *parsed_url = NULL;
    bool has_port = false;
    unsigned short port = 80;
    zend_string *endpoint = NULL;
    zend_string *target = NULL;
    zend_string *host_header_value = NULL;
    struct timeval tv;
    php_stream *stream = NULL;
    zend_bool using_persistent_stream = 0;
    smart_str request_payload = {0};
    zend_bool has_host = 0;
    zend_bool has_content_length = 0;
    zend_bool has_transfer_encoding_chunked = 0;
    zend_bool has_connection = 0;
    zend_bool request_connection_close = 0;
    zend_bool response_connection_close = 0;
    zend_string *raw_response = NULL;
    zend_string *error_message = NULL;
    varion_http1_parsed_response parsed_response;
    varion_http1_response_object *response_obj = NULL;
    zend_bool ok = 0;
    zval *header_value = NULL;
    zend_string *header_key = NULL;

    parsed_response.status_code = 0;
    parsed_response.reason_phrase = NULL;
    parsed_response.version = NULL;
    parsed_response.body = NULL;
    ZVAL_UNDEF(&parsed_response.headers);

    ZEND_PARSE_PARAMETERS_START(2, 4)
        Z_PARAM_STR(method)
        Z_PARAM_STR(url)
        Z_PARAM_OPTIONAL
        Z_PARAM_ARRAY_OR_NULL(headers)
        Z_PARAM_STR_OR_NULL(body)
    ZEND_PARSE_PARAMETERS_END();

    if (body == NULL) {
        body = ZSTR_EMPTY_ALLOC();
    }

    if (varion_http1_client_make_timeval(obj->timeout_seconds, &tv, 0) != SUCCESS) {
        RETURN_THROWS();
    }

    parsed_url = php_url_parse_ex2(ZSTR_VAL(url), ZSTR_LEN(url), &has_port);
    if (parsed_url == NULL || parsed_url->scheme == NULL || parsed_url->host == NULL) {
        if (parsed_url != NULL) {
            php_url_free(parsed_url);
        }
        zend_throw_exception(varion_http1_parse_exception_ce, "Invalid URL: expected absolute HTTP URL", 0);
        RETURN_THROWS();
    }

    if (!zend_string_equals_literal_ci(parsed_url->scheme, "http")) {
        php_url_free(parsed_url);
        zend_throw_exception(varion_http1_parse_exception_ce, "Only http:// URLs are supported", 0);
        RETURN_THROWS();
    }

    if (has_port) {
        port = parsed_url->port;
    }

    endpoint = strpprintf(0, "tcp://%s:%u", ZSTR_VAL(parsed_url->host), port);
    if (endpoint == NULL) {
        php_url_free(parsed_url);
        zend_throw_exception(varion_http1_io_exception_ce, "Failed to allocate endpoint URI", 0);
        RETURN_THROWS();
    }

    if (parsed_url->path != NULL && ZSTR_LEN(parsed_url->path) > 0) {
        if (parsed_url->query != NULL && ZSTR_LEN(parsed_url->query) > 0) {
            target = strpprintf(0, "%s?%s", ZSTR_VAL(parsed_url->path), ZSTR_VAL(parsed_url->query));
        } else {
            target = zend_string_copy(parsed_url->path);
        }
    } else if (parsed_url->query != NULL && ZSTR_LEN(parsed_url->query) > 0) {
        target = strpprintf(0, "/?%s", ZSTR_VAL(parsed_url->query));
    } else {
        target = zend_string_init("/", 1, 0);
    }

    if (target == NULL) {
        zend_string_release(endpoint);
        php_url_free(parsed_url);
        zend_throw_exception(varion_http1_io_exception_ce, "Failed to allocate request target", 0);
        RETURN_THROWS();
    }

    if (has_port && port != 80) {
        host_header_value = strpprintf(0, "%s:%u", ZSTR_VAL(parsed_url->host), port);
    } else {
        host_header_value = zend_string_copy(parsed_url->host);
    }
    php_url_free(parsed_url);
    parsed_url = NULL;

    if (obj->keep_alive &&
        obj->persistent_stream != NULL &&
        obj->persistent_endpoint != NULL &&
        zend_string_equals(obj->persistent_endpoint, endpoint)) {
        stream = obj->persistent_stream;
        using_persistent_stream = 1;
    } else if (obj->keep_alive) {
        varion_http1_client_close_persistent_stream(obj);
        stream = php_stream_open_wrapper_ex(ZSTR_VAL(endpoint), "r+", 0, NULL, NULL);
        if (stream == NULL) {
            zend_throw_exception_ex(varion_http1_io_exception_ce, 0, "Failed to connect to %s", ZSTR_VAL(url));
            goto cleanup;
        }
        obj->persistent_stream = stream;
        obj->persistent_endpoint = zend_string_copy(endpoint);
        using_persistent_stream = 1;
    } else {
        stream = php_stream_open_wrapper_ex(ZSTR_VAL(endpoint), "r+", 0, NULL, NULL);
        if (stream == NULL) {
            zend_throw_exception_ex(varion_http1_io_exception_ce, 0, "Failed to connect to %s", ZSTR_VAL(url));
            goto cleanup;
        }
    }

    if (php_stream_set_option(stream, PHP_STREAM_OPTION_BLOCKING, 1, NULL) != PHP_STREAM_OPTION_RETURN_OK ||
        php_stream_set_option(stream, PHP_STREAM_OPTION_READ_TIMEOUT, 0, &tv) != PHP_STREAM_OPTION_RETURN_OK) {
        zend_throw_exception(varion_http1_io_exception_ce, "Failed to configure client stream", 0);
        goto cleanup;
    }

    if (headers != NULL) {
        ZEND_HASH_FOREACH_STR_KEY_VAL(Z_ARRVAL_P(headers), header_key, header_value) {
            zend_string *header_value_str = NULL;
            if (header_key == NULL) {
                continue;
            }
            if (zend_string_equals_literal_ci(header_key, "Host")) {
                has_host = 1;
            } else if (zend_string_equals_literal_ci(header_key, "Content-Length")) {
                has_content_length = 1;
            } else if (zend_string_equals_literal_ci(header_key, "Connection")) {
                has_connection = 1;
                header_value_str = zval_get_string(header_value);
                if (varion_http1_client_value_has_token(
                        ZSTR_VAL(header_value_str),
                        ZSTR_LEN(header_value_str),
                        "close",
                        sizeof("close") - 1
                    )) {
                    request_connection_close = 1;
                }
                zend_string_release(header_value_str);
            } else if (zend_string_equals_literal_ci(header_key, "Transfer-Encoding")) {
                header_value_str = zval_get_string(header_value);
                if (varion_http1_client_value_has_chunked_token(ZSTR_VAL(header_value_str), ZSTR_LEN(header_value_str))) {
                    has_transfer_encoding_chunked = 1;
                }
                zend_string_release(header_value_str);
            }
        } ZEND_HASH_FOREACH_END();
    }

    smart_str_append(&request_payload, method);
    smart_str_appends(&request_payload, " ");
    smart_str_append(&request_payload, target);
    smart_str_appends(&request_payload, " HTTP/1.1\r\n");

    if (!has_host) {
        smart_str_appends(&request_payload, "Host: ");
        smart_str_append(&request_payload, host_header_value);
        smart_str_appends(&request_payload, "\r\n");
    }

    if (headers != NULL) {
        ZEND_HASH_FOREACH_STR_KEY_VAL(Z_ARRVAL_P(headers), header_key, header_value) {
            zend_string *header_value_str = NULL;
            if (header_key == NULL) {
                continue;
            }
            header_value_str = zval_get_string(header_value);
            smart_str_append(&request_payload, header_key);
            smart_str_appends(&request_payload, ": ");
            smart_str_append(&request_payload, header_value_str);
            smart_str_appends(&request_payload, "\r\n");
            zend_string_release(header_value_str);
        } ZEND_HASH_FOREACH_END();
    }

    if (!has_connection) {
        if (obj->keep_alive) {
            smart_str_appends(&request_payload, "Connection: keep-alive\r\n");
        } else {
            smart_str_appends(&request_payload, "Connection: close\r\n");
            request_connection_close = 1;
        }
    }
    if (!has_content_length && !has_transfer_encoding_chunked) {
        smart_str_appends(&request_payload, "Content-Length: ");
        smart_str_append_long(&request_payload, (zend_long) ZSTR_LEN(body));
        smart_str_appends(&request_payload, "\r\n");
    }

    smart_str_appends(&request_payload, "\r\n");
    if (has_transfer_encoding_chunked) {
        if (ZSTR_LEN(body) > 0) {
            smart_str_append_printf(&request_payload, "%zx", ZSTR_LEN(body));
            smart_str_appends(&request_payload, "\r\n");
            smart_str_append(&request_payload, body);
            smart_str_appends(&request_payload, "\r\n");
        }
        smart_str_appends(&request_payload, "0\r\n\r\n");
    } else if (ZSTR_LEN(body) > 0) {
        smart_str_append(&request_payload, body);
    }
    smart_str_0(&request_payload);

    if (request_payload.s == NULL) {
        zend_throw_exception(varion_http1_io_exception_ce, "Failed to allocate request payload", 0);
        goto cleanup;
    }

    if (varion_http1_client_write_all(stream, request_payload.s) != SUCCESS) {
        zend_throw_exception(varion_http1_io_exception_ce, "Failed to write request payload", 0);
        goto cleanup;
    }

    if (varion_http1_client_read_response_payload(stream, &raw_response, &error_message) != SUCCESS) {
        zend_throw_exception(varion_http1_io_exception_ce, ZSTR_VAL(error_message), 0);
        goto cleanup;
    }

    if (varion_http1_parse_response(raw_response, &parsed_response, &error_message) != SUCCESS) {
        zend_throw_exception(varion_http1_parse_exception_ce, ZSTR_VAL(error_message), 0);
        goto cleanup;
    }

    {
        zval *response_header_value = NULL;
        zend_string *response_header_key = NULL;
        ZEND_HASH_FOREACH_STR_KEY_VAL(Z_ARRVAL(parsed_response.headers), response_header_key, response_header_value) {
            zend_string *response_header_str = NULL;
            if (response_header_key == NULL) {
                continue;
            }
            if (!zend_string_equals_literal_ci(response_header_key, "Connection")) {
                continue;
            }
            response_header_str = zval_get_string(response_header_value);
            if (varion_http1_client_value_has_token(
                    ZSTR_VAL(response_header_str),
                    ZSTR_LEN(response_header_str),
                    "close",
                    sizeof("close") - 1
                )) {
                response_connection_close = 1;
            }
            zend_string_release(response_header_str);
        } ZEND_HASH_FOREACH_END();
    }

    object_init_ex(return_value, varion_http1_response_ce);
    response_obj = Z_VARION_HTTP1_RESPONSE_OBJ_P(return_value);

    response_obj->status_code = parsed_response.status_code;

    zend_string_release(response_obj->reason_phrase);
    response_obj->reason_phrase = parsed_response.reason_phrase;
    parsed_response.reason_phrase = NULL;

    zend_string_release(response_obj->version);
    response_obj->version = parsed_response.version;
    parsed_response.version = NULL;

    zval_ptr_dtor(&response_obj->headers);
    ZVAL_COPY_VALUE(&response_obj->headers, &parsed_response.headers);
    ZVAL_UNDEF(&parsed_response.headers);

    zend_string_release(response_obj->body);
    response_obj->body = parsed_response.body;
    parsed_response.body = NULL;

    ok = 1;

cleanup:
    if (stream != NULL) {
        if (using_persistent_stream) {
            if (!ok || request_connection_close || response_connection_close || !obj->keep_alive) {
                varion_http1_client_close_persistent_stream(obj);
            }
        } else {
            php_stream_close(stream);
        }
    }
    if (target != NULL) {
        zend_string_release(target);
    }
    if (host_header_value != NULL) {
        zend_string_release(host_header_value);
    }
    if (endpoint != NULL) {
        zend_string_release(endpoint);
    }
    if (parsed_url != NULL) {
        php_url_free(parsed_url);
    }
    if (request_payload.s != NULL) {
        smart_str_free(&request_payload);
    }
    if (raw_response != NULL) {
        zend_string_release(raw_response);
    }
    if (error_message != NULL) {
        zend_string_release(error_message);
    }
    varion_http1_parsed_response_destroy(&parsed_response);

    if (!ok) {
        RETURN_THROWS();
    }
}

static const zend_function_entry varion_http1_client_methods[] = {
    PHP_ME(Varion_Http1_Client, __construct, arginfo_varion_http1_client___construct, ZEND_ACC_PUBLIC)
    PHP_ME(Varion_Http1_Client, getTimeout, arginfo_varion_http1_client_get_timeout, ZEND_ACC_PUBLIC)
    PHP_ME(Varion_Http1_Client, setTimeout, arginfo_varion_http1_client_set_timeout, ZEND_ACC_PUBLIC)
    PHP_ME(Varion_Http1_Client, setKeepAlive, arginfo_varion_http1_client_set_keep_alive, ZEND_ACC_PUBLIC)
    PHP_ME(Varion_Http1_Client, isKeepAlive, arginfo_varion_http1_client_is_keep_alive, ZEND_ACC_PUBLIC)
    PHP_ME(Varion_Http1_Client, close, arginfo_varion_http1_client_close, ZEND_ACC_PUBLIC)
    PHP_ME(Varion_Http1_Client, request, arginfo_varion_http1_client_request, ZEND_ACC_PUBLIC)
    PHP_FE_END
};

static void varion_http1_client_free_obj(zend_object *object)
{
    varion_http1_client_object *obj = varion_http1_client_from_obj(object);

    varion_http1_client_close_persistent_stream(obj);
    obj->timeout_seconds = 0.0;
    obj->keep_alive = 0;
    zend_object_std_dtor(&obj->std);
}

static zend_object *varion_http1_client_create_object(zend_class_entry *ce)
{
    varion_http1_client_object *obj = zend_object_alloc(sizeof(varion_http1_client_object), ce);

    zend_object_std_init(&obj->std, ce);
    object_properties_init(&obj->std, ce);

    obj->timeout_seconds = 5.0;
    obj->keep_alive = 0;
    obj->persistent_stream = NULL;
    obj->persistent_endpoint = NULL;
    obj->std.handlers = &varion_http1_client_object_handlers;

    return &obj->std;
}

int varion_http1_register_client_class(INIT_FUNC_ARGS)
{
    zend_class_entry ce;

    INIT_NS_CLASS_ENTRY(ce, "Varion\\Http1", "Client", varion_http1_client_methods);
    varion_http1_client_ce = zend_register_internal_class(&ce);
    varion_http1_client_ce->create_object = varion_http1_client_create_object;

    memcpy(&varion_http1_client_object_handlers, &std_object_handlers, sizeof(zend_object_handlers));
    varion_http1_client_object_handlers.offset = XtOffsetOf(varion_http1_client_object, std);
    varion_http1_client_object_handlers.free_obj = varion_http1_client_free_obj;
    varion_http1_client_object_handlers.clone_obj = NULL;

    return SUCCESS;
}
