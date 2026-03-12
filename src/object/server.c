#ifdef HAVE_CONFIG_H
# include "config.h"
#endif

#include "php.h"
#include "src/object/server.h"

zend_class_entry *varion_http1_server_ce = NULL;
static zend_object_handlers varion_http1_server_object_handlers;

ZEND_BEGIN_ARG_INFO_EX(arginfo_varion_http1_server___construct, 0, 0, 0)
    ZEND_ARG_TYPE_INFO(0, address, IS_STRING, 1)
    ZEND_ARG_TYPE_INFO(0, port, IS_LONG, 1)
    ZEND_ARG_TYPE_INFO(0, backlog, IS_LONG, 1)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_varion_http1_server_get_address, 0, 0, IS_STRING, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_varion_http1_server_get_port, 0, 0, IS_LONG, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_varion_http1_server_get_backlog, 0, 0, IS_LONG, 0)
ZEND_END_ARG_INFO()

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

static const zend_function_entry varion_http1_server_methods[] = {
    PHP_ME(Varion_Http1_Server, __construct, arginfo_varion_http1_server___construct, ZEND_ACC_PUBLIC)
    PHP_ME(Varion_Http1_Server, getAddress, arginfo_varion_http1_server_get_address, ZEND_ACC_PUBLIC)
    PHP_ME(Varion_Http1_Server, getPort, arginfo_varion_http1_server_get_port, ZEND_ACC_PUBLIC)
    PHP_ME(Varion_Http1_Server, getBacklog, arginfo_varion_http1_server_get_backlog, ZEND_ACC_PUBLIC)
    PHP_FE_END
};

static void varion_http1_server_free_obj(zend_object *object)
{
    varion_http1_server_object *obj = varion_http1_server_from_obj(object);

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
