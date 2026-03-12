--TEST--
Varion Http1 Server::handleOnce decodes chunked request body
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

$listenAddress = $server->getListenAddress();
$client = @stream_socket_client('tcp://' . $listenAddress, $errno, $errstr, 1);
if ($client === false) {
    echo "client connect failed\n";
    $server->close();
    return;
}

fwrite(
    $client,
    "POST /chunk HTTP/1.1\r\nHost: local\r\nTransfer-Encoding: chunked\r\n\r\n5\r\nhello\r\n6\r\n world\r\n0\r\n\r\n"
);

$handled = $server->handleOnce(function (Varion\Http1\Request $request) {
    var_dump($request->getMethod());
    var_dump($request->getTarget());
    var_dump($request->getBody());
    return new Varion\Http1\Response(
        200,
        'OK',
        '1.1',
        ['Content-Length' => '2', 'Content-Type' => 'text/plain'],
        'ok'
    );
}, 1.0);

var_dump($handled);
$raw = stream_get_contents($client);
var_dump(str_starts_with($raw, "HTTP/1.1 200 OK\r\n"));
var_dump(str_ends_with($raw, "\r\n\r\nok"));

fclose($client);
$server->close();
?>
--EXPECT--
string(4) "POST"
string(6) "/chunk"
string(11) "hello world"
bool(true)
bool(true)
bool(true)
