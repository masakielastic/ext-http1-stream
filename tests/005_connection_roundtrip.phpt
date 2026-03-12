--TEST--
Varion Http1 Connection supports connect/read/write/timeout/blocking over php_stream
--SKIPIF--
<?php
if (!extension_loaded('varion_http1')) {
    echo 'skip extension not loaded';
    return;
}

$probe = @stream_socket_server('tcp://127.0.0.1:0', $errno, $errstr);
if ($probe === false) {
    echo 'skip loopback socket is unavailable in this environment';
    return;
}

fclose($probe);
?>
--FILE--
<?php
$server = @stream_socket_server('tcp://127.0.0.1:0', $errno, $errstr);
if ($server === false) {
    echo "server setup failed\n";
    return;
}

$listen = stream_socket_get_name($server, false);
$conn = Varion\Http1\Connection::connect('tcp://' . $listen, 1.5);
$peer = stream_socket_accept($server, 1);
if ($peer === false) {
    echo "accept failed\n";
    fclose($server);
    return;
}

var_dump($conn->isOpen());
var_dump($conn->isBlocking());
var_dump($conn->getTimeout());

var_dump($conn->write('ping'));
var_dump(fread($peer, 4));
fwrite($peer, 'pong');
var_dump($conn->read(4));

$meta = $conn->getMetaData();
var_dump(is_array($meta));
var_dump(array_key_exists('timed_out', $meta));

$conn->setBlocking(false);
var_dump($conn->isBlocking());
$conn->setBlocking(true);
$conn->setTimeout(0.75);
var_dump($conn->getTimeout());

$conn->close();
var_dump($conn->isOpen());

fclose($peer);
fclose($server);
?>
--EXPECT--
bool(true)
bool(true)
float(1.5)
int(4)
string(4) "ping"
string(4) "pong"
bool(true)
bool(true)
bool(false)
float(0.75)
bool(false)
