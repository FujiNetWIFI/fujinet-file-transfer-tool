#!/usr/bin/env python3
"""A server for the terminal test: a banner, then every line said back."""
import socket

srv = socket.socket()
srv.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
srv.bind(("127.0.0.1", 2323))
srv.listen(1)
while True:
    conn = srv.accept()[0]
    conn.sendall(b"Welcome to the rig.\r\nSay something: ")
    buf = b""
    try:
        while True:
            data = conn.recv(256)
            if not data:
                break
            buf += data
            while b"\r" in buf or b"\n" in buf or b"\x9b" in buf:
                for sep in (b"\r", b"\n", b"\x9b"):
                    if sep in buf:
                        line, buf = buf.split(sep, 1)
                        break
                conn.sendall(b"\r\nYou said: " + line + b"\r\n> ")
    except OSError:
        pass
    conn.close()
