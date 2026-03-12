#ifdef HAVE_CONFIG_H
# include "config.h"
#endif

#include "php.h"
#include "php_varion_http1.h"
#include "ext/standard/info.h"

#include "src/exception.h"
#include "src/object/client.h"
#include "src/object/connection.h"
#include "src/object/request.h"
#include "src/object/response.h"
#include "src/object/server.h"

static const zend_function_entry varion_http1_functions[] = {
    PHP_FE_END
};

PHP_MINIT_FUNCTION(varion_http1)
{
    if (varion_http1_register_exception_classes(INIT_FUNC_ARGS_PASSTHRU) != SUCCESS) {
        return FAILURE;
    }

    if (varion_http1_register_request_class(INIT_FUNC_ARGS_PASSTHRU) != SUCCESS) {
        return FAILURE;
    }

    if (varion_http1_register_response_class(INIT_FUNC_ARGS_PASSTHRU) != SUCCESS) {
        return FAILURE;
    }

    if (varion_http1_register_connection_class(INIT_FUNC_ARGS_PASSTHRU) != SUCCESS) {
        return FAILURE;
    }

    if (varion_http1_register_client_class(INIT_FUNC_ARGS_PASSTHRU) != SUCCESS) {
        return FAILURE;
    }

    if (varion_http1_register_server_class(INIT_FUNC_ARGS_PASSTHRU) != SUCCESS) {
        return FAILURE;
    }

    return SUCCESS;
}

PHP_MINFO_FUNCTION(varion_http1)
{
    php_info_print_table_start();
    php_info_print_table_header(2, "varion_http1 support", "enabled");
    php_info_print_table_row(2, "version", PHP_VARION_HTTP1_VERSION);
    php_info_print_table_end();
}

zend_module_entry varion_http1_module_entry = {
    STANDARD_MODULE_HEADER,
    PHP_VARION_HTTP1_EXTNAME,
    varion_http1_functions,
    PHP_MINIT(varion_http1),
    NULL,
    NULL,
    NULL,
    PHP_MINFO(varion_http1),
    PHP_VARION_HTTP1_VERSION,
    STANDARD_MODULE_PROPERTIES
};

#ifdef COMPILE_DL_VARION_HTTP1
# ifdef ZTS
ZEND_TSRMLS_CACHE_DEFINE()
# endif
ZEND_GET_MODULE(varion_http1)
#endif
