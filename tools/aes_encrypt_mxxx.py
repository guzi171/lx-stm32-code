#!/usr/bin/env python3
"""
AES-256-CBC 固件加密打包工具（与课程《STM32串口ISP及文件加密工具》及 Bootloader AES.c 100% 字节级兼容）

封装格式（加密前明文布局，按 16 字节分组 CBC 连续加密）：
  [0..3]   : 4 字节小端自定义信息长度（固定 8）
  [4..11]  : 8 字节自定义信息字符串（如 "OTA_V2.0"）
  [12..15] : 4 字节小端原始 .bin 明文长度（AppSize）
  [16..]   : 原始 .bin 数据，不足 16 字节整数倍末尾用 0xFF 填充
"""
import argparse
import os
import struct
from Crypto.Cipher import AES

DEFAULT_IV = b"1212121212121212"                     # 16 bytes
DEFAULT_KEY = b"12121212121212121212121212121212"    # 32 bytes (AES-256)


def encrypt_firmware(bin_path: str, out_path: str, tag: str = "OTA_V2.0") -> None:
    with open(bin_path, "rb") as f:
        raw = f.read()

    tag_bytes = tag.encode("ascii")[:8].ljust(8, b" ")
    header = struct.pack("<I", len(tag_bytes)) + tag_bytes + struct.pack("<I", len(raw))
    assert len(header) == 16

    pad_len = (16 - (len(raw) % 16)) % 16
    plaintext = header + raw + (b"\xFF" * pad_len)

    cipher = AES.new(DEFAULT_KEY, AES.MODE_CBC, DEFAULT_IV)
    ciphertext = cipher.encrypt(plaintext)

    # 立即自检解密，确保与 Bootloader 完全一致
    dec = AES.new(DEFAULT_KEY, AES.MODE_CBC, DEFAULT_IV).decrypt(ciphertext)
    assert dec == plaintext, "AES self-check failed!"
    dec_custom_len, dec_tag, dec_app_size = struct.unpack("<I8sI", dec[:16])
    assert dec_custom_len == 8 and dec_app_size == len(raw)

    os.makedirs(os.path.dirname(os.path.abspath(out_path)), exist_ok=True)
    with open(out_path, "wb") as f:
        f.write(ciphertext)

    msp, reset_vec = struct.unpack("<II", raw[:8])
    print(f"[OK] Encrypted: {bin_path} ({len(raw)} B) -> {out_path} ({len(ciphertext)} B)")
    print(f"     Header: customLen={dec_custom_len}, tag='{dec_tag.decode('ascii')}', AppSize={dec_app_size}")
    print(f"     Plaintext APP Vector: MSP=0x{msp:08X}, Reset=0x{reset_vec:08X}")
    print(f"     Ciphertext first 16B: {ciphertext[:16].hex()}")


def main() -> None:
    ap = argparse.ArgumentParser(description="Encrypt STM32 .bin to AES-256-CBC .mxxx")
    ap.add_argument("input_bin", help="Input .bin firmware path")
    ap.add_argument("output_mxxx", help="Output encrypted .mxxx path")
    ap.add_argument("--tag", default="OTA_V2.0", help="8-byte custom ASCII tag")
    args = ap.parse_args()
    encrypt_firmware(args.input_bin, args.output_mxxx, args.tag)


if __name__ == "__main__":
    main()
