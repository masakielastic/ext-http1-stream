--TEST--
Varion Http1 default object state
--SKIPIF--
<?php
if (!extension_loaded('varion_http1')) {
    echo 'skip extension not loaded';
}
?>
--FILE--
<?php
$request = new Varion\Http1\Request();
var_dump($request->getMethod());
var_dump($request->getTarget());
var_dump($request->getVersion());
var_dump($request->getHeaders());
var_dump($request->getBody());

$response = new Varion\Http1\Response();
var_dump($response->getStatusCode());
var_dump($response->getReasonPhrase());
var_dump($response->getVersion());
var_dump($response->getHeaders());
var_dump($response->getBody());

$connection = new Varion\Http1\Connection();
var_dump($connection->isOpen());

$client = new Varion\Http1\Client();
var_dump($client->getTimeout());

$server = new Varion\Http1\Server();
var_dump($server->getAddress());
var_dump($server->getPort());
var_dump($server->getBacklog());
?>
--EXPECT--
string(3) "GET"
string(1) "/"
string(3) "1.1"
array(0) {
}
string(0) ""
int(200)
string(2) "OK"
string(3) "1.1"
array(0) {
}
string(0) ""
bool(false)
float(5)
string(9) "127.0.0.1"
int(8080)
int(128)
