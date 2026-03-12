--TEST--
Varion Http1 Client::request performs one HTTP/1.1 round trip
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

if (preg_match('/\r\nContent-Length:\s*(\d+)\r\n/i', $raw, $m)) {
    $targetLen = (int)$m[1];
    $pos = strpos($raw, "\r\n\r\n");
    if ($pos !== false) {
        $have = strlen($raw) - ($pos + 4);
        while ($have < $targetLen) {
            $chunk = fread($client, 4096);
            if ($chunk === '' || $chunk === false) {
                break;
            }
            $raw .= $chunk;
            $have += strlen($chunk);
        }
    }
}

$ok = str_starts_with($raw, "POST /submit?x=1 HTTP/1.1\r\n")
    && str_contains($raw, "\r\nHost: ")
    && str_contains($raw, "\r\nConnection: close\r\n")
    && str_ends_with($raw, "\r\n\r\nhello");

if ($ok) {
    fwrite($client, "HTTP/1.1 201 Created\r\nContent-Length: 5\r\nContent-Type: text/plain\r\n\r\nworld");
} else {
    fwrite($client, "HTTP/1.1 400 Bad Request\r\nContent-Length: 3\r\n\r\nbad");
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

$client = new Varion\Http1\Client(1.5);
$response = $client->request(
    'POST',
    'http://' . $listen . '/submit?x=1',
    ['Content-Type' => 'text/plain'],
    'hello'
);

var_dump($response->getStatusCode());
var_dump($response->getReasonPhrase());
var_dump($response->getVersion());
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
int(201)
string(7) "Created"
string(3) "1.1"
array(2) {
  ["Content-Length"]=>
  string(1) "5"
  ["Content-Type"]=>
  string(10) "text/plain"
}
string(5) "world"
