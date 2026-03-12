#ifdef HAVE_CONFIG_H
# include "config.h"
#endif

#include "php.h"
#include "src/object/client.h"

zend_class_entry *varion_http1_client_ce = NULL;
static zend_object_handlers varion_http1_client_object_handlers;

ZEND_BEGIN_ARG_INFO_EX(arginfo_varion_http1_client___construct, 0, 0, 0)
    ZEND_ARG_TYPE_INFO(0, timeoutSeconds, IS_DOUBLE, 1)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_varion_http1_client_get_timeout, 0, 0, IS_DOUBLE, 0)
ZEND_END_ARG_INFO()

PHP_METHOD(Varion_Http1_Client, __construct)
{
    varion_http1_client_object *obj = Z_VARION_HTTP1_CLIENT_OBJ_P(ZEND_THIS);
    double timeout_seconds = 5.0;

    ZEND_PARSE_PARAMETERS_START(0, 1)
        Z_PARAM_OPTIONAL
        Z_PARAM_DOUBLE(timeout_seconds)
    ZEND_PARSE_PARAMETERS_END();

    obj->timeout_seconds = timeout_seconds;
}

PHP_METHOD(Varion_Http1_Client, getTimeout)
{
    varion_http1_client_object *obj = Z_VARION_HTTP1_CLIENT_OBJ_P(ZEND_THIS);
    ZEND_PARSE_PARAMETERS_NONE();

    RETURN_DOUBLE(obj->timeout_seconds);
}

static const zend_function_entry varion_http1_client_methods[] = {
    PHP_ME(Varion_Http1_Client, __construct, arginfo_varion_http1_client___construct, ZEND_ACC_PUBLIC)
    PHP_ME(Varion_Http1_Client, getTimeout, arginfo_varion_http1_client_get_timeout, ZEND_ACC_PUBLIC)
    PHP_FE_END
};

static void varion_http1_client_free_obj(zend_object *object)
{
    varion_http1_client_object *obj = varion_http1_client_from_obj(object);

    obj->timeout_seconds = 0.0;
    zend_object_std_dtor(&obj->std);
}

static zend_object *varion_http1_client_create_object(zend_class_entry *ce)
{
    varion_http1_client_object *obj = zend_object_alloc(sizeof(varion_http1_client_object), ce);

    zend_object_std_init(&obj->std, ce);
    object_properties_init(&obj->std, ce);

    obj->timeout_seconds = 5.0;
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
