#ifdef HAVE_CONFIG_H
# include "config.h"
#endif

#include "php.h"
#include "Zend/zend_exceptions.h"
#include "src/exception.h"
#include "src/http/parser.h"
#include "src/object/request.h"

zend_class_entry *varion_http1_request_ce = NULL;
static zend_object_handlers varion_http1_request_object_handlers;

ZEND_BEGIN_ARG_INFO_EX(arginfo_varion_http1_request___construct, 0, 0, 0)
    ZEND_ARG_TYPE_INFO(0, method, IS_STRING, 1)
    ZEND_ARG_TYPE_INFO(0, target, IS_STRING, 1)
    ZEND_ARG_TYPE_INFO(0, version, IS_STRING, 1)
    ZEND_ARG_ARRAY_INFO(0, headers, 1)
    ZEND_ARG_TYPE_INFO(0, body, IS_STRING, 1)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_varion_http1_request_get_method, 0, 0, IS_STRING, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_varion_http1_request_get_target, 0, 0, IS_STRING, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_varion_http1_request_get_version, 0, 0, IS_STRING, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_varion_http1_request_get_headers, 0, 0, IS_ARRAY, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_varion_http1_request_get_body, 0, 0, IS_STRING, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_OBJ_INFO_EX(arginfo_varion_http1_request_from_string, 0, 1, Varion\\Http1\\Request, 0)
    ZEND_ARG_TYPE_INFO(0, rawRequest, IS_STRING, 0)
ZEND_END_ARG_INFO()

PHP_METHOD(Varion_Http1_Request, __construct)
{
    varion_http1_request_object *obj = Z_VARION_HTTP1_REQUEST_OBJ_P(ZEND_THIS);
    zend_string *method = NULL;
    zend_string *target = NULL;
    zend_string *version = NULL;
    zend_string *body = NULL;
    zval *headers = NULL;

    ZEND_PARSE_PARAMETERS_START(0, 5)
        Z_PARAM_OPTIONAL
        Z_PARAM_STR_OR_NULL(method)
        Z_PARAM_STR_OR_NULL(target)
        Z_PARAM_STR_OR_NULL(version)
        Z_PARAM_ARRAY_OR_NULL(headers)
        Z_PARAM_STR_OR_NULL(body)
    ZEND_PARSE_PARAMETERS_END();

    if (method != NULL) {
        zend_string_release(obj->method);
        obj->method = zend_string_copy(method);
    }

    if (target != NULL) {
        zend_string_release(obj->target);
        obj->target = zend_string_copy(target);
    }

    if (version != NULL) {
        zend_string_release(obj->version);
        obj->version = zend_string_copy(version);
    }

    if (headers != NULL) {
        zval_ptr_dtor(&obj->headers);
        ZVAL_COPY(&obj->headers, headers);
    }

    if (body != NULL) {
        zend_string_release(obj->body);
        obj->body = zend_string_copy(body);
    }
}

PHP_METHOD(Varion_Http1_Request, getMethod)
{
    varion_http1_request_object *obj = Z_VARION_HTTP1_REQUEST_OBJ_P(ZEND_THIS);
    ZEND_PARSE_PARAMETERS_NONE();

    RETURN_STR_COPY(obj->method);
}

PHP_METHOD(Varion_Http1_Request, getTarget)
{
    varion_http1_request_object *obj = Z_VARION_HTTP1_REQUEST_OBJ_P(ZEND_THIS);
    ZEND_PARSE_PARAMETERS_NONE();

    RETURN_STR_COPY(obj->target);
}

PHP_METHOD(Varion_Http1_Request, getVersion)
{
    varion_http1_request_object *obj = Z_VARION_HTTP1_REQUEST_OBJ_P(ZEND_THIS);
    ZEND_PARSE_PARAMETERS_NONE();

    RETURN_STR_COPY(obj->version);
}

PHP_METHOD(Varion_Http1_Request, getHeaders)
{
    varion_http1_request_object *obj = Z_VARION_HTTP1_REQUEST_OBJ_P(ZEND_THIS);
    ZEND_PARSE_PARAMETERS_NONE();

    RETURN_COPY(&obj->headers);
}

PHP_METHOD(Varion_Http1_Request, getBody)
{
    varion_http1_request_object *obj = Z_VARION_HTTP1_REQUEST_OBJ_P(ZEND_THIS);
    ZEND_PARSE_PARAMETERS_NONE();

    RETURN_STR_COPY(obj->body);
}

PHP_METHOD(Varion_Http1_Request, fromString)
{
    zend_string *raw_request = NULL;
    varion_http1_parsed_request parsed;
    zend_string *error_message = NULL;
    varion_http1_request_object *obj = NULL;

    ZEND_PARSE_PARAMETERS_START(1, 1)
        Z_PARAM_STR(raw_request)
    ZEND_PARSE_PARAMETERS_END();

    if (varion_http1_parse_request(raw_request, &parsed, &error_message) != SUCCESS) {
        zend_throw_exception(varion_http1_parse_exception_ce, ZSTR_VAL(error_message), 0);
        zend_string_release(error_message);
        RETURN_THROWS();
    }

    object_init_ex(return_value, varion_http1_request_ce);
    obj = Z_VARION_HTTP1_REQUEST_OBJ_P(return_value);

    zend_string_release(obj->method);
    obj->method = parsed.method;
    parsed.method = NULL;

    zend_string_release(obj->target);
    obj->target = parsed.target;
    parsed.target = NULL;

    zend_string_release(obj->version);
    obj->version = parsed.version;
    parsed.version = NULL;

    zval_ptr_dtor(&obj->headers);
    ZVAL_COPY_VALUE(&obj->headers, &parsed.headers);
    ZVAL_UNDEF(&parsed.headers);

    zend_string_release(obj->body);
    obj->body = parsed.body;
    parsed.body = NULL;

    varion_http1_parsed_request_destroy(&parsed);
}

static const zend_function_entry varion_http1_request_methods[] = {
    PHP_ME(Varion_Http1_Request, __construct, arginfo_varion_http1_request___construct, ZEND_ACC_PUBLIC)
    PHP_ME(Varion_Http1_Request, getMethod, arginfo_varion_http1_request_get_method, ZEND_ACC_PUBLIC)
    PHP_ME(Varion_Http1_Request, getTarget, arginfo_varion_http1_request_get_target, ZEND_ACC_PUBLIC)
    PHP_ME(Varion_Http1_Request, getVersion, arginfo_varion_http1_request_get_version, ZEND_ACC_PUBLIC)
    PHP_ME(Varion_Http1_Request, getHeaders, arginfo_varion_http1_request_get_headers, ZEND_ACC_PUBLIC)
    PHP_ME(Varion_Http1_Request, getBody, arginfo_varion_http1_request_get_body, ZEND_ACC_PUBLIC)
    PHP_ME(Varion_Http1_Request, fromString, arginfo_varion_http1_request_from_string, ZEND_ACC_PUBLIC | ZEND_ACC_STATIC)
    PHP_FE_END
};

static void varion_http1_request_free_obj(zend_object *object)
{
    varion_http1_request_object *obj = varion_http1_request_from_obj(object);

    if (obj->method != NULL) {
        zend_string_release(obj->method);
        obj->method = NULL;
    }
    if (obj->target != NULL) {
        zend_string_release(obj->target);
        obj->target = NULL;
    }
    if (obj->version != NULL) {
        zend_string_release(obj->version);
        obj->version = NULL;
    }
    if (!Z_ISUNDEF(obj->headers)) {
        zval_ptr_dtor(&obj->headers);
        ZVAL_UNDEF(&obj->headers);
    }
    if (obj->body != NULL) {
        zend_string_release(obj->body);
        obj->body = NULL;
    }

    zend_object_std_dtor(&obj->std);
}

static zend_object *varion_http1_request_create_object(zend_class_entry *ce)
{
    varion_http1_request_object *obj = zend_object_alloc(sizeof(varion_http1_request_object), ce);

    zend_object_std_init(&obj->std, ce);
    object_properties_init(&obj->std, ce);

    obj->method = zend_string_init("GET", sizeof("GET") - 1, 0);
    obj->target = zend_string_init("/", sizeof("/") - 1, 0);
    obj->version = zend_string_init("1.1", sizeof("1.1") - 1, 0);
    array_init(&obj->headers);
    obj->body = zend_string_init("", 0, 0);

    obj->std.handlers = &varion_http1_request_object_handlers;
    return &obj->std;
}

int varion_http1_register_request_class(INIT_FUNC_ARGS)
{
    zend_class_entry ce;

    INIT_NS_CLASS_ENTRY(ce, "Varion\\Http1", "Request", varion_http1_request_methods);
    varion_http1_request_ce = zend_register_internal_class(&ce);
    varion_http1_request_ce->create_object = varion_http1_request_create_object;

    memcpy(&varion_http1_request_object_handlers, &std_object_handlers, sizeof(zend_object_handlers));
    varion_http1_request_object_handlers.offset = XtOffsetOf(varion_http1_request_object, std);
    varion_http1_request_object_handlers.free_obj = varion_http1_request_free_obj;
    varion_http1_request_object_handlers.clone_obj = NULL;

    return SUCCESS;
}
