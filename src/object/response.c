#ifdef HAVE_CONFIG_H
# include "config.h"
#endif

#include "php.h"
#include "src/http/serializer.h"
#include "src/object/response.h"

zend_class_entry *varion_http1_response_ce = NULL;
static zend_object_handlers varion_http1_response_object_handlers;

ZEND_BEGIN_ARG_INFO_EX(arginfo_varion_http1_response___construct, 0, 0, 0)
    ZEND_ARG_TYPE_INFO(0, statusCode, IS_LONG, 1)
    ZEND_ARG_TYPE_INFO(0, reasonPhrase, IS_STRING, 1)
    ZEND_ARG_TYPE_INFO(0, version, IS_STRING, 1)
    ZEND_ARG_ARRAY_INFO(0, headers, 1)
    ZEND_ARG_TYPE_INFO(0, body, IS_STRING, 1)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_varion_http1_response_get_status_code, 0, 0, IS_LONG, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_varion_http1_response_get_reason_phrase, 0, 0, IS_STRING, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_varion_http1_response_get_version, 0, 0, IS_STRING, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_varion_http1_response_get_headers, 0, 0, IS_ARRAY, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_varion_http1_response_get_body, 0, 0, IS_STRING, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_varion_http1_response_to_string, 0, 0, IS_STRING, 0)
ZEND_END_ARG_INFO()

PHP_METHOD(Varion_Http1_Response, __construct)
{
    varion_http1_response_object *obj = Z_VARION_HTTP1_RESPONSE_OBJ_P(ZEND_THIS);
    zend_long status_code = 200;
    zend_string *reason_phrase = NULL;
    zend_string *version = NULL;
    zend_string *body = NULL;
    zval *headers = NULL;

    ZEND_PARSE_PARAMETERS_START(0, 5)
        Z_PARAM_OPTIONAL
        Z_PARAM_LONG(status_code)
        Z_PARAM_STR_OR_NULL(reason_phrase)
        Z_PARAM_STR_OR_NULL(version)
        Z_PARAM_ARRAY_OR_NULL(headers)
        Z_PARAM_STR_OR_NULL(body)
    ZEND_PARSE_PARAMETERS_END();

    obj->status_code = status_code;

    if (reason_phrase != NULL) {
        zend_string_release(obj->reason_phrase);
        obj->reason_phrase = zend_string_copy(reason_phrase);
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

PHP_METHOD(Varion_Http1_Response, getStatusCode)
{
    varion_http1_response_object *obj = Z_VARION_HTTP1_RESPONSE_OBJ_P(ZEND_THIS);
    ZEND_PARSE_PARAMETERS_NONE();

    RETURN_LONG(obj->status_code);
}

PHP_METHOD(Varion_Http1_Response, getReasonPhrase)
{
    varion_http1_response_object *obj = Z_VARION_HTTP1_RESPONSE_OBJ_P(ZEND_THIS);
    ZEND_PARSE_PARAMETERS_NONE();

    RETURN_STR_COPY(obj->reason_phrase);
}

PHP_METHOD(Varion_Http1_Response, getVersion)
{
    varion_http1_response_object *obj = Z_VARION_HTTP1_RESPONSE_OBJ_P(ZEND_THIS);
    ZEND_PARSE_PARAMETERS_NONE();

    RETURN_STR_COPY(obj->version);
}

PHP_METHOD(Varion_Http1_Response, getHeaders)
{
    varion_http1_response_object *obj = Z_VARION_HTTP1_RESPONSE_OBJ_P(ZEND_THIS);
    ZEND_PARSE_PARAMETERS_NONE();

    RETURN_COPY(&obj->headers);
}

PHP_METHOD(Varion_Http1_Response, getBody)
{
    varion_http1_response_object *obj = Z_VARION_HTTP1_RESPONSE_OBJ_P(ZEND_THIS);
    ZEND_PARSE_PARAMETERS_NONE();

    RETURN_STR_COPY(obj->body);
}

PHP_METHOD(Varion_Http1_Response, toString)
{
    varion_http1_response_object *obj = Z_VARION_HTTP1_RESPONSE_OBJ_P(ZEND_THIS);
    zend_string *serialized = NULL;

    ZEND_PARSE_PARAMETERS_NONE();

    serialized = varion_http1_serialize_response(
        obj->version,
        obj->status_code,
        obj->reason_phrase,
        &obj->headers,
        obj->body
    );

    RETURN_STR(serialized);
}

static const zend_function_entry varion_http1_response_methods[] = {
    PHP_ME(Varion_Http1_Response, __construct, arginfo_varion_http1_response___construct, ZEND_ACC_PUBLIC)
    PHP_ME(Varion_Http1_Response, getStatusCode, arginfo_varion_http1_response_get_status_code, ZEND_ACC_PUBLIC)
    PHP_ME(Varion_Http1_Response, getReasonPhrase, arginfo_varion_http1_response_get_reason_phrase, ZEND_ACC_PUBLIC)
    PHP_ME(Varion_Http1_Response, getVersion, arginfo_varion_http1_response_get_version, ZEND_ACC_PUBLIC)
    PHP_ME(Varion_Http1_Response, getHeaders, arginfo_varion_http1_response_get_headers, ZEND_ACC_PUBLIC)
    PHP_ME(Varion_Http1_Response, getBody, arginfo_varion_http1_response_get_body, ZEND_ACC_PUBLIC)
    PHP_ME(Varion_Http1_Response, toString, arginfo_varion_http1_response_to_string, ZEND_ACC_PUBLIC)
    PHP_FE_END
};

static void varion_http1_response_free_obj(zend_object *object)
{
    varion_http1_response_object *obj = varion_http1_response_from_obj(object);

    if (obj->reason_phrase != NULL) {
        zend_string_release(obj->reason_phrase);
        obj->reason_phrase = NULL;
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

static zend_object *varion_http1_response_create_object(zend_class_entry *ce)
{
    varion_http1_response_object *obj = zend_object_alloc(sizeof(varion_http1_response_object), ce);

    zend_object_std_init(&obj->std, ce);
    object_properties_init(&obj->std, ce);

    obj->status_code = 200;
    obj->reason_phrase = zend_string_init("OK", sizeof("OK") - 1, 0);
    obj->version = zend_string_init("1.1", sizeof("1.1") - 1, 0);
    array_init(&obj->headers);
    obj->body = zend_string_init("", 0, 0);

    obj->std.handlers = &varion_http1_response_object_handlers;
    return &obj->std;
}

int varion_http1_register_response_class(INIT_FUNC_ARGS)
{
    zend_class_entry ce;

    INIT_NS_CLASS_ENTRY(ce, "Varion\\Http1", "Response", varion_http1_response_methods);
    varion_http1_response_ce = zend_register_internal_class(&ce);
    varion_http1_response_ce->create_object = varion_http1_response_create_object;

    memcpy(&varion_http1_response_object_handlers, &std_object_handlers, sizeof(zend_object_handlers));
    varion_http1_response_object_handlers.offset = XtOffsetOf(varion_http1_response_object, std);
    varion_http1_response_object_handlers.free_obj = varion_http1_response_free_obj;
    varion_http1_response_object_handlers.clone_obj = NULL;

    return SUCCESS;
}
