#!/usr/bin/env python3
"""Black-box regression tests for the nonblocking HTTP server (Python 3)."""
import argparse
import hashlib
import os
import socket
import struct
import sys
import time
from contextlib import ExitStack


def require(condition, message):
    if not condition:
        raise AssertionError(message)


class Client:
    def __init__(self, cfg, receive_buffer=None):
        self.sock = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        try:
            self.sock.settimeout(cfg.timeout)
            if receive_buffer is not None:
                self.sock.setsockopt(socket.SOL_SOCKET, socket.SO_RCVBUF, receive_buffer)
            self.sock.connect((cfg.host, cfg.port))
            self.reader = self.sock.makefile('rb')
        except BaseException:
            self.sock.close()
            raise

    def __enter__(self):
        return self

    def __exit__(self, *exc):
        self.reader.close()
        self.sock.close()

    def send(self, data):
        self.sock.sendall(data)

    def response(self):
        line = self.reader.readline(65536)
        require(line.endswith(b'\r\n'), f'Invalid/empty status line: {line!r}')
        fields = line.rstrip(b'\r\n').split(b' ', 2)
        require(len(fields) >= 2 and fields[0].startswith(b'HTTP/'), f'Invalid status line: {line!r}')
        status = int(fields[1])
        headers = {}
        while True:
            line = self.reader.readline(65536)
            require(line.endswith(b'\r\n'), f'Incomplete header: {line!r}')
            if line == b'\r\n':
                break
            name, sep, value = line.partition(b':')
            require(sep, f'Invalid header: {line!r}')
            headers.setdefault(name.strip().lower(), []).append(value.strip())
        require(b'content-length' in headers, 'Missing Content-Length')
        require(len(set(headers[b'content-length'])) == 1, 'Conflicting Content-Length')
        length = int(headers[b'content-length'][0])
        require(length >= 0, 'Negative Content-Length')
        body = self.reader.read(length)
        require(len(body) == length, f'Truncated body: expected {length}, got {len(body)}')
        return status, headers, body

    def expect_eof(self):
        require(self.reader.read(1) == b'', 'Expected connection close, received extra bytes')

    def expect_no_data(self, duration=0.15):
        old = self.sock.gettimeout()
        try:
            self.sock.settimeout(duration)
            try:
                data = self.sock.recv(1, socket.MSG_PEEK)
            except socket.timeout:
                return
            require(False, f'Unexpected data or premature EOF: {data!r}')
        finally:
            self.sock.settimeout(old)


def request(cfg, path=None, keep=False):
    path = cfg.path if path is None else path
    connection = 'keep-alive' if keep else 'close'
    return (f'GET {path} HTTP/1.1\r\nHost: {cfg.host}:{cfg.port}\r\n'
            f'Connection: {connection}\r\n\r\n').encode('ascii')


def check(response, expected_status=200, expected_body=None):
    status, headers, body = response
    require(status == expected_status, f'Expected HTTP {expected_status}, got {status}')
    if expected_body is not None:
        require(body == expected_body, 'Response body differs from baseline')
    return body


def fetch(cfg, path=None, expected_body=None):
    with Client(cfg) as c:
        c.send(request(cfg, path))
        body = check(c.response(), expected_body=expected_body)
        c.expect_eof()
        return body


def test_basic(cfg, baseline):
    fetch(cfg, expected_body=baseline)


def test_idle(cfg, baseline):
    with Client(cfg) as idle:
        # Allow the server to accept A before creating B.
        idle.expect_no_data()
        fetch(cfg, expected_body=baseline)
        # A must still be alive and usable after B completes.
        idle.send(request(cfg))
        check(idle.response(), expected_body=baseline)
        idle.expect_eof()


def test_fragmented(cfg, baseline):
    with ExitStack() as stack:
        clients = [stack.enter_context(Client(cfg)) for _ in range(3)]
        raw = request(cfg)
        cut1 = raw.index(b' ') + 1
        cut2 = raw.index(b'Host:') + 3
        for c in clients:
            c.send(raw[:cut1])  # Incomplete request line
        for c in clients:
            c.expect_no_data(0.08)
            c.send(raw[cut1:cut2])  # Incomplete header
        for c in clients:
            c.expect_no_data(0.08)
        fetch(cfg, expected_body=baseline)  # Another client must not be blocked
        for c in reversed(clients):
            c.send(raw[cut2:])
            check(c.response(), expected_body=baseline)
            c.expect_eof()


def test_keepalive(cfg, baseline):
    with Client(cfg) as c:
        for i in range(10):
            c.send(request(cfg, keep=True))
            check(c.response(), expected_body=baseline)
            if i == 0:
                c.expect_no_data()  # No next request yet: must not close
                fetch(cfg, expected_body=baseline)
        c.send(request(cfg))
        check(c.response(), expected_body=baseline)
        c.expect_eof()


def test_pipeline(cfg, baseline):
    with Client(cfg) as c:
        c.send(request(cfg, keep=True) * 4 + request(cfg))
        for _ in range(5):
            check(c.response(), expected_body=baseline)
        c.expect_eof()


def test_abrupt_disconnect(cfg, baseline):
    # Normal EOF mid-request.
    with Client(cfg) as c:
        c.send(b'GET / HTTP/1.1\r\nHost:')
    # Abortive close (TCP RST), including a request that may trigger a write.
    with Client(cfg) as c:
        c.send(request(cfg))
        c.sock.setsockopt(socket.SOL_SOCKET, socket.SO_LINGER, struct.pack('ii', 1, 0))
    fetch(cfg, expected_body=baseline)


def test_many_clients(cfg, baseline):
    with ExitStack() as stack:
        clients = [stack.enter_context(Client(cfg)) for _ in range(cfg.clients)]
        for c in clients:
            c.send(request(cfg))
        for c in clients:
            check(c.response(), expected_body=baseline)
            c.expect_eof()


def test_slow_reader(cfg, baseline):
    # A small receive window and large response make backpressure likely.
    expected = fetch(cfg, path=cfg.large_path)
    require(len(expected) >= 4 * 1024 * 1024,
            'Use a static file of at least 4 MiB (prefer 16 MiB) for this test')
    with Client(cfg, receive_buffer=32768) as slow:
        slow.send(request(cfg, path=cfg.large_path))
        time.sleep(0.3)  # Do not consume the response yet.
        fetch(cfg, expected_body=baseline)
        actual = check(slow.response())
        require(len(actual) == len(expected), 'Large response length mismatch')
        require(hashlib.sha256(actual).digest() == hashlib.sha256(expected).digest(),
                'Large response SHA-256 mismatch')
        slow.expect_eof()


def test_fd_leak(cfg, baseline):
    directory = f'/proc/{cfg.pid}/fd'
    def count():
        return len(os.listdir(directory))
    time.sleep(0.2)
    before = count()
    for _ in range(50):
        fetch(cfg, expected_body=baseline)
    for _ in range(20):
        with Client(cfg) as c:
            c.send(b'GET / HTTP/1.1\r\nHost:')
    deadline = time.monotonic() + cfg.timeout
    after = count()
    while after > before and time.monotonic() < deadline:
        time.sleep(0.05)
        after = count()
    print(f'       fd before={before}, after={after}')
    require(after <= before, f'Possible fd leak: {before} -> {after}')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--host', default='127.0.0.1')
    parser.add_argument('--port', type=int, default=12000)
    parser.add_argument('--path', default='/', help='Known static URL returning HTTP 200')
    parser.add_argument('--timeout', type=float, default=3.0, help='Socket timeout in seconds')
    parser.add_argument('--clients', type=int, default=20, help='Simultaneous clients')
    parser.add_argument('--large-path', help='Optional URL of a static file >= 4 MiB')
    parser.add_argument('--pid', type=int, help='Optional Linux server PID for fd leak check')
    cfg = parser.parse_args()
    if cfg.timeout <= 0 or cfg.clients < 2 or not 1 <= cfg.port <= 65535:
        parser.error('Use a positive timeout, at least two clients, and a valid port')
    try:
        baseline = fetch(cfg)
    except Exception as exc:
        print(f'[FAIL] Baseline: {type(exc).__name__}: {exc}')
        print('Check server status, port and --path (must return HTTP 200 with Content-Length).')
        return 1
    tests = [
        ('Basic HTTP / Connection: close', test_basic),
        ('Idle connection does not block another client', test_idle),
        ('Multiple fragmented HTTP requests', test_fragmented),
        ('Keep-Alive / 11 sequential requests', test_keepalive),
        ('HTTP pipelining / 5 requests', test_pipeline),
        ('Early EOF / TCP reset / server survival', test_abrupt_disconnect),
        (f'{cfg.clients} simultaneous connections', test_many_clients),
    ]
    if cfg.large_path:
        tests.append(('Slow reader / large response integrity', test_slow_reader))
    else:
        print('[SKIP] Slow reader: supply --large-path')
    if cfg.pid is not None:
        tests.append(('Linux fd leak regression', test_fd_leak))
    else:
        print('[SKIP] fd leak: supply --pid')
    passed = 0
    for name, test in tests:
        start = time.monotonic()
        try:
            test(cfg, baseline)
        except Exception as exc:
            print(f'[FAIL] {name}: {type(exc).__name__}: {exc}', flush=True)
        else:
            passed += 1
            print(f'[PASS] {name} ({time.monotonic()-start:.2f}s)', flush=True)
    print(f'\nResult: {passed}/{len(tests)} passed')
    return int(passed != len(tests))


if __name__ == '__main__':
    sys.exit(main())
