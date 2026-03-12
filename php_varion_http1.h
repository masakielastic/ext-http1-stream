#ifndef PHP_VARION_HTTP1_H
#define PHP_VARION_HTTP1_H

#define PHP_VARION_HTTP1_EXTNAME "varion_http1"
#define PHP_VARION_HTTP1_VERSION "0.1.0-dev"

#ifdef HAVE_CONFIG_H
# include "config.h"
#endif

#include "php.h"

extern zend_module_entry varion_http1_module_entry;
#define phpext_varion_http1_ptr &varion_http1_module_entry

int varion_http1_register_exception_classes(INIT_FUNC_ARGS);
int varion_http1_register_request_class(INIT_FUNC_ARGS);
int varion_http1_register_response_class(INIT_FUNC_ARGS);
int varion_http1_register_connection_class(INIT_FUNC_ARGS);
int varion_http1_register_client_class(INIT_FUNC_ARGS);
int varion_http1_register_server_class(INIT_FUNC_ARGS);

#endif /* PHP_VARION_HTTP1_H */
