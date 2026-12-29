#!/usr/bin/env python3

import socket
import struct
import time
import hashlib
import importlib.util
from pathlib import Path

spec = importlib.util.spec_from_file_location(
    "cnss", Path(__file__).resolve().parent / "avicii-cnss.py"
)
cnss = importlib.util.module_from_spec(spec)
spec.loader.exec_module(cnss)

tlv = cnss.tlv
u32 = cnss.u32

class Client:
    def __init__(self):
        self.address = cnss.find_service()
        self.sock = socket.socket(
            socket.AF_QIPCRTR,
            socket.SOCK_DGRAM
        )
        self.sock.bind((1, 0))
        self.txn = 0
        self.fw_ready = False
        self.msa_ready = False

    def receive(self, deadline):
        while True:
            remaining = deadline - time.monotonic()
            if remaining <= 0:
                raise TimeoutError("QMI timeout")

            self.sock.settimeout(remaining)
            data, sender = self.sock.recvfrom(8192)

            if sender != self.address or len(data) < 7:
                continue

            kind, txn, msg, length = struct.unpack_from(
                "<BHHH", data
            )

            if len(data) != length + 7:
                raise RuntimeError("Invalid QMI length")

            fields = {}
            pos = 7

            while pos < len(data):
                if pos + 3 > len(data):
                    raise RuntimeError("Invalid TLV header")

                tag, size = struct.unpack_from(
                    "<BH", data, pos
                )
                pos += 3

                if pos + size > len(data):
                    raise RuntimeError("Invalid TLV size")

                fields[tag] = data[pos:pos + size]
                pos += size

            if kind == 4:
                print(
                    "INDICATION:", hex(msg),
                    data.hex(" "), flush=True
                )

                if msg == 0x0021:
                    self.fw_ready = True

                if msg == 0x002b:
                    self.msa_ready = True

            return kind, txn, msg, fields

    def request(self, msg, payload=b""):
        self.txn += 1
        txn = self.txn

        packet = struct.pack(
            "<BHHH", 0, txn, msg, len(payload)
        ) + payload

        self.sock.sendto(packet, self.address)
        deadline = time.monotonic() + 10

        while True:
            kind, rx_txn, rx_msg, fields = (
                self.receive(deadline)
            )

            if (kind, rx_txn, rx_msg) != (2, txn, msg):
                continue

            result, error = struct.unpack(
                "<HH", fields[0x02]
            )

            print(
                f"QMI {msg:#06x}: "
                f"result={result} error={error}",
                flush=True
            )

            if result != 0 or error != 0:
                raise RuntimeError(
                    f"QMI failure: {msg:#06x}, "
                    f"result={result}, error={error}"
                )

            return fields

    def download(self, path, bdf_type):
        data = path.read_bytes()

        print("\nFILE:", path)
        print("SIZE:", len(data))
        print("SHA256:", hashlib.sha256(data).hexdigest())

        for seg, offset in enumerate(
            range(0, len(data), 6144)
        ):
            chunk = data[offset:offset + 6144]
            end = int(offset + len(chunk) == len(data))

            payload = (
                tlv(0x01, b"\x01") +
                tlv(0x10, u32(0)) +
                tlv(0x11, u32(len(data))) +
                tlv(0x12, u32(seg)) +
                tlv(
                    0x13,
                    struct.pack("<H", len(chunk)) + chunk
                ) +
                tlv(0x14, bytes([end])) +
                tlv(0x15, bytes([bdf_type]))
            )

            assert len(payload) <= 6182

            print(
                f"Sending segment {seg}, "
                f"bytes={len(chunk)}, end={end}",
                flush=True
            )

            self.request(0x0025, payload)

        print("DOWNLOAD COMPLETE:", path, flush=True)

def main():
    c = Client()

    try:
        print("WLAN service:", c.address)

        print("\n=== REGISTER ===")

        fields = c.request(
            0x0020,
            tlv(0x10, b"\x01") +
            tlv(0x11, b"\x01") +
            tlv(0x12, b"\x01") +
            tlv(0x13, b"\x01") +
            tlv(0x15, u32(cnss.CLIENT_ID))
        )

        status = struct.unpack(
            "<Q", fields[0x10]
        )[0]

        print("FW status:", hex(status))

        if status & 2:
            print("Firmware already ready")
            return

        if not status & 4 and not c.msa_ready:
            raise RuntimeError("MSA not ready")

        print("\n=== CAPABILITY ===")

        fields = c.request(0x0024)

        chip = struct.unpack(
            "<I", fields[0x10][:4]
        )[0]

        print("Chip ID:", hex(chip))

        if chip != 0x4320:
            raise RuntimeError("Unexpected chip ID")

        print("\n=== REGDB ===")
        c.download(cnss.REGDB, 4)

        print("\n=== BDF ===")
        c.download(cnss.BDF, 0)

        print("\n=== CAL REPORT ===")
        c.request(
            0x0026,
            tlv(0x01, b"\x00") +
            tlv(0x11, b"\x00")
        )

        print("\n=== WAITING FOR FW_READY ===")

        deadline = time.monotonic() + 60

        while not c.fw_ready:
            try:
                c.receive(deadline)
            except TimeoutError:
                break

        print("FW_READY:", c.fw_ready)

    finally:
        c.sock.close()

if __name__ == "__main__":
    main()
