--TEST--
Varion Http1 Client validates timeout and URL scheme
--SKIPIF--
<?php
if (!extension_loaded('varion_http1')) {
    echo 'skip extension not loaded';
}
?>
--FILE--
<?php
$client = new Varion\Http1\Client();
var_dump($client->getTimeout());
$client->setTimeout(1.25);
var_dump($client->getTimeout());

try {
    $client->request('GET', 'not-a-url');
} catch (Varion\Http1\Exception\ParseException $e) {
    var_dump($e::class);
}

try {
    $client->request('GET', 'https://example.com/');
} catch (Varion\Http1\Exception\ParseException $e) {
    var_dump($e::class);
}

try {
    $client->setTimeout(-1.0);
} catch (ValueError $e) {
    var_dump($e::class);
}
?>
--EXPECT--
float(5)
float(1.25)
string(37) "Varion\Http1\Exception\ParseException"
string(37) "Varion\Http1\Exception\ParseException"
string(10) "ValueError"
