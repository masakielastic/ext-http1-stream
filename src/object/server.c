#ifdef HAVE_CONFIG_H
# include "config.h"
#endif

#include "php.h"
#include "Zend/zend_exceptions.h"
#include "Zend/zend_smart_str.h"
#include "src/exception.h"
#include "src/http/parser.h"
#include "src/http/serializer.h"
#include "src/object/connection.h"
#include "src/object/request.h"
#include "src/object/response.h"
#include "src/object/server.h"

#include <string.h>
#include <strings.h>
#include <sys/time.h>

#define VARION_HTTP1_SERVER_READ_CHUNK 4096
#define VARION_HTTP1_SERVER_MAX_REQUEST_SIZE (1024 * 1024)

zend_class_entry *varion_http1_server_ce = NULL;
static zend_object_handlers varion_http1_server_object_handlers;

ZEND_BEGIN_ARG_INFO_EX(arginfo_varion_http1_server___construct, 0, 0, 0)
    ZEND_ARG_TYPE_INFO(0, address, IS_STRING, 1)
    ZEND_ARG_TYPE_INFO(0, port, IS_LONG, 1)
    ZEND_ARG_TYPE_INFO(0, backlog, IS_LONG, 1)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_INFO_EX(arginfo_varion_http1_server_listen, 0, 0, 0)
    ZEND_ARG_TYPE_INFO(0, address, IS_STRING, 1)
    ZEND_ARG_TYPE_INFO(0, port, IS_LONG, 1)
    ZEND_ARG_TYPE_INFO(0, backlog, IS_LONG, 1)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_OBJ_INFO_EX(arginfo_varion_http1_server_accept, 0, 0, Varion\\Http1\\Connection, 1)
    ZEND_ARG_TYPE_INFO(0, timeoutSeconds, IS_DOUBLE, 1)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_varion_http1_server_handle_once, 0, 1, _IS_BOOL, 0)
    ZEND_ARG_CALLABLE_INFO(0, handler, 0)
    ZEND_ARG_TYPE_INFO(0, timeoutSeconds, IS_DOUBLE, 1)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_varion_http1_server_close, 0, 0, IS_VOID, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_varion_http1_server_is_listening, 0, 0, _IS_BOOL, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_varion_http1_server_get_address, 0, 0, IS_STRING, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_varion_http1_server_get_port, 0, 0, IS_LONG, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_varion_http1_server_get_backlog, 0, 0, IS_LONG, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_varion_http1_server_get_listen_address, 0, 0, IS_STRING, 1)
ZEND_END_ARG_INFO()

static void varion_http1_server_close_listener(varion_http1_server_object *obj)
{
    if (obj->listener != NULL) {
        php_stream_close(obj->listener);
        obj->listener = NULL;
    }
    obj->is_listening = 0;
}

static void varion_http1_server_throw_io_error(zend_string *error_text, const char *fallback)
{
    if (error_text != NULL) {
        zend_throw_exception(varion_http1_io_exception_ce, ZSTR_VAL(error_text), 0);
        zend_string_release(error_text);
        return;
    }

    zend_throw_exception(varion_http1_io_exception_ce, fallback, 0);
}

static zend_string *varion_http1_server_build_endpoint(zend_string *address, zend_long port)
{
    if (strstr(ZSTR_VAL(address), "://") != NULL) {
        return zend_string_copy(address);
    }

    return strpprintf(0, "tcp://%s:%ld", ZSTR_VAL(address), port);
}

static int varion_http1_server_make_timeval(double timeout_seconds, struct timeval *tv, int arg_no)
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

static int varion_http1_server_assert_listening(varion_http1_server_object *obj)
{
    if (obj->listener == NULL || obj->is_listening == 0) {
        zend_throw_exception(varion_http1_io_exception_ce, "Server is not listening", 0);
        return FAILURE;
    }

    return SUCCESS;
}

static const char *varion_http1_server_find_header_terminator(const char *buf, size_t len)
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

static void varion_http1_server_trim_lws(const char **start, size_t *len)
{
    while (*len > 0 && ((*start)[0] == ' ' || (*start)[0] == '\t')) {
        (*start)++;
        (*len)--;
    }
    while (*len > 0 && ((*start)[*len - 1] == ' ' || (*start)[*len - 1] == '\t')) {
        (*len)--;
    }
}

static zend_bool varion_http1_server_value_has_chunked_token(const char *value, size_t len)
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
        varion_http1_server_trim_lws(&token_start, &token_len);
        if (token_len == sizeof("chunked") - 1 && strncasecmp(token_start, "chunked", sizeof("chunked") - 1) == 0) {
            return 1;
        }

        cursor = (token_end < end) ? token_end + 1 : end;
    }

    return 0;
}

static int varion_http1_server_parse_content_length(
    const char *head_start,
    size_t head_len,
    zend_bool *has_content_length,
    size_t *content_length,
    zend_bool *is_chunked,
    zend_string **error_text
)
{
    const char *cursor = head_start;
    const char *head_end = head_start + head_len;
    const char *request_line_end = NULL;

    *has_content_length = 0;
    *content_length = 0;
    *is_chunked = 0;

    {
        const char *scan = cursor;
        while (scan + 1 < head_end) {
            if (scan[0] == '\r' && scan[1] == '\n') {
                request_line_end = scan;
                break;
            }
            scan++;
        }
    }

    if (request_line_end == NULL || request_line_end >= head_end) {
        *error_text = zend_string_init("Malformed request line", sizeof("Malformed request line") - 1, 0);
        return FAILURE;
    }

    cursor = request_line_end + 2;
    while (cursor < head_end) {
        const char *line_end = NULL;
        const char *colon = NULL;
        const char *name = NULL;
        const char *value = NULL;
        size_t name_len = 0;
        size_t value_len = 0;
        size_t i;
        size_t parsed_len = 0;

        {
            const char *scan = cursor;
            while (scan + 1 < head_end) {
                if (scan[0] == '\r' && scan[1] == '\n') {
                    line_end = scan;
                    break;
                }
                scan++;
            }
        }

        if (line_end == NULL || line_end > head_end) {
            *error_text = zend_string_init("Malformed header line", sizeof("Malformed header line") - 1, 0);
            return FAILURE;
        }

        if (line_end == cursor) {
            break;
        }

        colon = memchr(cursor, ':', (size_t) (line_end - cursor));
        if (colon == NULL) {
            *error_text = zend_string_init("Malformed header line", sizeof("Malformed header line") - 1, 0);
            return FAILURE;
        }

        name = cursor;
        name_len = (size_t) (colon - cursor);
        value = colon + 1;
        value_len = (size_t) (line_end - value);
        varion_http1_server_trim_lws(&name, &name_len);
        varion_http1_server_trim_lws(&value, &value_len);

        if (name_len == sizeof("Content-Length") - 1 &&
            strncasecmp(name, "Content-Length", sizeof("Content-Length") - 1) == 0) {
            if (value_len == 0) {
                *error_text = zend_string_init("Invalid Content-Length", sizeof("Invalid Content-Length") - 1, 0);
                return FAILURE;
            }

            for (i = 0; i < value_len; i++) {
                char ch = value[i];
                if (ch < '0' || ch > '9') {
                    *error_text = zend_string_init("Invalid Content-Length", sizeof("Invalid Content-Length") - 1, 0);
                    return FAILURE;
                }
                if (parsed_len > (SIZE_MAX / 10)) {
                    *error_text = zend_string_init("Content-Length is too large", sizeof("Content-Length is too large") - 1, 0);
                    return FAILURE;
                }
                parsed_len = (parsed_len * 10) + (size_t) (ch - '0');
            }

            *has_content_length = 1;
            *content_length = parsed_len;
        } else if (name_len == sizeof("Transfer-Encoding") - 1 &&
                   strncasecmp(name, "Transfer-Encoding", sizeof("Transfer-Encoding") - 1) == 0 &&
                   varion_http1_server_value_has_chunked_token(value, value_len)) {
            *is_chunked = 1;
        }

        cursor = line_end + 2;
    }

    return SUCCESS;
}

static int varion_http1_server_read_request_payload(php_stream *client, zend_string **raw_payload, zend_string **error_text)
{
    smart_str buffer = {0};
    const char *head_end = NULL;
    size_t header_len = 0;
    size_t target_len = 0;
    zend_bool has_content_length = 0;
    zend_bool is_chunked = 0;
    size_t content_length = 0;
    size_t chunked_consumed = 0;

    while (1) {
        char chunk[VARION_HTTP1_SERVER_READ_CHUNK];
        ssize_t bytes_read = php_stream_read(client, chunk, sizeof(chunk));

        if (bytes_read < 0) {
            *error_text = zend_string_init("Failed to read request bytes", sizeof("Failed to read request bytes") - 1, 0);
            smart_str_free(&buffer);
            return FAILURE;
        }

        if (bytes_read == 0) {
            break;
        }

        smart_str_appendl(&buffer, chunk, (size_t) bytes_read);

        if (buffer.s != NULL && ZSTR_LEN(buffer.s) > VARION_HTTP1_SERVER_MAX_REQUEST_SIZE) {
            *error_text = zend_string_init("Request exceeds maximum allowed size", sizeof("Request exceeds maximum allowed size") - 1, 0);
            smart_str_free(&buffer);
            return FAILURE;
        }

        if (buffer.s == NULL) {
            continue;
        }

        head_end = varion_http1_server_find_header_terminator(ZSTR_VAL(buffer.s), ZSTR_LEN(buffer.s));
        if (head_end == NULL) {
            continue;
        }

        header_len = (size_t) (head_end - ZSTR_VAL(buffer.s));
        if (varion_http1_server_parse_content_length(
                ZSTR_VAL(buffer.s),
                header_len,
                &has_content_length,
                &content_length,
                &is_chunked,
                error_text
            ) != SUCCESS) {
            smart_str_free(&buffer);
            return FAILURE;
        }

        target_len = header_len + 4 + (has_content_length ? content_length : 0);
        if (has_content_length && ZSTR_LEN(buffer.s) >= target_len) {
            break;
        }
        if (is_chunked) {
            const char *body = ZSTR_VAL(buffer.s) + header_len + 4;
            size_t body_len = ZSTR_LEN(buffer.s) - (header_len + 4);
            varion_http1_chunked_state chunked_state = varion_http1_chunked_body_inspect(
                body,
                body_len,
                &chunked_consumed,
                error_text
            );

            if (chunked_state == VARION_HTTP1_CHUNKED_INVALID) {
                smart_str_free(&buffer);
                return FAILURE;
            }
            if (chunked_state == VARION_HTTP1_CHUNKED_COMPLETE) {
                target_len = header_len + 4 + chunked_consumed;
                if (ZSTR_LEN(buffer.s) >= target_len) {
                    break;
                }
            }
        }
        if (!has_content_length && !is_chunked) {
            break;
        }
    }

    if (buffer.s == NULL) {
        *error_text = zend_string_init("Empty request payload", sizeof("Empty request payload") - 1, 0);
        return FAILURE;
    }

    head_end = varion_http1_server_find_header_terminator(ZSTR_VAL(buffer.s), ZSTR_LEN(buffer.s));
    if (head_end == NULL) {
        *error_text = zend_string_init("Malformed request: missing header/body separator", sizeof("Malformed request: missing header/body separator") - 1, 0);
        smart_str_free(&buffer);
        return FAILURE;
    }

    header_len = (size_t) (head_end - ZSTR_VAL(buffer.s));
    if (varion_http1_server_parse_content_length(
            ZSTR_VAL(buffer.s),
            header_len,
            &has_content_length,
            &content_length,
            &is_chunked,
            error_text
        ) != SUCCESS) {
        smart_str_free(&buffer);
        return FAILURE;
    }

    target_len = header_len + 4 + (has_content_length ? content_length : 0);
    if (has_content_length && ZSTR_LEN(buffer.s) < target_len) {
        *error_text = zend_string_init("Incomplete request payload", sizeof("Incomplete request payload") - 1, 0);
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
            error_text
        );

        if (chunked_state == VARION_HTTP1_CHUNKED_INVALID) {
            smart_str_free(&buffer);
            return FAILURE;
        }
        if (chunked_state != VARION_HTTP1_CHUNKED_COMPLETE) {
            *error_text = zend_string_init("Incomplete chunked request body", sizeof("Incomplete chunked request body") - 1, 0);
            smart_str_free(&buffer);
            return FAILURE;
        }
        target_len = header_len + 4 + chunked_consumed;
    }
    if (!has_content_length && !is_chunked) {
        target_len = header_len + 4;
    }

    smart_str_0(&buffer);
    if ((has_content_length || is_chunked) && ZSTR_LEN(buffer.s) > target_len) {
        zend_string *truncated = zend_string_init(ZSTR_VAL(buffer.s), target_len, 0);
        zend_string_release(buffer.s);
        buffer.s = truncated;
    }

    *raw_payload = buffer.s;
    return SUCCESS;
}

static int varion_http1_server_accept_stream(
    varion_http1_server_object *obj,
    double timeout_seconds,
    php_stream **client_stream,
    zend_bool *timed_out
)
{
    struct timeval tv;
    zend_string *error_text = NULL;
    int result;

    *client_stream = NULL;
    *timed_out = 0;

    if (varion_http1_server_make_timeval(timeout_seconds, &tv, 1) != SUCCESS) {
        return FAILURE;
    }

    result = php_stream_xport_accept(obj->listener, client_stream, NULL, NULL, NULL, &tv, &error_text);
    if (result == 0 && *client_stream != NULL) {
        return SUCCESS;
    }

    if (error_text != NULL && strstr(ZSTR_VAL(error_text), "timed out") != NULL) {
        *timed_out = 1;
        zend_string_release(error_text);
        return FAILURE;
    }

    varion_http1_server_throw_io_error(error_text, "Failed to accept incoming connection");
    return FAILURE;
}

static int varion_http1_server_write_all(php_stream *stream, zend_string *payload)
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

PHP_METHOD(Varion_Http1_Server, __construct)
{
    varion_http1_server_object *obj = Z_VARION_HTTP1_SERVER_OBJ_P(ZEND_THIS);
    zend_string *address = NULL;
    zend_long port = 8080;
    zend_long backlog = 128;

    ZEND_PARSE_PARAMETERS_START(0, 3)
        Z_PARAM_OPTIONAL
        Z_PARAM_STR_OR_NULL(address)
        Z_PARAM_LONG(port)
        Z_PARAM_LONG(backlog)
    ZEND_PARSE_PARAMETERS_END();

    if (address != NULL) {
        zend_string_release(obj->address);
        obj->address = zend_string_copy(address);
    }
    obj->port = port;
    obj->backlog = backlog;
}

PHP_METHOD(Varion_Http1_Server, listen)
{
    varion_http1_server_object *obj = Z_VARION_HTTP1_SERVER_OBJ_P(ZEND_THIS);
    zend_string *address = NULL;
    zend_long port = obj->port;
    zend_long backlog = obj->backlog;
    zend_string *endpoint = NULL;
    zend_string *error_text = NULL;
    int error_code = 0;
    php_stream *listener = NULL;

    ZEND_PARSE_PARAMETERS_START(0, 3)
        Z_PARAM_OPTIONAL
        Z_PARAM_STR_OR_NULL(address)
        Z_PARAM_LONG(port)
        Z_PARAM_LONG(backlog)
    ZEND_PARSE_PARAMETERS_END();

    if (port < 0 || port > 65535) {
        zend_argument_value_error(2, "must be between 0 and 65535");
        RETURN_THROWS();
    }
    if (backlog <= 0) {
        zend_argument_value_error(3, "must be greater than 0");
        RETURN_THROWS();
    }

    if (address != NULL) {
        zend_string_release(obj->address);
        obj->address = zend_string_copy(address);
    }
    obj->port = port;
    obj->backlog = backlog;

    endpoint = varion_http1_server_build_endpoint(obj->address, obj->port);
    if (endpoint == NULL) {
        zend_throw_exception(varion_http1_io_exception_ce, "Failed to allocate endpoint URI", 0);
        RETURN_THROWS();
    }

    varion_http1_server_close_listener(obj);

    listener = php_stream_xport_create(
        ZSTR_VAL(endpoint),
        ZSTR_LEN(endpoint),
        0,
        STREAM_XPORT_SERVER | STREAM_XPORT_BIND,
        NULL,
        NULL,
        NULL,
        &error_text,
        &error_code
    );
    zend_string_release(endpoint);

    if (listener == NULL) {
        varion_http1_server_throw_io_error(error_text, "Failed to create listening stream");
        RETURN_THROWS();
    }

    if (php_stream_xport_listen(listener, (int) obj->backlog, &error_text) != 0) {
        php_stream_close(listener);
        varion_http1_server_throw_io_error(error_text, "Failed to listen on stream");
        RETURN_THROWS();
    }

    obj->listener = listener;
    obj->is_listening = 1;
}

PHP_METHOD(Varion_Http1_Server, accept)
{
    varion_http1_server_object *obj = Z_VARION_HTTP1_SERVER_OBJ_P(ZEND_THIS);
    double timeout_seconds = 5.0;
    php_stream *client_stream = NULL;
    zend_bool timed_out = 0;
    struct timeval tv;
    varion_http1_connection_object *connection = NULL;

    ZEND_PARSE_PARAMETERS_START(0, 1)
        Z_PARAM_OPTIONAL
        Z_PARAM_DOUBLE(timeout_seconds)
    ZEND_PARSE_PARAMETERS_END();

    if (varion_http1_server_assert_listening(obj) != SUCCESS) {
        RETURN_THROWS();
    }

    if (varion_http1_server_accept_stream(obj, timeout_seconds, &client_stream, &timed_out) != SUCCESS) {
        if (timed_out) {
            RETURN_NULL();
        }
        RETURN_THROWS();
    }

    object_init_ex(return_value, varion_http1_connection_ce);
    connection = Z_VARION_HTTP1_CONNECTION_OBJ_P(return_value);
    connection->stream = client_stream;
    connection->is_open = 1;
    connection->blocking = 1;
    connection->timeout_seconds = timeout_seconds;

    if (varion_http1_server_make_timeval(timeout_seconds, &tv, 1) != SUCCESS) {
        zval_ptr_dtor(return_value);
        RETURN_THROWS();
    }

    if (php_stream_set_option(client_stream, PHP_STREAM_OPTION_BLOCKING, 1, NULL) != PHP_STREAM_OPTION_RETURN_OK ||
        php_stream_set_option(client_stream, PHP_STREAM_OPTION_READ_TIMEOUT, 0, &tv) != PHP_STREAM_OPTION_RETURN_OK) {
        zval_ptr_dtor(return_value);
        zend_throw_exception(varion_http1_io_exception_ce, "Failed to configure accepted client stream", 0);
        RETURN_THROWS();
    }
}

PHP_METHOD(Varion_Http1_Server, handleOnce)
{
    varion_http1_server_object *obj = Z_VARION_HTTP1_SERVER_OBJ_P(ZEND_THIS);
    zend_fcall_info fci;
    zend_fcall_info_cache fcc;
    double timeout_seconds = 5.0;
    php_stream *client_stream = NULL;
    zend_bool timed_out = 0;
    zend_string *raw_payload = NULL;
    zend_string *error_text = NULL;
    varion_http1_parsed_request parsed;
    zval request_zv;
    zval handler_result;
    varion_http1_request_object *request_obj = NULL;
    varion_http1_response_object *response_obj = NULL;
    zend_string *serialized_response = NULL;

    ZVAL_UNDEF(&request_zv);
    ZVAL_UNDEF(&handler_result);

    ZEND_PARSE_PARAMETERS_START(1, 2)
        Z_PARAM_FUNC(fci, fcc)
        Z_PARAM_OPTIONAL
        Z_PARAM_DOUBLE(timeout_seconds)
    ZEND_PARSE_PARAMETERS_END();

    if (varion_http1_server_assert_listening(obj) != SUCCESS) {
        RETURN_THROWS();
    }

    if (varion_http1_server_accept_stream(obj, timeout_seconds, &client_stream, &timed_out) != SUCCESS) {
        if (timed_out) {
            RETURN_FALSE;
        }
        RETURN_THROWS();
    }

    if (varion_http1_server_read_request_payload(client_stream, &raw_payload, &error_text) != SUCCESS) {
        php_stream_close(client_stream);
        varion_http1_server_throw_io_error(error_text, "Failed to read request payload");
        RETURN_THROWS();
    }

    if (varion_http1_parse_request(raw_payload, &parsed, &error_text) != SUCCESS) {
        zend_string_release(raw_payload);
        php_stream_close(client_stream);
        if (error_text != NULL) {
            zend_throw_exception(varion_http1_parse_exception_ce, ZSTR_VAL(error_text), 0);
            zend_string_release(error_text);
        } else {
            zend_throw_exception(varion_http1_parse_exception_ce, "Failed to parse request payload", 0);
        }
        RETURN_THROWS();
    }
    zend_string_release(raw_payload);

    object_init_ex(&request_zv, varion_http1_request_ce);
    request_obj = Z_VARION_HTTP1_REQUEST_OBJ_P(&request_zv);

    zend_string_release(request_obj->method);
    request_obj->method = parsed.method;
    parsed.method = NULL;

    zend_string_release(request_obj->target);
    request_obj->target = parsed.target;
    parsed.target = NULL;

    zend_string_release(request_obj->version);
    request_obj->version = parsed.version;
    parsed.version = NULL;

    zval_ptr_dtor(&request_obj->headers);
    ZVAL_COPY_VALUE(&request_obj->headers, &parsed.headers);
    ZVAL_UNDEF(&parsed.headers);

    zend_string_release(request_obj->body);
    request_obj->body = parsed.body;
    parsed.body = NULL;

    varion_http1_parsed_request_destroy(&parsed);

    fci.retval = &handler_result;
    fci.params = &request_zv;
    fci.param_count = 1;

    if (zend_call_function(&fci, &fcc) != SUCCESS) {
        zval_ptr_dtor(&request_zv);
        php_stream_close(client_stream);
        zend_throw_exception(varion_http1_io_exception_ce, "Handler invocation failed", 0);
        RETURN_THROWS();
    }

    if (EG(exception)) {
        zval_ptr_dtor(&request_zv);
        if (!Z_ISUNDEF(handler_result)) {
            zval_ptr_dtor(&handler_result);
        }
        php_stream_close(client_stream);
        RETURN_THROWS();
    }

    if (Z_TYPE(handler_result) != IS_OBJECT || !instanceof_function(Z_OBJCE(handler_result), varion_http1_response_ce)) {
        zval_ptr_dtor(&request_zv);
        zval_ptr_dtor(&handler_result);
        php_stream_close(client_stream);
        zend_type_error(
            "Handler must return an instance of Varion\\Http1\\Response, %s returned",
            zend_zval_type_name(&handler_result)
        );
        RETURN_THROWS();
    }

    response_obj = Z_VARION_HTTP1_RESPONSE_OBJ_P(&handler_result);
    serialized_response = varion_http1_serialize_response(
        response_obj->version,
        response_obj->status_code,
        response_obj->reason_phrase,
        &response_obj->headers,
        response_obj->body
    );

    if (varion_http1_server_write_all(client_stream, serialized_response) != SUCCESS) {
        zend_string_release(serialized_response);
        zval_ptr_dtor(&request_zv);
        zval_ptr_dtor(&handler_result);
        php_stream_close(client_stream);
        zend_throw_exception(varion_http1_io_exception_ce, "Failed to write response to client stream", 0);
        RETURN_THROWS();
    }

    zend_string_release(serialized_response);
    zval_ptr_dtor(&request_zv);
    zval_ptr_dtor(&handler_result);
    php_stream_close(client_stream);

    RETURN_TRUE;
}

PHP_METHOD(Varion_Http1_Server, close)
{
    varion_http1_server_object *obj = Z_VARION_HTTP1_SERVER_OBJ_P(ZEND_THIS);
    ZEND_PARSE_PARAMETERS_NONE();

    varion_http1_server_close_listener(obj);
}

PHP_METHOD(Varion_Http1_Server, isListening)
{
    varion_http1_server_object *obj = Z_VARION_HTTP1_SERVER_OBJ_P(ZEND_THIS);
    ZEND_PARSE_PARAMETERS_NONE();

    RETURN_BOOL(obj->is_listening);
}

PHP_METHOD(Varion_Http1_Server, getAddress)
{
    varion_http1_server_object *obj = Z_VARION_HTTP1_SERVER_OBJ_P(ZEND_THIS);
    ZEND_PARSE_PARAMETERS_NONE();

    RETURN_STR_COPY(obj->address);
}

PHP_METHOD(Varion_Http1_Server, getPort)
{
    varion_http1_server_object *obj = Z_VARION_HTTP1_SERVER_OBJ_P(ZEND_THIS);
    ZEND_PARSE_PARAMETERS_NONE();

    RETURN_LONG(obj->port);
}

PHP_METHOD(Varion_Http1_Server, getBacklog)
{
    varion_http1_server_object *obj = Z_VARION_HTTP1_SERVER_OBJ_P(ZEND_THIS);
    ZEND_PARSE_PARAMETERS_NONE();

    RETURN_LONG(obj->backlog);
}

PHP_METHOD(Varion_Http1_Server, getListenAddress)
{
    varion_http1_server_object *obj = Z_VARION_HTTP1_SERVER_OBJ_P(ZEND_THIS);
    zend_string *text_address = NULL;

    ZEND_PARSE_PARAMETERS_NONE();

    if (obj->listener == NULL || obj->is_listening == 0) {
        RETURN_NULL();
    }

    if (php_stream_xport_get_name(obj->listener, 0, &text_address, NULL, NULL) != 0 || text_address == NULL) {
        zend_throw_exception(varion_http1_io_exception_ce, "Failed to fetch listening address", 0);
        RETURN_THROWS();
    }

    RETURN_STR(text_address);
}

static const zend_function_entry varion_http1_server_methods[] = {
    PHP_ME(Varion_Http1_Server, __construct, arginfo_varion_http1_server___construct, ZEND_ACC_PUBLIC)
    PHP_ME(Varion_Http1_Server, listen, arginfo_varion_http1_server_listen, ZEND_ACC_PUBLIC)
    PHP_ME(Varion_Http1_Server, accept, arginfo_varion_http1_server_accept, ZEND_ACC_PUBLIC)
    PHP_ME(Varion_Http1_Server, handleOnce, arginfo_varion_http1_server_handle_once, ZEND_ACC_PUBLIC)
    PHP_ME(Varion_Http1_Server, close, arginfo_varion_http1_server_close, ZEND_ACC_PUBLIC)
    PHP_ME(Varion_Http1_Server, isListening, arginfo_varion_http1_server_is_listening, ZEND_ACC_PUBLIC)
    PHP_ME(Varion_Http1_Server, getAddress, arginfo_varion_http1_server_get_address, ZEND_ACC_PUBLIC)
    PHP_ME(Varion_Http1_Server, getPort, arginfo_varion_http1_server_get_port, ZEND_ACC_PUBLIC)
    PHP_ME(Varion_Http1_Server, getBacklog, arginfo_varion_http1_server_get_backlog, ZEND_ACC_PUBLIC)
    PHP_ME(Varion_Http1_Server, getListenAddress, arginfo_varion_http1_server_get_listen_address, ZEND_ACC_PUBLIC)
    PHP_FE_END
};

static void varion_http1_server_free_obj(zend_object *object)
{
    varion_http1_server_object *obj = varion_http1_server_from_obj(object);

    varion_http1_server_close_listener(obj);

    if (obj->address != NULL) {
        zend_string_release(obj->address);
        obj->address = NULL;
    }
    obj->port = 0;
    obj->backlog = 0;

    zend_object_std_dtor(&obj->std);
}

static zend_object *varion_http1_server_create_object(zend_class_entry *ce)
{
    varion_http1_server_object *obj = zend_object_alloc(sizeof(varion_http1_server_object), ce);

    zend_object_std_init(&obj->std, ce);
    object_properties_init(&obj->std, ce);

    obj->address = zend_string_init("127.0.0.1", sizeof("127.0.0.1") - 1, 0);
    obj->port = 8080;
    obj->backlog = 128;
    obj->listener = NULL;
    obj->is_listening = 0;

    obj->std.handlers = &varion_http1_server_object_handlers;
    return &obj->std;
}

int varion_http1_register_server_class(INIT_FUNC_ARGS)
{
    zend_class_entry ce;

    INIT_NS_CLASS_ENTRY(ce, "Varion\\Http1", "Server", varion_http1_server_methods);
    varion_http1_server_ce = zend_register_internal_class(&ce);
    varion_http1_server_ce->create_object = varion_http1_server_create_object;

    memcpy(&varion_http1_server_object_handlers, &std_object_handlers, sizeof(zend_object_handlers));
    varion_http1_server_object_handlers.offset = XtOffsetOf(varion_http1_server_object, std);
    varion_http1_server_object_handlers.free_obj = varion_http1_server_free_obj;
    varion_http1_server_object_handlers.clone_obj = NULL;

    return SUCCESS;
}
