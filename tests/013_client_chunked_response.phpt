--TEST--
Varion Http1 Client::request decodes chunked response body
--SKIPIF--
<?php
if (!extension_loaded('varion_http1')) {
    echo 'skip extension not loaded';
    return;
}
if (!function_exists('proc_open')) {
    echo 'skip proc_open is unavailable';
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
$serverCode = <<<'PHP'
$server = stream_socket_server('tcp://127.0.0.1:0', $errno, $errstr);
if ($server === false) {
    fwrite(STDERR, "server setup failed\n");
    exit(1);
}
echo stream_socket_get_name($server, false), "\n";
fflush(STDOUT);

$client = stream_socket_accept($server, 5);
if ($client === false) {
    fwrite(STDERR, "accept failed\n");
    fclose($server);
    exit(2);
}

$raw = '';
while (!str_contains($raw, "\r\n\r\n")) {
    $chunk = fread($client, 4096);
    if ($chunk === '' || $chunk === false) {
        break;
    }
    $raw .= $chunk;
}

fwrite(
    $client,
    "HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n5\r\nhello\r\n6\r\n world\r\n0\r\n\r\n"
);
fflush($client);
sleep(1);
fclose($client);
fclose($server);
PHP;

$cmd = PHP_BINARY . ' -n -r ' . escapeshellarg($serverCode);
$descriptors = [
    0 => ['pipe', 'r'],
    1 => ['pipe', 'w'],
    2 => ['pipe', 'w'],
];
$proc = proc_open($cmd, $descriptors, $pipes);
if (!is_resource($proc)) {
    echo "proc_open failed\n";
    return;
}
fclose($pipes[0]);

$listen = trim((string) fgets($pipes[1]));
if ($listen === '') {
    echo "bootstrap failed\n";
    $stderr = stream_get_contents($pipes[2]);
    fclose($pipes[1]);
    fclose($pipes[2]);
    proc_close($proc);
    echo $stderr;
    return;
}

$client = new Varion\Http1\Client(0.5);
$response = $client->request('GET', 'http://' . $listen . '/');

var_dump($response->getStatusCode());
var_dump($response->getHeaders());
var_dump($response->getBody());

$stderr = stream_get_contents($pipes[2]);
fclose($pipes[1]);
fclose($pipes[2]);
proc_close($proc);
if ($stderr !== '') {
    echo $stderr;
}
?>
--EXPECT--
int(200)
array(1) {
  ["Transfer-Encoding"]=>
  string(7) "chunked"
}
string(11) "hello world"
