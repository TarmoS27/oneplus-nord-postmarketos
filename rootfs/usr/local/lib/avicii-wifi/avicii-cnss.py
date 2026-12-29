#!/usr/bin/env python3

import socket
import struct
import subprocess
import hashlib
import time
from pathlib import Path

CLIENT_ID = 0x444D4F4E
MAX_DATA = 6144
BOARD_ID = 0xff

BDF = Path("/run/avicii-persist/bdwlanu.bin")
REGDB = Path("/run/avicii-persist/regdb.bin")

def tlv(tag, data):
    return struct.pack("<BH", tag, len(data)) + data

def u32(value):
    return struct.pack("<I", value)

def find_service():
    output = subprocess.check_output(
        ["qrtr-lookup"], text=True
    )

    for line in output.splitlines():
        f = line.split()
        if len(f) >= 5 and f[:3] == ["69", "1", "0"]:
            return int(f[3]), int(f[4])

    raise RuntimeError("WLAN service not found")

def prepare_file(path, bdf_type):
    data = path.read_bytes()

    print("\nFile:", path)
    print("Size:", len(data))
    print("SHA256:", hashlib.sha256(data).hexdigest())
    print("BDF type:", bdf_type)

    for seg, offset in enumerate(
        range(0, len(data), MAX_DATA)
    ):
        chunk = data[offset:offset + MAX_DATA]
        remaining = len(data) - offset
        end = int(remaining == len(chunk))

        payload = (
            tlv(0x01, b"\x01") +
            tlv(0x10, u32(0)) +
            tlv(0x11, u32(len(data))) +
            tlv(0x12, u32(seg)) +
            tlv(0x13, struct.pack("<H", len(chunk)) + chunk) +
            tlv(0x14, bytes([end])) +
            tlv(0x15, bytes([bdf_type]))
        )

        print(
            "Segment:", seg,
            "Remaining:", remaining,
            "Data:", len(chunk),
            "Payload:", len(payload),
            "End:", end
        )

        assert len(payload) <= 6182

def main():
    address = find_service()
    print("WLAN service:", address)

    sock = socket.socket(
        socket.AF_QIPCRTR,
        socket.SOCK_DGRAM
    )

    try:
        sock.bind((1, 0))
        sock.settimeout(10)

        payload = (
            tlv(0x10, b"\x01") +
            tlv(0x11, b"\x01") +
            tlv(0x12, b"\x01") +
            tlv(0x13, b"\x01") +
            tlv(0x15, u32(CLIENT_ID))
        )

        request = struct.pack(
            "<BHHH", 0, 1, 0x0020, len(payload)
        ) + payload

        sock.sendto(request, address)

        deadline = time.monotonic() + 10

        while True:
            if time.monotonic() >= deadline:
                raise TimeoutError("QMI timeout")
            sock.settimeout(max(
                0.1, deadline - time.monotonic()
            ))

            data, sender = sock.recvfrom(8192)

            if sender != address or len(data) < 7:
                continue

            kind, txn, msg, length = struct.unpack_from(
                "<BHHH", data
            )

            if (kind, txn, msg) != (2, 1, 0x0020):
                continue

            if len(data) != 7 + length:
                raise RuntimeError("Invalid response length")

            print("Registration response:", data.hex(" "))

            pos = 7
            result = None
            status = None

            while pos + 3 <= len(data):
                tag, size = struct.unpack_from(
                    "<BH", data, pos
                )
                pos += 3

                if pos + size > len(data):
                    raise RuntimeError("Invalid TLV")

                value = data[pos:pos + size]
                pos += size

                if tag == 0x02 and size == 4:
                    result, error = struct.unpack("<HH", value)
                    print("QMI result:", result)
                    print("QMI error:", error)

                if tag == 0x10 and size == 8:
                    status = struct.unpack("<Q", value)[0]
                    print("FW status:", hex(status))
                    print("MSA_READY:", bool(status & 4))
                    print("FW_READY:", bool(status & 2))

            if result != 0:
                raise RuntimeError("Registration failed")

            if status is None or not status & 4:
                raise RuntimeError("MSA not ready")

            break

        prepare_file(REGDB, 4)
        prepare_file(BDF, 0)

        print("\nDRY RUN COMPLETE")
        print("No BDF or REGDB data transmitted")

    finally:
        sock.close()

if __name__ == "__main__":
    main()
