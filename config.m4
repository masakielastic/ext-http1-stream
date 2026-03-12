PHP_ARG_ENABLE([varion_http1],
  [whether to enable varion_http1 support],
  [AS_HELP_STRING([--enable-varion_http1], [Enable Varion HTTP/1 extension])],
  [no])

if test "$PHP_VARION_HTTP1" != "no"; then
  PHP_NEW_EXTENSION([varion_http1], [
    varion_http1.c
    src/exception.c
    src/http/parser.c
    src/http/serializer.c
    src/object/request.c
    src/object/response.c
    src/object/connection.c
    src/object/client.c
    src/object/server.c
  ], [$ext_shared])
fi
