#ifdef HAVE_CONFIG_H
# include "config.h"
#endif

#include "php.h"
#include "Zend/zend_exceptions.h"
#include "src/exception.h"
#include "src/object/connection.h"

#include <sys/time.h>

zend_class_entry *varion_http1_connection_ce = NULL;
static zend_object_handlers varion_http1_connection_object_handlers;

ZEND_BEGIN_ARG_INFO_EX(arginfo_varion_http1_connection___construct, 0, 0, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_OBJ_INFO_EX(arginfo_varion_http1_connection_connect, 0, 1, Varion\\Http1\\Connection, 0)
    ZEND_ARG_TYPE_INFO(0, uri, IS_STRING, 0)
    ZEND_ARG_TYPE_INFO(0, timeoutSeconds, IS_DOUBLE, 1)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_varion_http1_connection_is_open, 0, 0, _IS_BOOL, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_varion_http1_connection_close, 0, 0, IS_VOID, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_varion_http1_connection_read, 0, 1, IS_STRING, 0)
    ZEND_ARG_TYPE_INFO(0, length, IS_LONG, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_varion_http1_connection_write, 0, 1, IS_LONG, 0)
    ZEND_ARG_TYPE_INFO(0, data, IS_STRING, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_varion_http1_connection_set_timeout, 0, 1, IS_VOID, 0)
    ZEND_ARG_TYPE_INFO(0, timeoutSeconds, IS_DOUBLE, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_varion_http1_connection_get_timeout, 0, 0, IS_DOUBLE, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_varion_http1_connection_set_blocking, 0, 1, IS_VOID, 0)
    ZEND_ARG_TYPE_INFO(0, blocking, _IS_BOOL, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_varion_http1_connection_is_blocking, 0, 0, _IS_BOOL, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_varion_http1_connection_get_meta_data, 0, 0, IS_ARRAY, 0)
ZEND_END_ARG_INFO()

static int varion_http1_connection_assert_open(varion_http1_connection_object *obj)
{
    if (obj->stream == NULL || obj->is_open == 0) {
        zend_throw_exception(varion_http1_io_exception_ce, "Connection is not open", 0);
        return FAILURE;
    }

    return SUCCESS;
}

static int varion_http1_connection_apply_timeout(varion_http1_connection_object *obj, double timeout_seconds)
{
    struct timeval tv;
    int result;

    if (timeout_seconds < 0) {
        zend_argument_value_error(1, "must be greater than or equal to 0");
        return FAILURE;
    }

    if (varion_http1_connection_assert_open(obj) != SUCCESS) {
        return FAILURE;
    }

    tv.tv_sec = (time_t) timeout_seconds;
    tv.tv_usec = (suseconds_t) ((timeout_seconds - (double) tv.tv_sec) * 1000000.0);
    if (tv.tv_usec < 0) {
        tv.tv_usec = 0;
    } else if (tv.tv_usec >= 1000000) {
        tv.tv_sec += tv.tv_usec / 1000000;
        tv.tv_usec = tv.tv_usec % 1000000;
    }

    result = php_stream_set_option(obj->stream, PHP_STREAM_OPTION_READ_TIMEOUT, 0, &tv);
    if (result != PHP_STREAM_OPTION_RETURN_OK) {
        zend_throw_exception(varion_http1_io_exception_ce, "Failed to set stream timeout", 0);
        return FAILURE;
    }

    obj->timeout_seconds = timeout_seconds;
    return SUCCESS;
}

static int varion_http1_connection_apply_blocking(varion_http1_connection_object *obj, zend_bool blocking)
{
    int result;

    if (varion_http1_connection_assert_open(obj) != SUCCESS) {
        return FAILURE;
    }

    result = php_stream_set_option(obj->stream, PHP_STREAM_OPTION_BLOCKING, blocking ? 1 : 0, NULL);
    if (result != PHP_STREAM_OPTION_RETURN_OK) {
        zend_throw_exception(varion_http1_io_exception_ce, "Failed to set stream blocking mode", 0);
        return FAILURE;
    }

    obj->blocking = blocking ? 1 : 0;
    return SUCCESS;
}

PHP_METHOD(Varion_Http1_Connection, __construct)
{
    ZEND_PARSE_PARAMETERS_NONE();
}

PHP_METHOD(Varion_Http1_Connection, connect)
{
    zend_string *uri = NULL;
    double timeout_seconds = 5.0;
    php_stream *stream = NULL;
    varion_http1_connection_object *obj = NULL;

    ZEND_PARSE_PARAMETERS_START(1, 2)
        Z_PARAM_STR(uri)
        Z_PARAM_OPTIONAL
        Z_PARAM_DOUBLE(timeout_seconds)
    ZEND_PARSE_PARAMETERS_END();

    if (timeout_seconds < 0) {
        zend_argument_value_error(2, "must be greater than or equal to 0");
        RETURN_THROWS();
    }

    stream = php_stream_open_wrapper_ex(ZSTR_VAL(uri), "r+", 0, NULL, NULL);
    if (stream == NULL) {
        zend_throw_exception_ex(
            varion_http1_io_exception_ce,
            0,
            "Failed to connect to stream URI: %s",
            ZSTR_VAL(uri)
        );
        RETURN_THROWS();
    }

    object_init_ex(return_value, varion_http1_connection_ce);
    obj = Z_VARION_HTTP1_CONNECTION_OBJ_P(return_value);
    obj->stream = stream;
    obj->is_open = 1;

    if (varion_http1_connection_apply_blocking(obj, 1) != SUCCESS) {
        zval_ptr_dtor(return_value);
        RETURN_THROWS();
    }

    if (varion_http1_connection_apply_timeout(obj, timeout_seconds) != SUCCESS) {
        zval_ptr_dtor(return_value);
        RETURN_THROWS();
    }
}

PHP_METHOD(Varion_Http1_Connection, isOpen)
{
    varion_http1_connection_object *obj = Z_VARION_HTTP1_CONNECTION_OBJ_P(ZEND_THIS);
    ZEND_PARSE_PARAMETERS_NONE();

    RETURN_BOOL(obj->is_open);
}

PHP_METHOD(Varion_Http1_Connection, close)
{
    varion_http1_connection_object *obj = Z_VARION_HTTP1_CONNECTION_OBJ_P(ZEND_THIS);
    ZEND_PARSE_PARAMETERS_NONE();

    if (obj->stream != NULL) {
        php_stream_close(obj->stream);
        obj->stream = NULL;
    }
    obj->is_open = 0;
    obj->blocking = 0;
    obj->timeout_seconds = 0.0;
}

PHP_METHOD(Varion_Http1_Connection, read)
{
    varion_http1_connection_object *obj = Z_VARION_HTTP1_CONNECTION_OBJ_P(ZEND_THIS);
    zend_long length = 0;
    zend_string *buffer = NULL;
    ssize_t bytes_read = 0;

    ZEND_PARSE_PARAMETERS_START(1, 1)
        Z_PARAM_LONG(length)
    ZEND_PARSE_PARAMETERS_END();

    if (length < 0) {
        zend_argument_value_error(1, "must be greater than or equal to 0");
        RETURN_THROWS();
    }

    if (varion_http1_connection_assert_open(obj) != SUCCESS) {
        RETURN_THROWS();
    }

    if (length == 0) {
        RETURN_EMPTY_STRING();
    }

    buffer = zend_string_alloc((size_t) length, 0);
    bytes_read = php_stream_read(obj->stream, ZSTR_VAL(buffer), (size_t) length);
    if (bytes_read < 0) {
        zend_string_release(buffer);
        zend_throw_exception(varion_http1_io_exception_ce, "Failed to read from stream", 0);
        RETURN_THROWS();
    }

    if (bytes_read == 0) {
        zend_string_release(buffer);
        RETURN_EMPTY_STRING();
    }

    ZSTR_VAL(buffer)[bytes_read] = '\0';
    if ((size_t) bytes_read < (size_t) length) {
        buffer = zend_string_truncate(buffer, (size_t) bytes_read, 0);
    }

    RETURN_NEW_STR(buffer);
}

PHP_METHOD(Varion_Http1_Connection, write)
{
    varion_http1_connection_object *obj = Z_VARION_HTTP1_CONNECTION_OBJ_P(ZEND_THIS);
    zend_string *data = NULL;
    ssize_t bytes_written = 0;

    ZEND_PARSE_PARAMETERS_START(1, 1)
        Z_PARAM_STR(data)
    ZEND_PARSE_PARAMETERS_END();

    if (varion_http1_connection_assert_open(obj) != SUCCESS) {
        RETURN_THROWS();
    }

    if (ZSTR_LEN(data) == 0) {
        RETURN_LONG(0);
    }

    bytes_written = php_stream_write(obj->stream, ZSTR_VAL(data), ZSTR_LEN(data));
    if (bytes_written < 0 || (bytes_written == 0 && ZSTR_LEN(data) > 0)) {
        zend_throw_exception(varion_http1_io_exception_ce, "Failed to write to stream", 0);
        RETURN_THROWS();
    }

    RETURN_LONG((zend_long) bytes_written);
}

PHP_METHOD(Varion_Http1_Connection, setTimeout)
{
    varion_http1_connection_object *obj = Z_VARION_HTTP1_CONNECTION_OBJ_P(ZEND_THIS);
    double timeout_seconds = 0.0;

    ZEND_PARSE_PARAMETERS_START(1, 1)
        Z_PARAM_DOUBLE(timeout_seconds)
    ZEND_PARSE_PARAMETERS_END();

    if (varion_http1_connection_apply_timeout(obj, timeout_seconds) != SUCCESS) {
        RETURN_THROWS();
    }
}

PHP_METHOD(Varion_Http1_Connection, getTimeout)
{
    varion_http1_connection_object *obj = Z_VARION_HTTP1_CONNECTION_OBJ_P(ZEND_THIS);
    ZEND_PARSE_PARAMETERS_NONE();

    RETURN_DOUBLE(obj->timeout_seconds);
}

PHP_METHOD(Varion_Http1_Connection, setBlocking)
{
    varion_http1_connection_object *obj = Z_VARION_HTTP1_CONNECTION_OBJ_P(ZEND_THIS);
    zend_bool blocking = 0;

    ZEND_PARSE_PARAMETERS_START(1, 1)
        Z_PARAM_BOOL(blocking)
    ZEND_PARSE_PARAMETERS_END();

    if (varion_http1_connection_apply_blocking(obj, blocking) != SUCCESS) {
        RETURN_THROWS();
    }
}

PHP_METHOD(Varion_Http1_Connection, isBlocking)
{
    varion_http1_connection_object *obj = Z_VARION_HTTP1_CONNECTION_OBJ_P(ZEND_THIS);
    ZEND_PARSE_PARAMETERS_NONE();

    RETURN_BOOL(obj->blocking);
}

PHP_METHOD(Varion_Http1_Connection, getMetaData)
{
    varion_http1_connection_object *obj = Z_VARION_HTTP1_CONNECTION_OBJ_P(ZEND_THIS);

    ZEND_PARSE_PARAMETERS_NONE();

    if (varion_http1_connection_assert_open(obj) != SUCCESS) {
        RETURN_THROWS();
    }

    array_init(return_value);
    if (!php_stream_populate_meta_data(obj->stream, return_value)) {
        zval_ptr_dtor(return_value);
        zend_throw_exception(varion_http1_io_exception_ce, "Failed to fetch stream metadata", 0);
        RETURN_THROWS();
    }
}

static const zend_function_entry varion_http1_connection_methods[] = {
    PHP_ME(Varion_Http1_Connection, __construct, arginfo_varion_http1_connection___construct, ZEND_ACC_PUBLIC)
    PHP_ME(Varion_Http1_Connection, connect, arginfo_varion_http1_connection_connect, ZEND_ACC_PUBLIC | ZEND_ACC_STATIC)
    PHP_ME(Varion_Http1_Connection, isOpen, arginfo_varion_http1_connection_is_open, ZEND_ACC_PUBLIC)
    PHP_ME(Varion_Http1_Connection, close, arginfo_varion_http1_connection_close, ZEND_ACC_PUBLIC)
    PHP_ME(Varion_Http1_Connection, read, arginfo_varion_http1_connection_read, ZEND_ACC_PUBLIC)
    PHP_ME(Varion_Http1_Connection, write, arginfo_varion_http1_connection_write, ZEND_ACC_PUBLIC)
    PHP_ME(Varion_Http1_Connection, setTimeout, arginfo_varion_http1_connection_set_timeout, ZEND_ACC_PUBLIC)
    PHP_ME(Varion_Http1_Connection, getTimeout, arginfo_varion_http1_connection_get_timeout, ZEND_ACC_PUBLIC)
    PHP_ME(Varion_Http1_Connection, setBlocking, arginfo_varion_http1_connection_set_blocking, ZEND_ACC_PUBLIC)
    PHP_ME(Varion_Http1_Connection, isBlocking, arginfo_varion_http1_connection_is_blocking, ZEND_ACC_PUBLIC)
    PHP_ME(Varion_Http1_Connection, getMetaData, arginfo_varion_http1_connection_get_meta_data, ZEND_ACC_PUBLIC)
    PHP_FE_END
};

static void varion_http1_connection_free_obj(zend_object *object)
{
    varion_http1_connection_object *obj = varion_http1_connection_from_obj(object);

    if (obj->stream != NULL) {
        php_stream_close(obj->stream);
        obj->stream = NULL;
    }
    obj->is_open = 0;
    obj->blocking = 0;
    obj->timeout_seconds = 0.0;

    zend_object_std_dtor(&obj->std);
}

static zend_object *varion_http1_connection_create_object(zend_class_entry *ce)
{
    varion_http1_connection_object *obj = zend_object_alloc(sizeof(varion_http1_connection_object), ce);

    zend_object_std_init(&obj->std, ce);
    object_properties_init(&obj->std, ce);

    obj->stream = NULL;
    obj->is_open = 0;
    obj->blocking = 1;
    obj->timeout_seconds = 5.0;

    obj->std.handlers = &varion_http1_connection_object_handlers;
    return &obj->std;
}

int varion_http1_register_connection_class(INIT_FUNC_ARGS)
{
    zend_class_entry ce;

    INIT_NS_CLASS_ENTRY(ce, "Varion\\Http1", "Connection", varion_http1_connection_methods);
    varion_http1_connection_ce = zend_register_internal_class(&ce);
    varion_http1_connection_ce->create_object = varion_http1_connection_create_object;

    memcpy(&varion_http1_connection_object_handlers, &std_object_handlers, sizeof(zend_object_handlers));
    varion_http1_connection_object_handlers.offset = XtOffsetOf(varion_http1_connection_object, std);
    varion_http1_connection_object_handlers.free_obj = varion_http1_connection_free_obj;
    varion_http1_connection_object_handlers.clone_obj = NULL;

    return SUCCESS;
}
