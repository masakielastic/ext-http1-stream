--TEST--
Varion Http1 Request::fromString parses a basic HTTP/1.1 request
--SKIPIF--
<?php
if (!extension_loaded('varion_http1')) {
    echo 'skip extension not loaded';
}
?>
--FILE--
<?php
$raw = "POST /submit HTTP/1.1\r\nHost: example.test\r\nContent-Type: text/plain\r\n\r\nhello";
$request = Varion\Http1\Request::fromString($raw);

var_dump($request->getMethod());
var_dump($request->getTarget());
var_dump($request->getVersion());
var_dump($request->getHeaders());
var_dump($request->getBody());

try {
    Varion\Http1\Request::fromString("INVALID REQUEST");
} catch (Varion\Http1\Exception\ParseException $e) {
    var_dump($e::class);
}
?>
--EXPECT--
string(4) "POST"
string(7) "/submit"
string(3) "1.1"
array(2) {
  ["Host"]=>
  string(12) "example.test"
  ["Content-Type"]=>
  string(10) "text/plain"
}
string(5) "hello"
string(37) "Varion\Http1\Exception\ParseException"
