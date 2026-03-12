--TEST--
Varion Http1 Client keep-alive API toggles and closes safely
--SKIPIF--
<?php
if (!extension_loaded('varion_http1')) {
    echo 'skip extension not loaded';
}
?>
--FILE--
<?php
$client = new Varion\Http1\Client();
var_dump($client->isKeepAlive());

$client->setKeepAlive(true);
var_dump($client->isKeepAlive());

$client->close();
var_dump($client->isKeepAlive());

$client->setKeepAlive(false);
var_dump($client->isKeepAlive());
?>
--EXPECT--
bool(false)
bool(true)
bool(true)
bool(false)
