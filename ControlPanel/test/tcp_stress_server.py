#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
机械臂上位机本地 TCP 压测服务端（仅使用 Python 标准库）。

协议（与 Qt 上位机一致）：
- 控制帧：12 字节
    'a' 'r' + 4 个 uint16 大端角度（单位 0.1°）+ 1 字节夹爪(0闭合/1张开) + 'm'
- Ping 帧：固定 12 字节 ASCII "ar ciallo! m"
- Ping 回应：固定 7 字节 ASCII "ciallo!"

用法示例：
    python test/tcp_stress_server.py --port 9000
    python test/tcp_stress_server.py --port 9000 --ping-reply-delay-ms 200 --jitter-ms 100
    python test/tcp_stress_server.py --port 9000 --drop-ping-rate 1.0   # 模拟 ping 超时重连
    python test/tcp_stress_server.py --port 9000 --close-after 5        # 每 5 秒断开，测试自动重连
    python test/tcp_stress_server.py --port 9000 --duration 30          # 指定压测时长后自动退出

Qt 上位机连接地址填 127.0.0.1，端口与服务端 --port 一致即可。
"""

import argparse
import asyncio
import random
import struct
import sys
import time

HEADER = b"ar"
TAIL = ord("m")
FRAME_LEN = 12
PING_FRAME = b"ar ciallo! m"
PING_REPLY = b"ciallo!"


class Stats:
    def __init__(self):
        self.total_connections = 0
        self.active_connections = 0
        self.active_writers = set()

        self.total_frames = 0
        self.control_frames = 0
        self.ping_frames = 0
        self.invalid_frames = 0
        self.bytes_received = 0

        self.ping_replies_sent = 0
        self.ping_replies_dropped = 0
        self.forced_closes = 0

        self.ping_delay_count = 0
        self.ping_delay_sum_ms = 0.0
        self.ping_delay_min_ms = None
        self.ping_delay_max_ms = None

        self.last_frame_time = None
        self.interval_sum_ms = 0.0
        self.interval_count = 0
        self.interval_min_ms = None
        self.interval_max_ms = None

        self.last_angles = (0, 0, 0, 0)
        self.last_claw = 0

        self._prev_frames = 0
        self._prev_control = 0
        self._prev_ping = 0
        self._prev_invalid = 0
        self._prev_bytes = 0
        self._prev_replies = 0
        self._prev_dropped = 0
        self._prev_forced = 0

    def record_frame_interval(self):
        now = time.perf_counter()
        if self.last_frame_time is not None:
            dt_ms = (now - self.last_frame_time) * 1000.0
            self.interval_sum_ms += dt_ms
            self.interval_count += 1
            if self.interval_min_ms is None or dt_ms < self.interval_min_ms:
                self.interval_min_ms = dt_ms
            if self.interval_max_ms is None or dt_ms > self.interval_max_ms:
                self.interval_max_ms = dt_ms
        self.last_frame_time = now

    def reset_frame_interval(self):
        self.last_frame_time = None

    def record_ping_delay(self, delay_ms):
        self.ping_delay_count += 1
        self.ping_delay_sum_ms += delay_ms
        if self.ping_delay_min_ms is None or delay_ms < self.ping_delay_min_ms:
            self.ping_delay_min_ms = delay_ms
        if self.ping_delay_max_ms is None or delay_ms > self.ping_delay_max_ms:
            self.ping_delay_max_ms = delay_ms

    def print_interval(self, interval_s):
        frames = self.total_frames - self._prev_frames
        control = self.control_frames - self._prev_control
        ping = self.ping_frames - self._prev_ping
        invalid = self.invalid_frames - self._prev_invalid
        nbytes = self.bytes_received - self._prev_bytes
        replies = self.ping_replies_sent - self._prev_replies
        dropped = self.ping_replies_dropped - self._prev_dropped
        forced = self.forced_closes - self._prev_forced

        if self.interval_count:
            avg_ms = self.interval_sum_ms / self.interval_count
            min_ms = self.interval_min_ms if self.interval_min_ms is not None else 0.0
            max_ms = self.interval_max_ms if self.interval_max_ms is not None else 0.0
            interval_text = f"间隔 avg={avg_ms:.1f}ms min={min_ms:.1f}ms max={max_ms:.1f}ms"
        else:
            interval_text = "间隔 -"

        if self.ping_delay_count:
            delay_avg = self.ping_delay_sum_ms / self.ping_delay_count
            delay_min = self.ping_delay_min_ms if self.ping_delay_min_ms is not None else 0.0
            delay_max = self.ping_delay_max_ms if self.ping_delay_max_ms is not None else 0.0
            delay_text = f"回复延迟 avg={delay_avg:.1f}ms min={delay_min:.1f}ms max={delay_max:.1f}ms"
        else:
            delay_text = "回复延迟 -"

        base, j1, j2, j3 = self.last_angles
        claw_text = "张开" if self.last_claw else "闭合"
        stamp = time.strftime("%H:%M:%S")

        print(
            f"[{stamp}] 连接 当前={self.active_connections} 累计={self.total_connections} | "
            f"帧 {frames / interval_s:.1f}/s (控制 {control / interval_s:.1f}/s, "
            f"ping {ping / interval_s:.1f}/s) | 无效 {invalid} | "
            f"流量 {nbytes / 1024.0 / interval_s:.1f} KB/s | {interval_text} | {delay_text} | "
            f"角度 底座={base / 10.0:.1f}° J1={j1 / 10.0:.1f}° "
            f"J2={j2 / 10.0:.1f}° J3={j3 / 10.0:.1f}° 夹爪={claw_text} | "
            f"ping回复={replies} ping丢弃={dropped} 强制断开={forced}",
            flush=True,
        )

        self.interval_sum_ms = 0.0
        self.interval_count = 0
        self.interval_min_ms = None
        self.interval_max_ms = None
        self.ping_delay_count = 0
        self.ping_delay_sum_ms = 0.0
        self.ping_delay_min_ms = None
        self.ping_delay_max_ms = None
        self._prev_frames = self.total_frames
        self._prev_control = self.control_frames
        self._prev_ping = self.ping_frames
        self._prev_invalid = self.invalid_frames
        self._prev_bytes = self.bytes_received
        self._prev_replies = self.ping_replies_sent
        self._prev_dropped = self.ping_replies_dropped
        self._prev_forced = self.forced_closes


class ConnectionState:
    def __init__(self, writer):
        self.writer = writer
        self.write_lock = asyncio.Lock()
        self.ping_tasks = set()


async def send_ping_reply(conn, args, stats):
    delay_ms = args.ping_reply_delay_ms
    if args.jitter_ms > 0:
        delay_ms += random.uniform(0.0, args.jitter_ms)

    try:
        if delay_ms > 0:
            await asyncio.sleep(delay_ms / 1000.0)
        if conn.writer.is_closing():
            return
        async with conn.write_lock:
            if conn.writer.is_closing():
                return
            conn.writer.write(PING_REPLY)
            await conn.writer.drain()
        stats.ping_replies_sent += 1
        stats.record_ping_delay(delay_ms)
    except asyncio.CancelledError:
        pass
    except (ConnectionError, OSError, RuntimeError):
        pass


def schedule_ping_reply(conn, args, stats):
    if args.drop_ping_rate > 0.0 and random.random() < args.drop_ping_rate:
        stats.ping_replies_dropped += 1
        return
    task = asyncio.create_task(send_ping_reply(conn, args, stats))
    conn.ping_tasks.add(task)
    task.add_done_callback(conn.ping_tasks.discard)


def handle_control_frame(frame, stats):
    try:
        base, j1, j2, j3, claw = struct.unpack_from(">HHHHB", frame, 2)
    except struct.error:
        stats.invalid_frames += 1
        return

    if base > 3600 or j1 > 1800 or j2 > 1800 or j3 > 1800 or claw > 1:
        stats.invalid_frames += 1
        print(
            f"[警告] 非法控制帧: base={base} j1={j1} j2={j2} j3={j3} claw={claw}",
            flush=True,
        )
        return

    stats.control_frames += 1
    stats.total_frames += 1
    stats.last_angles = (base, j1, j2, j3)
    stats.last_claw = claw
    stats.record_frame_interval()


def process_buffer(buf, conn, args, stats):
    while True:
        idx = buf.find(HEADER)
        if idx < 0:
            # 保留末尾可能是被拆开的帧头 'a'
            if buf.endswith(b"a"):
                del buf[:-1]
            else:
                buf.clear()
            return

        if idx > 0:
            del buf[:idx]

        if len(buf) < FRAME_LEN:
            return

        if buf[FRAME_LEN - 1] != TAIL:
            # 假帧头，丢弃 1 字节重新找
            stats.invalid_frames += 1
            del buf[0]
            continue

        frame = bytes(buf[:FRAME_LEN])
        del buf[:FRAME_LEN]

        if frame == PING_FRAME:
            stats.ping_frames += 1
            stats.total_frames += 1
            stats.record_frame_interval()
            schedule_ping_reply(conn, args, stats)
        else:
            handle_control_frame(frame, stats)


async def handle_client(reader, writer, args, stats):
    peer = writer.get_extra_info("peername")
    stats.total_connections += 1
    stats.active_connections += 1
    stats.active_writers.add(writer)
    stats.reset_frame_interval()

    print(
        f"[连接] 客户端 {peer} 已连接 "
        f"(当前={stats.active_connections} 累计={stats.total_connections})",
        flush=True,
    )

    conn = ConnectionState(writer)
    buf = bytearray()
    loop = asyncio.get_event_loop()
    close_deadline = None
    if args.close_after > 0:
        close_deadline = loop.time() + args.close_after

    try:
        # 关闭 Nagle，降低本地回环延迟
        sock = writer.get_extra_info("socket")
        if sock is not None:
            try:
                import socket

                sock.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
            except OSError:
                pass

        while True:
            if close_deadline is not None:
                remaining = close_deadline - loop.time()
                if remaining <= 0:
                    stats.forced_closes += 1
                    print("[断开] 达到 --close-after，服务端主动断开连接", flush=True)
                    break
                try:
                    data = await asyncio.wait_for(reader.read(4096), timeout=remaining)
                except asyncio.TimeoutError:
                    stats.forced_closes += 1
                    print("[断开] 达到 --close-after，服务端主动断开连接", flush=True)
                    break
                except (ConnectionError, OSError):
                    break
            else:
                try:
                    data = await reader.read(4096)
                except (ConnectionError, OSError):
                    break

            if not data:
                break

            stats.bytes_received += len(data)
            buf.extend(data)
            process_buffer(buf, conn, args, stats)
    finally:
        for task in list(conn.ping_tasks):
            task.cancel()
        if conn.ping_tasks:
            await asyncio.gather(*conn.ping_tasks, return_exceptions=True)
        stats.active_writers.discard(writer)
        stats.active_connections = max(0, stats.active_connections - 1)
        try:
            writer.close()
            await writer.wait_closed()
        except (ConnectionError, OSError):
            pass
        print(
            f"[连接] 客户端 {peer} 已断开 "
            f"(当前={stats.active_connections})",
            flush=True,
        )


async def report_loop(args, stats):
    while True:
        await asyncio.sleep(args.stats_interval)
        stats.print_interval(args.stats_interval)


async def amain(args):
    stats = Stats()
    handler_tasks = set()

    def on_connect(reader, writer):
        task = asyncio.create_task(handle_client(reader, writer, args, stats))
        handler_tasks.add(task)
        task.add_done_callback(handler_tasks.discard)

    server = await asyncio.start_server(
        on_connect,
        host=args.host,
        port=args.port,
        reuse_address=True,
    )

    addrs = ", ".join(str(sock.getsockname()) for sock in server.sockets or [])
    print(f"压测 TCP 服务端已启动: {addrs}", flush=True)
    print(
        f"配置: ping延迟={args.ping_reply_delay_ms}ms "
        f"附加随机延迟=0~{args.jitter_ms}ms ping丢弃率={args.drop_ping_rate:.2f} "
        f"每连接强制断开时间={args.close_after}s 统计间隔={args.stats_interval}s",
        flush=True,
    )
    if args.duration > 0:
        print(f"运行 {args.duration} 秒后自动结束", flush=True)

    reporter = asyncio.create_task(report_loop(args, stats))

    try:
        if args.duration > 0:
            await asyncio.sleep(args.duration)
        else:
            await server.serve_forever()
    except asyncio.CancelledError:
        pass
    finally:
        reporter.cancel()
        try:
            await reporter
        except asyncio.CancelledError:
            pass
        server.close()
        await server.wait_closed()
        for writer in list(stats.active_writers):
            try:
                writer.close()
            except (ConnectionError, OSError):
                pass
        for task in list(handler_tasks):
            task.cancel()
        if handler_tasks:
            await asyncio.gather(*handler_tasks, return_exceptions=True)


def parse_args():
    parser = argparse.ArgumentParser(
        description="机械臂上位机本地 TCP 压测服务端",
        formatter_class=argparse.ArgumentDefaultsHelpFormatter,
    )
    parser.add_argument("--host", default="127.0.0.1", help="监听地址")
    parser.add_argument("--port", type=int, default=9000, help="监听端口")
    parser.add_argument(
        "--ping-reply-delay-ms",
        type=float,
        default=0.0,
        help="收到 ping 后固定延迟多少毫秒再回复",
    )
    parser.add_argument(
        "--jitter-ms",
        type=float,
        default=0.0,
        help="ping 回复额外随机延迟 0~jitter 毫秒",
    )
    parser.add_argument(
        "--drop-ping-rate",
        type=float,
        default=0.0,
        help="丢弃 ping 回应的概率 0~1（1 表示全部不回，触发 ping 超时）",
    )
    parser.add_argument(
        "--close-after",
        type=float,
        default=0.0,
        help="每个连接维持多少秒后由服务端主动断开（0 表示不主动断开）",
    )
    parser.add_argument(
        "--stats-interval",
        type=float,
        default=1.0,
        help="统计信息打印间隔（秒）",
    )
    parser.add_argument(
        "--duration",
        type=float,
        default=0.0,
        help="运行多少秒后自动退出（0 表示一直运行，Ctrl+C 结束）",
    )
    return parser.parse_args()


def main():
    if hasattr(sys.stdout, "reconfigure"):
        try:
            sys.stdout.reconfigure(encoding="utf-8", errors="replace")
        except Exception:
            pass

    args = parse_args()
    if not (0.0 <= args.drop_ping_rate <= 1.0):
        print("--drop-ping-rate 必须在 0~1 之间", file=sys.stderr)
        sys.exit(2)

    try:
        asyncio.run(amain(args))
    except KeyboardInterrupt:
        print("\n已停止压测服务端", flush=True)


if __name__ == "__main__":
    main()
