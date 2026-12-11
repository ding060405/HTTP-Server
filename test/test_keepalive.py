
import socket

HOST = "127.0.0.1"
PORT = 12000
TIMEOUT = 3


def connect():
    return socket.create_connection((HOST, PORT), timeout=TIMEOUT)


def request(path="/", version="1.1", connection=None):
    msg = f"GET {path} HTTP/{version}\r\n"
    msg += "Host: localhost\r\n"

    if connection is not None:
        if isinstance(connection, str):
            connection = [connection]

        for value in connection:
            msg += f"Connection: {value}\r\n"

    msg += "\r\n"
    return msg.encode()


def read_response(f):
    line = f.readline().decode().strip()

    assert line.startswith("HTTP/"), f"Invalid response: {line}"

    status = int(line.split()[1])
    headers = {}

    while True:
        line = f.readline()

        assert line, "Unexpected EOF in headers"

        if line == b"\r\n":
            break

        key, value = line.decode().split(":", 1)
        headers[key.lower()] = value.strip()

    length = int(headers["content-length"])
    body = f.read(length)

    assert len(body) == length, "Incomplete response body"

    return status, headers, body


def check_response(f, expected_status, expected_connection):
    status, headers, body = read_response(f)

    assert status == expected_status, (
        f"Expected {expected_status}, got {status}"
    )

    actual = headers.get("connection", "").lower()

    assert actual == expected_connection, (
        f"Expected {expected_connection}, got {actual}"
    )


def check_closed(f):
    assert f.read(1) == b"", "Connection was not closed"


def exchange(requests, expected, pipeline=False):
    with connect() as s, s.makefile("rb") as f:

        if pipeline:
            s.sendall(b"".join(requests))

            for status, policy in expected:
                check_response(f, status, policy)

        else:
            for req, (status, policy) in zip(requests, expected):
                s.sendall(req)
                check_response(f, status, policy)

        if expected[-1][1] == "close":
            check_closed(f)


def early_disconnect():
    with connect() as s:
        s.sendall(b"GET / HTTP/1.1\r\nHost:")

    # Verify that the server accepts another connection.
    exchange(
        [request(connection="close")],
        [(200, "close")]
    )


def invalid_request():
    with connect() as s, s.makefile("rb") as f:
        s.sendall(
            b"GET / HTTP/1.1\r\n"
            b"Host: localhost\r\n"
            b"Content-Length: abc\r\n\r\n"
        )
        check_closed(f)

    exchange(
        [request(connection="close")],
        [(200, "close")]
    )


KEEP = (200, "keep-alive")
CLOSE = (200, "close")

tests = [
    (
        "HTTP/1.1 default",
        lambda: exchange(
            [request(), request(connection="close")],
            [KEEP, CLOSE]
        )
    ),
    (
        "HTTP/1.1 explicit keep-alive",
        lambda: exchange(
            [request(connection="keep-alive"),
             request(connection="close")],
            [KEEP, CLOSE]
        )
    ),
    (
        "HTTP/1.1 explicit close",
        lambda: exchange(
            [request(connection="close")],
            [CLOSE]
        )
    ),
    (
        "HTTP/1.0 default",
        lambda: exchange(
            [request(version="1.0")],
            [CLOSE]
        )
    ),
    (
        "HTTP/1.0 keep-alive",
        lambda: exchange(
            [request(version="1.0", connection="keep-alive"),
             request(version="1.0", connection="close")],
            [KEEP, CLOSE]
        )
    ),
    (
        "Case insensitive",
        lambda: exchange(
            [request(connection="KeEp-AlIvE"),
             request(connection="CLOSE")],
            [KEEP, CLOSE]
        )
    ),
    (
        "Multiple tokens",
        lambda: exchange(
            [request(connection="keep-alive, close")],
            [CLOSE]
        )
    ),
    (
        "Multiple Connection headers",
        lambda: exchange(
            [request(connection=["close", "keep-alive"])],
            [CLOSE]
        )
    ),
    (
        "Response reset: 200 -> 404 -> 200",
        lambda: exchange(
            [request(),
             request("/not_exist_123.html"),
             request(connection="close")],
            [KEEP, (404, "keep-alive"), CLOSE]
        )
    ),
    (
        "HTTP pipelining",
        lambda: exchange(
            [request(),
             request("/not_exist_123.html"),
             request(connection="close")],
            [KEEP, (404, "keep-alive"), CLOSE],
            pipeline=True
        )
    ),
    (
        "100 requests on one connection",
        lambda: exchange(
            [request()] * 99 + [request(connection="close")],
            [KEEP] * 99 + [CLOSE]
        )
    ),
    (
        "Early client disconnect",
        early_disconnect
    ),
    (
        "Invalid request",
        invalid_request
    )
]


passed = 0

for name, test in tests:
    try:
        test()
        passed += 1
        print(f"[PASS] {name}")

    except Exception as e:
        print(f"[FAIL] {name}: {e}")

print(f"\nResult: {passed}/{len(tests)} passed")
