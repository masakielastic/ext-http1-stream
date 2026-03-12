--TEST--
Varion Http1 Connection normalizes stream operation failures into IoException
--SKIPIF--
<?php
if (!extension_loaded('varion_http1')) {
    echo 'skip extension not loaded';
}
?>
--FILE--
<?php
$conn = new Varion\Http1\Connection();

try {
    $conn->read(1);
} catch (Varion\Http1\Exception\IoException $e) {
    var_dump($e::class);
}

try {
    $conn->write('x');
} catch (Varion\Http1\Exception\IoException $e) {
    var_dump($e::class);
}

try {
    $conn->setTimeout(1.0);
} catch (Varion\Http1\Exception\IoException $e) {
    var_dump($e::class);
}

try {
    $conn->setBlocking(true);
} catch (Varion\Http1\Exception\IoException $e) {
    var_dump($e::class);
}

try {
    @Varion\Http1\Connection::connect('invalid://');
} catch (Varion\Http1\Exception\IoException $e) {
    var_dump($e::class);
}
?>
--EXPECT--
string(34) "Varion\Http1\Exception\IoException"
string(34) "Varion\Http1\Exception\IoException"
string(34) "Varion\Http1\Exception\IoException"
string(34) "Varion\Http1\Exception\IoException"
string(34) "Varion\Http1\Exception\IoException"
