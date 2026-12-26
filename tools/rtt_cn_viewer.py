#!/usr/bin/env python3
"""
J-Link RTT 中文实时终端（通过 J-Link RTT Viewer 暴露的 127.0.0.1:19021 端口读取并解码中文）
用法：python rtt_cn_viewer.py [--encoding gbk] [--host 127.0.0.1] [--port 19021] [--duration 0]
"""
import argparse
import socket
import sys
import time


def main() -> None:
    ap = argparse.ArgumentParser(description="J-Link RTT Chinese Viewer (via 127.0.0.1:19021)")
    ap.add_argument("--host", default="127.0.0.1")
    ap.add_argument("--port", type=int, default=19021)
    ap.add_argument("--encoding", default="gbk", help="gbk or utf-8")
    ap.add_argument("--duration", type=float, default=0.0, help="0 = run forever until Ctrl+C")
    args = ap.parse_args()

    sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    print(f"[RTT 中文终端] 正在连接 {args.host}:{args.port} (编码={args.encoding})...", flush=True)
    sock = socket.create_connection((args.host, args.port), timeout=5.0)
    sock.settimeout(0.2)
    print("[RTT 中文终端] 已连接！实时接收中...\n", flush=True)

    buf = b""
    t0 = time.time()
    try:
        while True:
            if args.duration > 0 and (time.time() - t0) >= args.duration:
                break
            try:
                chunk = sock.recv(4096)
                if not chunk:
                    break
                buf += chunk
                while b"\n" in buf:
                    line, buf = buf.split(b"\n", 1)
                    text = line.decode(args.encoding, errors="replace")
                    # 去掉 EasyLogger 里终端不支持的 ;22m 控制段，保留干净颜色
                    text = text.replace(";22m", "m")
                    print(text, flush=True)
            except socket.timeout:
                continue
    except KeyboardInterrupt:
        pass
    finally:
        if buf:
            print(buf.decode(args.encoding, errors="replace").replace(";22m", "m"), flush=True)
        sock.close()


if __name__ == "__main__":
    main()
