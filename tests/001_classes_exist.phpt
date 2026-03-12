--TEST--
Varion Http1 classes are registered
--SKIPIF--
<?php
if (!extension_loaded('varion_http1')) {
    echo 'skip extension not loaded';
}
?>
--FILE--
<?php
var_dump(class_exists('Varion\\Http1\\Request'));
var_dump(class_exists('Varion\\Http1\\Response'));
var_dump(class_exists('Varion\\Http1\\Connection'));
var_dump(class_exists('Varion\\Http1\\Client'));
var_dump(class_exists('Varion\\Http1\\Server'));
var_dump(class_exists('Varion\\Http1\\Exception\\Http1Exception'));
var_dump(class_exists('Varion\\Http1\\Exception\\ParseException'));
var_dump(class_exists('Varion\\Http1\\Exception\\IoException'));
?>
--EXPECT--
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
