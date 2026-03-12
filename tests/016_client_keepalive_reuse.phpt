--TEST--
Varion Http1 Client reuses one keep-alive connection for consecutive requests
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

for ($i = 0; $i < 2; $i++) {
    $raw = '';
    while (!str_contains($raw, "\r\n\r\n")) {
        $chunk = fread($client, 4096);
        if ($chunk === '' || $chunk === false) {
            break;
        }
        $raw .= $chunk;
    }

    if ($i === 0) {
        fwrite($client, "HTTP/1.1 200 OK\r\nContent-Length: 3\r\nConnection: keep-alive\r\n\r\none");
    } else {
        fwrite($client, "HTTP/1.1 200 OK\r\nContent-Length: 3\r\nConnection: close\r\n\r\ntwo");
    }
    fflush($client);
}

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

$client = new Varion\Http1\Client(1.0);
$client->setKeepAlive(true);
var_dump($client->isKeepAlive());

$r1 = $client->request('GET', 'http://' . $listen . '/one');
$r2 = $client->request('GET', 'http://' . $listen . '/two');

var_dump($r1->getStatusCode());
var_dump($r1->getBody());
var_dump($r2->getStatusCode());
var_dump($r2->getBody());

$client->close();
var_dump($client->isKeepAlive());

$stderr = stream_get_contents($pipes[2]);
fclose($pipes[1]);
fclose($pipes[2]);
proc_close($proc);
if ($stderr !== '') {
    echo $stderr;
}
?>
--EXPECT--
bool(true)
int(200)
string(3) "one"
int(200)
string(3) "two"
bool(true)
