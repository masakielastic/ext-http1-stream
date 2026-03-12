#ifndef VARION_HTTP1_EXCEPTION_H
#define VARION_HTTP1_EXCEPTION_H

#include "php.h"

extern zend_class_entry *varion_http1_exception_ce;
extern zend_class_entry *varion_http1_parse_exception_ce;
extern zend_class_entry *varion_http1_io_exception_ce;

int varion_http1_register_exception_classes(INIT_FUNC_ARGS);

#endif /* VARION_HTTP1_EXCEPTION_H */
