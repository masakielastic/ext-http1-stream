--TEST--
Varion Http1 Response::toString encodes body with chunked transfer
--SKIPIF--
<?php
if (!extension_loaded('varion_http1')) {
    echo 'skip extension not loaded';
}
?>
--FILE--
<?php
$response = new Varion\Http1\Response(
    200,
    'OK',
    '1.1',
    [
        'Transfer-Encoding' => 'chunked',
        'Content-Length' => '999',
    ],
    'hello'
);

echo bin2hex($response->toString()), PHP_EOL;
?>
--EXPECT--
485454502f312e3120323030204f4b0d0a5472616e736665722d456e636f64696e673a206368756e6b65640d0a0d0a350d0a68656c6c6f0d0a300d0a0d0a
