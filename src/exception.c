#ifdef HAVE_CONFIG_H
# include "config.h"
#endif

#include "php.h"
#include "Zend/zend_exceptions.h"
#include "src/exception.h"

zend_class_entry *varion_http1_exception_ce = NULL;
zend_class_entry *varion_http1_parse_exception_ce = NULL;
zend_class_entry *varion_http1_io_exception_ce = NULL;

int varion_http1_register_exception_classes(INIT_FUNC_ARGS)
{
    zend_class_entry ce;

    INIT_NS_CLASS_ENTRY(ce, "Varion\\Http1\\Exception", "Http1Exception", NULL);
    varion_http1_exception_ce = zend_register_internal_class_ex(&ce, zend_ce_exception);

    INIT_NS_CLASS_ENTRY(ce, "Varion\\Http1\\Exception", "ParseException", NULL);
    varion_http1_parse_exception_ce = zend_register_internal_class_ex(&ce, varion_http1_exception_ce);

    INIT_NS_CLASS_ENTRY(ce, "Varion\\Http1\\Exception", "IoException", NULL);
    varion_http1_io_exception_ce = zend_register_internal_class_ex(&ce, varion_http1_exception_ce);

    return SUCCESS;
}
