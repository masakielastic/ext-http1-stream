--TEST--
Varion Http1 Response::toString serializes status line, headers, and body
--SKIPIF--
<?php
if (!extension_loaded('varion_http1')) {
    echo 'skip extension not loaded';
}
?>
--FILE--
<?php
$response = new Varion\Http1\Response(
    201,
    'Created',
    '1.1',
    [
        'Content-Type' => 'text/plain',
        'Content-Length' => '5',
    ],
    'hello'
);

echo bin2hex($response->toString()), PHP_EOL;
?>
--EXPECT--
485454502f312e312032303120437265617465640d0a436f6e74656e742d547970653a20746578742f706c61696e0d0a436f6e74656e742d4c656e6774683a20350d0a0d0a68656c6c6f
