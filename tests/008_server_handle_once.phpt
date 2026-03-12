--TEST--
Varion Http1 Server::handleOnce handles one HTTP request and writes response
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
$server = new Varion\Http1\Server('127.0.0.1', 0, 16);
$server->listen();

var_dump($server->isListening());
$listenAddress = $server->getListenAddress();
var_dump(is_string($listenAddress));

$client = @stream_socket_client('tcp://' . $listenAddress, $errno, $errstr, 1);
if ($client === false) {
    echo "client connect failed\n";
    $server->close();
    return;
}

fwrite($client, "GET /demo HTTP/1.1\r\nHost: local\r\n\r\n");

$handled = $server->handleOnce(function (Varion\Http1\Request $request) {
    var_dump($request->getMethod());
    var_dump($request->getTarget());
    return new Varion\Http1\Response(
        200,
        'OK',
        '1.1',
        ['Content-Length' => '5', 'Content-Type' => 'text/plain'],
        'hello'
    );
}, 1.0);

var_dump($handled);

$raw = stream_get_contents($client);
fclose($client);

var_dump(str_starts_with($raw, "HTTP/1.1 200 OK\r\n"));
var_dump(str_ends_with($raw, "\r\n\r\nhello"));

$server->close();
var_dump($server->isListening());
?>
--EXPECT--
bool(true)
bool(true)
string(3) "GET"
string(5) "/demo"
bool(true)
bool(true)
bool(true)
bool(false)
