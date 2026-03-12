--TEST--
Varion Http1 Request::fromString decodes chunked request body
--SKIPIF--
<?php
if (!extension_loaded('varion_http1')) {
    echo 'skip extension not loaded';
}
?>
--FILE--
<?php
$raw = "POST /chunk HTTP/1.1\r\nHost: example.test\r\nTransfer-Encoding: chunked\r\n\r\n4\r\nWiki\r\n5\r\npedia\r\n0\r\n\r\n";
$request = Varion\Http1\Request::fromString($raw);

var_dump($request->getMethod());
var_dump($request->getTarget());
var_dump($request->getVersion());
var_dump($request->getHeaders());
var_dump($request->getBody());

try {
    Varion\Http1\Request::fromString(
        "POST /bad HTTP/1.1\r\nHost: example.test\r\nTransfer-Encoding: chunked\r\n\r\nZ\r\nabc\r\n0\r\n\r\n"
    );
} catch (Varion\Http1\Exception\ParseException $e) {
    var_dump($e::class);
}
?>
--EXPECT--
string(4) "POST"
string(6) "/chunk"
string(3) "1.1"
array(2) {
  ["Host"]=>
  string(12) "example.test"
  ["Transfer-Encoding"]=>
  string(7) "chunked"
}
string(9) "Wikipedia"
string(37) "Varion\Http1\Exception\ParseException"
