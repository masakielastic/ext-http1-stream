# Varion HTTP/1 Extension Plan

## Goal
Build a learning-oriented PHP extension (`Varion\\Http1`) that provides a minimal HTTP/1.1 client/server foundation with clear separation between HTTP message processing and stream I/O.

## Design Priorities
1. Clarity and separable responsibilities over performance.
2. Incremental delivery (small, testable milestones).
3. Zend object lifecycle correctness (allocation/free/error handling).
4. Future-friendly structure for non-blocking/event-loop evolution.

## Phases

### Phase 0: Extension Skeleton (current)
- Create build and module files:
  - `config.m4`
  - `php_varion_http1.h`
  - `varion_http1.c`
- Register internal classes:
  - `Varion\\Http1\\Request`
  - `Varion\\Http1\\Response`
  - `Varion\\Http1\\Connection`
  - `Varion\\Http1\\Client`
  - `Varion\\Http1\\Server`
- Register exception hierarchy:
  - `Varion\\Http1\\Exception\\Http1Exception`
  - `Varion\\Http1\\Exception\\ParseException`
  - `Varion\\Http1\\Exception\\IoException`
- Implement per-class `zend_object` create/free handlers.

### Phase 1: HTTP Core (Sans-I/O style boundaries)
- Add request/response parser + serializer modules.
- Keep parser independent from socket/stream calls.
- Add PHPT tests for pure message parsing/serialization.

### Phase 2: Connection Layer
- Wrap `php_stream*` in `Connection`.
- Implement read/write/close/timeout/blocking controls.
- Normalize stream errors into extension exceptions.

### Phase 3: Server MVP
- `Server::listen()`, `Server::accept()`, `Server::handleOnce(callable)`.
- Single request per connection (no keep-alive yet).
- Round-trip integration PHPT tests.

### Phase 4: Client MVP
- `Client::request(method, url, headers, body): Response`.
- Synchronous HTTP/1.1 request/response path using `Connection`.

### Phase 5: Core HTTP/1.1 Features
- Keep-alive.
- Chunked transfer encoding (decode first, then encode).
- Header/body size guardrails.

### Phase 6: Future Evolution
- Introduce transport vtable to detach parser and I/O from sync-only assumptions.
- Convert parser into explicit state machine for partial reads.
- Add abstraction points for poll/select/event-loop integration.

## MVP Definition
MVP is complete when:
1. Extension builds and loads in PHP 8.3+.
2. Server can accept one request and return a response.
3. Client can send one request and receive one response.
4. Request/response parser+serializer pass PHPT tests.
5. No obvious leaks/crashes in debug runs.
