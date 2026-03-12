--TEST--
Varion Http1 Server enforces listening preconditions
--SKIPIF--
<?php
if (!extension_loaded('varion_http1')) {
    echo 'skip extension not loaded';
}
?>
--FILE--
<?php
$server = new Varion\Http1\Server();

var_dump($server->isListening());
var_dump($server->getListenAddress());

try {
    $server->accept(0.1);
} catch (Varion\Http1\Exception\IoException $e) {
    var_dump($e::class);
}

try {
    $server->handleOnce(function (Varion\Http1\Request $request) {
        return new Varion\Http1\Response(200, 'OK', '1.1', ['Content-Length' => '0'], '');
    }, 0.1);
} catch (Varion\Http1\Exception\IoException $e) {
    var_dump($e::class);
}
?>
--EXPECT--
bool(false)
NULL
string(34) "Varion\Http1\Exception\IoException"
string(34) "Varion\Http1\Exception\IoException"
