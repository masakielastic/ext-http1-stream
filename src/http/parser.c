#ifdef HAVE_CONFIG_H
# include "config.h"
#endif

#include "php.h"
#include "src/http/parser.h"

#include "Zend/zend_smart_str.h"

#include <limits.h>
#include <stdint.h>
#include <string.h>

static zend_string *varion_http1_make_error(const char *message)
{
    return zend_string_init(message, strlen(message), 0);
}

static void varion_http1_set_error(zend_string **error_message, const char *message)
{
    if (error_message != NULL && *error_message == NULL) {
        *error_message = varion_http1_make_error(message);
    }
}

static zend_bool varion_http1_is_lws(char ch)
{
    return ch == ' ' || ch == '\t';
}

static void varion_http1_trim_ascii(const char **start, size_t *length)
{
    while (*length > 0 && varion_http1_is_lws((*start)[0])) {
        (*start)++;
        (*length)--;
    }

    while (*length > 0 && varion_http1_is_lws((*start)[*length - 1])) {
        (*length)--;
    }
}

static const char *varion_http1_find_crlf(const char *start, const char *end)
{
    const char *cursor = start;

    while (cursor + 1 < end) {
        if (cursor[0] == '\r' && cursor[1] == '\n') {
            return cursor;
        }
        cursor++;
    }

    return NULL;
}

static int varion_http1_parse_hex_size(const char *input, size_t len, size_t *out)
{
    size_t value = 0;
    size_t i;

    if (len == 0) {
        return FAILURE;
    }

    for (i = 0; i < len; i++) {
        unsigned char ch = (unsigned char) input[i];
        size_t digit = 0;

        if (ch >= '0' && ch <= '9') {
            digit = (size_t) (ch - '0');
        } else if (ch >= 'a' && ch <= 'f') {
            digit = (size_t) (10 + (ch - 'a'));
        } else if (ch >= 'A' && ch <= 'F') {
            digit = (size_t) (10 + (ch - 'A'));
        } else {
            return FAILURE;
        }

        if (value > ((SIZE_MAX - digit) / 16)) {
            return FAILURE;
        }
        value = (value * 16) + digit;
    }

    *out = value;
    return SUCCESS;
}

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
        varion_http1_trim_ascii(&token_start, &token_len);
        if (token_len == sizeof("chunked") - 1 &&
            zend_binary_strcasecmp(token_start, token_len, "chunked", sizeof("chunked") - 1) == 0) {
            return 1;
        }

        cursor = (token_end < end) ? token_end + 1 : end;
    }

    return 0;
}

static zend_bool varion_http1_headers_have_chunked_transfer(zval *headers)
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

varion_http1_chunked_state varion_http1_chunked_body_inspect(
    const char *body,
    size_t len,
    size_t *consumed,
    zend_string **error_message
)
{
    const char *cursor = body;
    const char *end = body + len;

    if (consumed != NULL) {
        *consumed = 0;
    }

    while (1) {
        const char *line_end = varion_http1_find_crlf(cursor, end);
        const char *line = cursor;
        size_t line_len = 0;
        const char *semicolon = NULL;
        size_t chunk_size = 0;

        if (line_end == NULL) {
            if (consumed != NULL) {
                *consumed = (size_t) (cursor - body);
            }
            return VARION_HTTP1_CHUNKED_INCOMPLETE;
        }

        line_len = (size_t) (line_end - line);
        semicolon = memchr(line, ';', line_len);
        if (semicolon != NULL) {
            line_len = (size_t) (semicolon - line);
        }
        varion_http1_trim_ascii(&line, &line_len);

        if (varion_http1_parse_hex_size(line, line_len, &chunk_size) != SUCCESS) {
            varion_http1_set_error(error_message, "Invalid chunk size line");
            return VARION_HTTP1_CHUNKED_INVALID;
        }

        cursor = line_end + 2;
        if (chunk_size == 0) {
            while (1) {
                const char *trailer_end = varion_http1_find_crlf(cursor, end);
                if (trailer_end == NULL) {
                    if (consumed != NULL) {
                        *consumed = (size_t) (cursor - body);
                    }
                    return VARION_HTTP1_CHUNKED_INCOMPLETE;
                }
                if (trailer_end == cursor) {
                    cursor = trailer_end + 2;
                    if (consumed != NULL) {
                        *consumed = (size_t) (cursor - body);
                    }
                    return VARION_HTTP1_CHUNKED_COMPLETE;
                }
                cursor = trailer_end + 2;
            }
        }

        if (chunk_size > SIZE_MAX - 2) {
            varion_http1_set_error(error_message, "Chunk size is too large");
            return VARION_HTTP1_CHUNKED_INVALID;
        }
        if ((size_t) (end - cursor) < chunk_size + 2) {
            if (consumed != NULL) {
                *consumed = (size_t) (cursor - body);
            }
            return VARION_HTTP1_CHUNKED_INCOMPLETE;
        }

        cursor += chunk_size;
        if (cursor[0] != '\r' || cursor[1] != '\n') {
            varion_http1_set_error(error_message, "Malformed chunk terminator");
            return VARION_HTTP1_CHUNKED_INVALID;
        }
        cursor += 2;
    }
}

int varion_http1_decode_chunked_body(
    const char *body,
    size_t len,
    zend_string **decoded,
    zend_string **error_message
)
{
    varion_http1_chunked_state state;
    size_t consumed = 0;
    const char *cursor = body;
    const char *end = body + len;
    smart_str output = {0};

    state = varion_http1_chunked_body_inspect(body, len, &consumed, error_message);
    if (state == VARION_HTTP1_CHUNKED_INVALID) {
        return FAILURE;
    }
    if (state == VARION_HTTP1_CHUNKED_INCOMPLETE) {
        varion_http1_set_error(error_message, "Incomplete chunked body");
        return FAILURE;
    }
    if (consumed != len) {
        varion_http1_set_error(error_message, "Unexpected bytes after chunked body");
        return FAILURE;
    }

    while (cursor < end) {
        const char *line_end = varion_http1_find_crlf(cursor, end);
        const char *line = cursor;
        size_t line_len = 0;
        const char *semicolon = NULL;
        size_t chunk_size = 0;

        if (line_end == NULL) {
            smart_str_free(&output);
            varion_http1_set_error(error_message, "Incomplete chunk size line");
            return FAILURE;
        }

        line_len = (size_t) (line_end - line);
        semicolon = memchr(line, ';', line_len);
        if (semicolon != NULL) {
            line_len = (size_t) (semicolon - line);
        }
        varion_http1_trim_ascii(&line, &line_len);
        if (varion_http1_parse_hex_size(line, line_len, &chunk_size) != SUCCESS) {
            smart_str_free(&output);
            varion_http1_set_error(error_message, "Invalid chunk size line");
            return FAILURE;
        }

        cursor = line_end + 2;
        if (chunk_size == 0) {
            break;
        }

        smart_str_appendl(&output, cursor, chunk_size);
        cursor += chunk_size + 2;
    }

    smart_str_0(&output);
    if (output.s == NULL) {
        *decoded = zend_string_init("", 0, 0);
    } else {
        *decoded = output.s;
    }

    return SUCCESS;
}

void varion_http1_parsed_request_destroy(varion_http1_parsed_request *parsed)
{
    if (parsed->method != NULL) {
        zend_string_release(parsed->method);
        parsed->method = NULL;
    }

    if (parsed->target != NULL) {
        zend_string_release(parsed->target);
        parsed->target = NULL;
    }

    if (parsed->version != NULL) {
        zend_string_release(parsed->version);
        parsed->version = NULL;
    }

    if (!Z_ISUNDEF(parsed->headers)) {
        zval_ptr_dtor(&parsed->headers);
        ZVAL_UNDEF(&parsed->headers);
    }

    if (parsed->body != NULL) {
        zend_string_release(parsed->body);
        parsed->body = NULL;
    }
}

void varion_http1_parsed_response_destroy(varion_http1_parsed_response *parsed)
{
    parsed->status_code = 0;

    if (parsed->reason_phrase != NULL) {
        zend_string_release(parsed->reason_phrase);
        parsed->reason_phrase = NULL;
    }

    if (parsed->version != NULL) {
        zend_string_release(parsed->version);
        parsed->version = NULL;
    }

    if (!Z_ISUNDEF(parsed->headers)) {
        zval_ptr_dtor(&parsed->headers);
        ZVAL_UNDEF(&parsed->headers);
    }

    if (parsed->body != NULL) {
        zend_string_release(parsed->body);
        parsed->body = NULL;
    }
}

int varion_http1_parse_request(zend_string *raw, varion_http1_parsed_request *out, zend_string **error_message)
{
    const char *buffer = ZSTR_VAL(raw);
    size_t buffer_len = ZSTR_LEN(raw);
    const char *buffer_end = buffer + buffer_len;
    const char *head_end = NULL;
    const char *cursor = NULL;
    const char *line_end = NULL;
    const char *line = NULL;
    size_t line_len = 0;
    const char *method = NULL;
    size_t method_len = 0;
    const char *target = NULL;
    size_t target_len = 0;
    const char *version = NULL;
    size_t version_len = 0;
    const char *sp1 = NULL;
    const char *sp2 = NULL;

    out->method = NULL;
    out->target = NULL;
    out->version = NULL;
    out->body = NULL;
    ZVAL_UNDEF(&out->headers);

    if (buffer_len == 0) {
        varion_http1_set_error(error_message, "Empty request payload");
        return FAILURE;
    }

    cursor = buffer;
    while (cursor + 3 < buffer_end) {
        if (cursor[0] == '\r' && cursor[1] == '\n' && cursor[2] == '\r' && cursor[3] == '\n') {
            head_end = cursor;
            break;
        }
        cursor++;
    }

    if (head_end == NULL) {
        varion_http1_set_error(error_message, "Malformed request: missing header/body separator");
        return FAILURE;
    }

    line_end = varion_http1_find_crlf(buffer, head_end);
    if (line_end == NULL) {
        varion_http1_set_error(error_message, "Malformed request line");
        return FAILURE;
    }

    line = buffer;
    line_len = (size_t) (line_end - line);
    if (line_len == 0) {
        varion_http1_set_error(error_message, "Malformed request line");
        return FAILURE;
    }

    sp1 = memchr(line, ' ', line_len);
    if (sp1 == NULL) {
        varion_http1_set_error(error_message, "Malformed request line");
        return FAILURE;
    }

    sp2 = memchr(sp1 + 1, ' ', (size_t) ((line + line_len) - (sp1 + 1)));
    if (sp2 == NULL) {
        varion_http1_set_error(error_message, "Malformed request line");
        return FAILURE;
    }

    method = line;
    method_len = (size_t) (sp1 - line);
    target = sp1 + 1;
    target_len = (size_t) (sp2 - target);
    version = sp2 + 1;
    version_len = (size_t) ((line + line_len) - version);

    if (method_len == 0 || target_len == 0 || version_len == 0) {
        varion_http1_set_error(error_message, "Malformed request line");
        return FAILURE;
    }

    if (version_len >= sizeof("HTTP/") - 1 && memcmp(version, "HTTP/", sizeof("HTTP/") - 1) == 0) {
        version += sizeof("HTTP/") - 1;
        version_len -= sizeof("HTTP/") - 1;
    }

    if (version_len == 0) {
        varion_http1_set_error(error_message, "Malformed HTTP version");
        return FAILURE;
    }

    out->method = zend_string_init(method, method_len, 0);
    out->target = zend_string_init(target, target_len, 0);
    out->version = zend_string_init(version, version_len, 0);
    array_init(&out->headers);

    cursor = line_end + 2;
    while (cursor < head_end) {
        const char *header_end = varion_http1_find_crlf(cursor, head_end + 2);
        const char *name = NULL;
        const char *value = NULL;
        const char *colon = NULL;
        size_t name_len = 0;
        size_t value_len = 0;
        size_t header_line_len = 0;
        zend_string *header_value = NULL;

        if (header_end == NULL) {
            varion_http1_set_error(error_message, "Malformed headers");
            goto fail;
        }

        header_line_len = (size_t) (header_end - cursor);
        if (header_line_len == 0) {
            cursor = header_end + 2;
            continue;
        }

        colon = memchr(cursor, ':', header_line_len);
        if (colon == NULL) {
            varion_http1_set_error(error_message, "Malformed header line");
            goto fail;
        }

        name = cursor;
        name_len = (size_t) (colon - cursor);
        value = colon + 1;
        value_len = (size_t) (header_end - value);

        varion_http1_trim_ascii(&name, &name_len);
        varion_http1_trim_ascii(&value, &value_len);

        if (name_len == 0) {
            varion_http1_set_error(error_message, "Header name must not be empty");
            goto fail;
        }

        header_value = zend_string_init(value, value_len, 0);
        add_assoc_str_ex(&out->headers, name, name_len, header_value);

        cursor = header_end + 2;
    }

    {
        const char *raw_body = head_end + 4;
        size_t raw_body_len = (size_t) (buffer_end - raw_body);

        if (varion_http1_headers_have_chunked_transfer(&out->headers)) {
            if (varion_http1_decode_chunked_body(raw_body, raw_body_len, &out->body, error_message) != SUCCESS) {
                goto fail;
            }
        } else {
            out->body = zend_string_init(raw_body, raw_body_len, 0);
        }
    }

    return SUCCESS;

fail:
    varion_http1_parsed_request_destroy(out);
    return FAILURE;
}

int varion_http1_parse_response(zend_string *raw, varion_http1_parsed_response *out, zend_string **error_message)
{
    const char *buffer = ZSTR_VAL(raw);
    size_t buffer_len = ZSTR_LEN(raw);
    const char *buffer_end = buffer + buffer_len;
    const char *head_end = NULL;
    const char *cursor = NULL;
    const char *line_end = NULL;
    const char *line = NULL;
    size_t line_len = 0;
    const char *sp1 = NULL;
    const char *sp2 = NULL;
    const char *version = NULL;
    size_t version_len = 0;
    const char *status = NULL;
    size_t status_len = 0;
    const char *reason = NULL;
    size_t reason_len = 0;
    unsigned long status_ul = 0;
    size_t i;

    out->status_code = 0;
    out->reason_phrase = NULL;
    out->version = NULL;
    out->body = NULL;
    ZVAL_UNDEF(&out->headers);

    if (buffer_len == 0) {
        varion_http1_set_error(error_message, "Empty response payload");
        return FAILURE;
    }

    cursor = buffer;
    while (cursor + 3 < buffer_end) {
        if (cursor[0] == '\r' && cursor[1] == '\n' && cursor[2] == '\r' && cursor[3] == '\n') {
            head_end = cursor;
            break;
        }
        cursor++;
    }

    if (head_end == NULL) {
        varion_http1_set_error(error_message, "Malformed response: missing header/body separator");
        return FAILURE;
    }

    line_end = varion_http1_find_crlf(buffer, head_end);
    if (line_end == NULL) {
        varion_http1_set_error(error_message, "Malformed status line");
        return FAILURE;
    }

    line = buffer;
    line_len = (size_t) (line_end - line);
    if (line_len == 0) {
        varion_http1_set_error(error_message, "Malformed status line");
        return FAILURE;
    }

    sp1 = memchr(line, ' ', line_len);
    if (sp1 == NULL) {
        varion_http1_set_error(error_message, "Malformed status line");
        return FAILURE;
    }

    version = line;
    version_len = (size_t) (sp1 - line);
    if (version_len >= sizeof("HTTP/") - 1 && memcmp(version, "HTTP/", sizeof("HTTP/") - 1) == 0) {
        version += sizeof("HTTP/") - 1;
        version_len -= sizeof("HTTP/") - 1;
    }
    if (version_len == 0) {
        varion_http1_set_error(error_message, "Malformed HTTP version");
        return FAILURE;
    }

    sp2 = memchr(sp1 + 1, ' ', (size_t) ((line + line_len) - (sp1 + 1)));
    if (sp2 == NULL) {
        status = sp1 + 1;
        status_len = (size_t) ((line + line_len) - status);
        reason = "";
        reason_len = 0;
    } else {
        status = sp1 + 1;
        status_len = (size_t) (sp2 - status);
        reason = sp2 + 1;
        reason_len = (size_t) ((line + line_len) - reason);
    }

    if (status_len == 0) {
        varion_http1_set_error(error_message, "Malformed status code");
        return FAILURE;
    }
    for (i = 0; i < status_len; i++) {
        char ch = status[i];
        if (ch < '0' || ch > '9') {
            varion_http1_set_error(error_message, "Malformed status code");
            return FAILURE;
        }
        status_ul = (status_ul * 10) + (unsigned long) (ch - '0');
        if (status_ul > (unsigned long) ZEND_LONG_MAX) {
            varion_http1_set_error(error_message, "Status code is too large");
            return FAILURE;
        }
    }

    out->status_code = (zend_long) status_ul;
    out->version = zend_string_init(version, version_len, 0);
    out->reason_phrase = zend_string_init(reason, reason_len, 0);
    array_init(&out->headers);

    cursor = line_end + 2;
    while (cursor < head_end) {
        const char *header_end = varion_http1_find_crlf(cursor, head_end + 2);
        const char *name = NULL;
        const char *value = NULL;
        const char *colon = NULL;
        size_t name_len = 0;
        size_t value_len = 0;
        size_t header_line_len = 0;
        zend_string *header_value = NULL;

        if (header_end == NULL) {
            varion_http1_set_error(error_message, "Malformed headers");
            goto fail;
        }

        header_line_len = (size_t) (header_end - cursor);
        if (header_line_len == 0) {
            cursor = header_end + 2;
            continue;
        }

        colon = memchr(cursor, ':', header_line_len);
        if (colon == NULL) {
            varion_http1_set_error(error_message, "Malformed header line");
            goto fail;
        }

        name = cursor;
        name_len = (size_t) (colon - cursor);
        value = colon + 1;
        value_len = (size_t) (header_end - value);

        varion_http1_trim_ascii(&name, &name_len);
        varion_http1_trim_ascii(&value, &value_len);

        if (name_len == 0) {
            varion_http1_set_error(error_message, "Header name must not be empty");
            goto fail;
        }

        header_value = zend_string_init(value, value_len, 0);
        add_assoc_str_ex(&out->headers, name, name_len, header_value);

        cursor = header_end + 2;
    }

    {
        const char *raw_body = head_end + 4;
        size_t raw_body_len = (size_t) (buffer_end - raw_body);

        if (varion_http1_headers_have_chunked_transfer(&out->headers)) {
            if (varion_http1_decode_chunked_body(raw_body, raw_body_len, &out->body, error_message) != SUCCESS) {
                goto fail;
            }
        } else {
            out->body = zend_string_init(raw_body, raw_body_len, 0);
        }
    }
    return SUCCESS;

fail:
    varion_http1_parsed_response_destroy(out);
    return FAILURE;
}
