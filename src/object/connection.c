#ifdef HAVE_CONFIG_H
# include "config.h"
#endif

#include "php.h"
#include "src/object/connection.h"

zend_class_entry *varion_http1_connection_ce = NULL;
static zend_object_handlers varion_http1_connection_object_handlers;

ZEND_BEGIN_ARG_INFO_EX(arginfo_varion_http1_connection___construct, 0, 0, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_varion_http1_connection_is_open, 0, 0, _IS_BOOL, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_varion_http1_connection_close, 0, 0, IS_VOID, 0)
ZEND_END_ARG_INFO()

PHP_METHOD(Varion_Http1_Connection, __construct)
{
    ZEND_PARSE_PARAMETERS_NONE();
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
}

static const zend_function_entry varion_http1_connection_methods[] = {
    PHP_ME(Varion_Http1_Connection, __construct, arginfo_varion_http1_connection___construct, ZEND_ACC_PUBLIC)
    PHP_ME(Varion_Http1_Connection, isOpen, arginfo_varion_http1_connection_is_open, ZEND_ACC_PUBLIC)
    PHP_ME(Varion_Http1_Connection, close, arginfo_varion_http1_connection_close, ZEND_ACC_PUBLIC)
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

    zend_object_std_dtor(&obj->std);
}

static zend_object *varion_http1_connection_create_object(zend_class_entry *ce)
{
    varion_http1_connection_object *obj = zend_object_alloc(sizeof(varion_http1_connection_object), ce);

    zend_object_std_init(&obj->std, ce);
    object_properties_init(&obj->std, ce);

    obj->stream = NULL;
    obj->is_open = 0;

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
