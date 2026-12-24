#!/usr/bin/env python3
"""
串口 Ymodem-1K 加密 OTA 上位机发送脚本
用法：python ymodem_ota_send.py COM3 firmware/app_v2_encrypted.mxxx [--trigger] [--listen 5]
"""
import argparse
import os
import struct
import sys
import time
import serial

SOH = 0x01
STX = 0x02
EOT = 0x04
ACK = 0x06
NAK = 0x15
CAN = 0x18
CRC_C = 0x43  # 'C'


def crc16_xmodem(data: bytes) -> int:
    crc = 0
    for b in data:
        crc ^= (b << 8)
        for _ in range(8):
            if crc & 0x8000:
                crc = ((crc << 1) ^ 0x1021) & 0xFFFF
            else:
                crc = (crc << 1) & 0xFFFF
    return crc


def build_packet(seq: int, payload: bytes, use_1k: bool) -> bytes:
    size = 1024 if use_1k else 128
    header = bytes([STX if use_1k else SOH, seq & 0xFF, (~seq) & 0xFF])
    body = payload.ljust(size, b"\x1A" if seq > 0 else b"\x00")
    crc = crc16_xmodem(body)
    return header + body + struct.pack(">H", crc)


def wait_for_byte(ser: serial.Serial, expected: set, timeout: float = 10.0) -> int:
    deadline = time.time() + timeout
    while time.time() < deadline:
        b = ser.read(1)
        if b and b[0] in expected:
            return b[0]
    return -1


def ymodem_send(ser: serial.Serial, file_path: str, send_trigger: bool = False) -> bool:
    filename = os.path.basename(file_path)
    with open(file_path, "rb") as f:
        file_data = f.read()
    file_size = len(file_data)
    print(f"[HOST] File: {filename} ({file_size} bytes)")

    ser.reset_input_buffer()
    if send_trigger:
        print("[HOST] Sending 'U' trigger while waiting for Bootloader 'C'...")
        deadline = time.time() + 10.0
        got_c = False
        while time.time() < deadline:
            ser.write(b"U")
            time.sleep(0.05)
            chunk = ser.read(ser.in_waiting or 1)
            if CRC_C in chunk:
                got_c = True
                break
        if not got_c:
            print("[ERR] Timeout waiting for Bootloader 'C' after trigger!")
            return False
    else:
        print("[HOST] Waiting for Bootloader 'C'...")
        if wait_for_byte(ser, {CRC_C}, timeout=15.0) != CRC_C:
            print("[ERR] Timeout waiting for Bootloader 'C'!")
            return False

    print("[HOST] Received 'C', sending Packet 0 (filename + size)...")
    pkt0_payload = filename.encode("ascii") + b"\x00" + str(file_size).encode("ascii") + b" "
    pkt0 = build_packet(0, pkt0_payload, use_1k=False)
    ser.write(pkt0)

    # Bootloader 收到包 0 后会擦除 Back 扇区（Sector 5 = 128KB，约 1~2 秒），完成后回 ACK + 'C'
    r1 = wait_for_byte(ser, {ACK, NAK, CAN}, timeout=10.0)
    if r1 != ACK:
        print(f"[ERR] Packet 0 failed, resp=0x{r1:02X}")
        return False
    r2 = wait_for_byte(ser, {CRC_C}, timeout=10.0)
    if r2 != CRC_C:
        print(f"[ERR] Expected 'C' after Packet 0 ACK, got 0x{r2:02X}")
        return False

    # 发送全部数据包（1K 帧）
    seq = 1
    offset = 0
    total_pkts = (file_size + 1023) // 1024
    t_start = time.time()
    while offset < file_size:
        chunk = file_data[offset:offset + 1024]
        use_1k = len(chunk) > 128
        pkt = build_packet(seq, chunk, use_1k=use_1k)
        ok = False
        for attempt in range(5):
            ser.write(pkt)
            resp = wait_for_byte(ser, {ACK, NAK, CAN}, timeout=5.0)
            if resp == ACK:
                ok = True
                break
            elif resp == CAN:
                print(f"[ERR] Receiver aborted (CAN) at pkt #{seq}")
                return False
            print(f"[WARN] Pkt #{seq} retry {attempt + 1} (resp=0x{resp & 0xFF:02X})")
        if not ok:
            print(f"[ERR] Failed sending pkt #{seq}")
            return False
        offset += len(chunk)
        print(f"[HOST] Sent pkt {seq}/{total_pkts} ({min(offset, file_size)}/{file_size} B) -> ACK")
        seq = (seq + 1) & 0xFF

    # 发送 EOT
    ser.write(bytes([EOT]))
    resp = wait_for_byte(ser, {ACK, NAK}, timeout=5.0)
    if resp == NAK:
        ser.write(bytes([EOT]))
        resp = wait_for_byte(ser, {ACK}, timeout=5.0)
    if resp != ACK:
        print(f"[ERR] EOT not ACKed (resp=0x{resp & 0xFF:02X})")
        return False
    print("[HOST] EOT -> ACK")

    # 等待接收端发 'C' 请求结束空包
    wait_for_byte(ser, {CRC_C}, timeout=5.0)
    end_pkt = build_packet(0, b"", use_1k=False)
    ser.write(end_pkt)
    resp = wait_for_byte(ser, {ACK}, timeout=5.0)
    if resp != ACK:
        print(f"[ERR] Final empty packet not ACKed (resp=0x{resp & 0xFF:02X})")
        return False

    elapsed = time.time() - t_start
    print(f"[OK] Ymodem transfer complete in {elapsed:.2f}s! Bootloader is decrypting & jumping to APP...")
    return True


def main() -> None:
    ap = argparse.ArgumentParser(description="Ymodem-1K encrypted OTA sender")
    ap.add_argument("port", help="Serial port, e.g. COM3")
    ap.add_argument("file", help="Encrypted .mxxx file path")
    ap.add_argument("--baud", type=int, default=115200)
    ap.add_argument("--trigger", action="store_true", help="Send 'U' to enter Bootloader OTA mode")
    ap.add_argument("--listen", type=float, default=5.0, help="Seconds to listen for new APP UART output after OTA")
    args = ap.parse_args()

    with serial.Serial(args.port, args.baud, timeout=0.2) as ser:
        ok = ymodem_send(ser, args.file, send_trigger=args.trigger)
        if not ok:
            sys.exit(1)
        if args.listen > 0:
            print(f"\n--- Listening to {args.port} for {args.listen:.1f}s (expecting upgraded APP) ---")
            t0 = time.time()
            while time.time() - t0 < args.listen:
                line = ser.readline()
                if line:
                    sys.stdout.write(line.decode("utf-8", errors="replace"))
                    sys.stdout.flush()


if __name__ == "__main__":
    main()
