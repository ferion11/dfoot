#!/usr/bin/env python3
"""Virtual mouse for the end-to-end tests (wlr-virtual-pointer-unstable-v1).

Reads commands from stdin, one per line, until EOF:
  move <x> <y>         absolute position, in a 1280x720 output
  down|up left|right   press, or release, a button
"""

import os
import socket
import struct
import sys
import time

WIDTH, HEIGHT = 1280, 720
BUTTONS = {"left": 0x110, "right": 0x111}
DISPLAY, REGISTRY, CALLBACK, MANAGER, POINTER = 1, 2, 3, 4, 5
MANAGER_INTERFACE = "zwlr_virtual_pointer_manager_v1"

sock = socket.socket(socket.AF_UNIX)


def send(obj: int, opcode: int, payload: bytes = b"") -> None:
    sock.sendall(struct.pack("=II", obj, (8 + len(payload)) << 16 | opcode) + payload)


def string(value: str) -> bytes:
    data = value.encode() + b"\0"
    return struct.pack("=I", len(data)) + data + b"\0" * (-len(data) % 4)


def receive(size: int) -> bytes:
    data = b""
    while len(data) < size:
        chunk = sock.recv(size - len(data))
        if not chunk:
            sys.exit("the compositor closed the connection")
        data += chunk
    return data


def connect() -> None:
    sock.connect(os.path.join(os.environ["XDG_RUNTIME_DIR"], os.environ["WAYLAND_DISPLAY"]))
    send(DISPLAY, 1, struct.pack("=I", REGISTRY))
    send(DISPLAY, 0, struct.pack("=I", CALLBACK))

    name = None
    while True:
        obj, header = struct.unpack("=II", receive(8))
        event = receive((header >> 16) - 8)
        if obj == CALLBACK:
            break
        if obj == REGISTRY and header & 0xFFFF == 0:
            number, length = struct.unpack_from("=II", event)
            if event[8 : 8 + length - 1].decode() == MANAGER_INTERFACE:
                name = number

    if name is None:
        sys.exit(f"the compositor does not have {MANAGER_INTERFACE}")
    bind = struct.pack("=I", name) + string(MANAGER_INTERFACE) + struct.pack("=II", 1, MANAGER)
    send(REGISTRY, 0, bind)
    send(MANAGER, 0, struct.pack("=II", 0, POINTER))


def main() -> None:
    connect()
    for line in sys.stdin:
        command, *args = line.split()
        now = time.monotonic_ns() // 1_000_000 & 0xFFFFFFFF
        if command == "move":
            x, y = map(int, args)
            send(POINTER, 1, struct.pack("=IIIII", now, x, y, WIDTH, HEIGHT))
        else:
            pressed = {"down": 1, "up": 0}[command]
            send(POINTER, 2, struct.pack("=III", now, BUTTONS[args[0]], pressed))
        send(POINTER, 4)


main()
