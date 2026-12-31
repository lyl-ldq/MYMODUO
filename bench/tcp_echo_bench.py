#!/usr/bin/env python3
"""Small single-connection TCP Echo latency/throughput probe."""

import argparse
import socket
import statistics
import time


def recv_exact(sock: socket.socket, size: int) -> bytes:
    chunks = bytearray(size)
    view = memoryview(chunks)
    received = 0
    while received < size:
        count = sock.recv_into(view[received:])
        if count == 0:
            raise ConnectionError("server closed before echo completed")
        received += count
    return bytes(chunks)


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--host", default="127.0.0.1")
    parser.add_argument("--port", type=int, default=8888)
    parser.add_argument("--messages", type=int, default=1000)
    parser.add_argument("--size", type=int, default=1024, help="payload bytes per message")
    parser.add_argument("--warmup", type=int, default=100)
    args = parser.parse_args()
    if args.messages < 1 or args.size < 1 or args.warmup < 0:
        parser.error("messages and size must be positive; warmup cannot be negative")

    payload = b"x" * args.size
    latencies = []
    with socket.create_connection((args.host, args.port), timeout=5) as sock:
        sock.settimeout(5)
        for _ in range(args.warmup):
            sock.sendall(payload)
            if recv_exact(sock, args.size) != payload:
                raise RuntimeError("echo payload mismatch during warmup")

        started = time.perf_counter()
        for _ in range(args.messages):
            before = time.perf_counter()
            sock.sendall(payload)
            if recv_exact(sock, args.size) != payload:
                raise RuntimeError("echo payload mismatch")
            latencies.append((time.perf_counter() - before) * 1000)
        elapsed = time.perf_counter() - started

    ordered = sorted(latencies)
    p50 = statistics.median(ordered)
    p99 = ordered[min(len(ordered) - 1, int(len(ordered) * 0.99))]
    mib = args.messages * args.size * 2 / (1024 * 1024)
    print(f"messages={args.messages} payload_bytes={args.size} warmup={args.warmup}")
    print(f"elapsed_s={elapsed:.6f} roundtrips_per_s={args.messages / elapsed:.2f}")
    print(f"echoed_mib_per_s={mib / elapsed:.3f} latency_ms_p50={p50:.4f} latency_ms_p99={p99:.4f}")


if __name__ == "__main__":
    main()
