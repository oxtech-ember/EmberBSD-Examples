#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 EmberBSD contributors (AI-assisted).
"""Replay the same five seconds of H.264 for both receiver settings."""

import argparse
import collections
import json
import math
import shlex
import socket
import struct
import subprocess
import time

PROFILES = {"720p60": (1280, 720, 60, 3500),
            "1080p30": (1920, 1080, 30, 4500),
            "1080p60": (1920, 1080, 60, 6000)}


def now():
    return time.monotonic_ns() // 1000


def fixture(width, height, fps, rate):
    frames = []
    seq = stamp = None
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as sock:
        sock.bind(("127.0.0.1", 0))
        sock.settimeout(0.25)
        cmd = [
            "ffmpeg", "-nostdin", "-v", "error", "-f", "lavfi", "-i",
            f"testsrc2=size={width}x{height}:rate={fps}", "-frames:v", str(fps * 5),
            "-an", "-c:v", "libx264", "-preset", "veryfast", "-tune", "zerolatency",
            "-pix_fmt", "yuv420p", "-b:v", f"{rate}k", "-maxrate", f"{rate}k",
            "-bufsize", f"{rate // 4}k", "-threads", "4", "-x264-params",
            f"bframes=0:rc-lookahead=0:slices=4:keyint={fps}:min-keyint={fps}:"
            "scenecut=0:repeat-headers=1", "-f", "rtp", "-payload_type", "96",
            "-rtpflags", "skip_rtcp", "-pkt_size", "1200",
            f"rtp://127.0.0.1:{sock.getsockname()[1]}",
        ]
        with subprocess.Popen(cmd, stdout=subprocess.DEVNULL) as proc:
            while True:
                try:
                    buf = bytearray(sock.recv(4096))
                except socket.timeout:
                    if proc.poll() is not None:
                        break
                    continue
                number, pts = struct.unpack_from("!HI", buf, 2)
                if (len(buf) < 12 or len(buf) > 1200 or buf[0] != 128 or
                        buf[1] & 127 != 96 or (seq is not None and number != seq)):
                    raise ValueError("invalid or missing loopback RTP packet")
                seq = (number + 1) & 65535
                if pts != stamp:
                    frames.append([])
                    stamp = pts
                frames[-1].append(buf)
    if proc.returncode or len(frames) != 5 * fps or any(
            not group[-1][1] & 128 for group in frames):
        raise ValueError("incomplete fixture")
    return frames


def remote(args, *command):
    cmd = "cd " + shlex.quote(args.directory) + " && exec " + shlex.join(command)
    return subprocess.Popen(["ssh", "-T", "-4", "-oBatchMode=yes",
                             "-oStrictHostKeyChecking=yes", "--", args.target, cmd],
                            stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)


def calibrate(args):
    points = []
    with remote(args, "./h264-receive", "--clock") as proc:
        for _ in range(31):
            start = now()
            print(file=proc.stdin, flush=True)
            remote_us = int(proc.stdout.readline())
            end = now()
            mid = (start + end) // 2
            points.append((end - start, mid, remote_us - mid))
        proc.stdin.close()
        if proc.wait(timeout=10):
            raise RuntimeError("clock calibration failed")
    return min(points[1:])


def transmit(sock, frames, fps, seconds, join):
    start = now() + 150000
    seq = 0
    sent = {}
    for i in range(fps * seconds):
        # A PLI moves the replay to an IDR, like an encoder on request.
        try:
            if sock.recv(64, socket.MSG_DONTWAIT)[1:2] == b"\xce":
                join = -i
        except BlockingIOError:
            pass
        group = frames[(i + join) % len(frames)]
        pts = i * 90000 // fps
        for packet in group:
            struct.pack_into("!HII", packet, 2, seq & 65535, 180000 + pts, 1234567)
            seq += 1
        wait = start + i * 1000000 // fps - now()
        if wait > 0:
            time.sleep(wait / 1e6)
        sent[pts] = now()
        for packet in group:
            sock.send(packet)
    return sent


def percentiles(values):
    if not values:
        return None
    values.sort()
    return [round(values[math.ceil(len(values) * p / 100) - 1] / 1000, 2)
            for p in (50, 95, 99)]


def summarize(lines, sent, seconds, before, after):
    rows = collections.defaultdict(lambda: collections.defaultdict(list))
    bad = set()
    marker, inputs_ms = [], []
    for line in lines:
        kind, pts, us, corrupt = line.strip().split(",")
        pts = int(pts)
        if int(corrupt):
            bad.add(pts)
        rows[kind][pts].append(int(us))

    (r1, t1, o1), (r2, t2, o2) = before, after
    decode, ready, flips, conversion, scanout = [], [], [], [], []
    for pts, tx in sent.items():
        if pts in bad or not 90000 <= pts < (seconds - 1) * 90000:
            continue
        stamps = rows["frame"].get(pts, [])
        inputs = rows["input"].get(pts, [])
        if len(stamps) != 1 or len(inputs) != 1 or pts in rows["drain"]:
            continue
        origin = tx + o1 + (o2 - o1) * (tx - t1) / (t2 - t1)
        marks = rows["marker"].get(pts, [])
        if len(marks) == 1:
            marker.append(inputs[0] - marks[0])
        inputs_ms.append(inputs[0] - origin)
        decode.append(stamps[0] - inputs[0])
        ready.append(stamps[0] - origin)
        events = rows["flip"].get(pts, [])
        if len(events) == 1:
            flips.append(events[0] - origin)
            start = rows["convert"].get(pts, [])
            submit = rows["submit"].get(pts, [])
            if len(start) == len(submit) == 1:
                conversion.append(submit[0] - start[0])
                scanout.append(events[0] - submit[0])
    first = min((us[0] for us in rows["flip"].values()), default=None)
    origin = sent[0] + o1 + (o2 - o1) * (sent[0] - t1) / (t2 - t1)
    counts = collections.Counter({k: len(v) for k, v in rows["frame"].items()})
    counts.update({k: len(v) for k, v in rows["drain"].items()})
    return dict(sent=len(sent), missing=len(sent.keys() - counts.keys()),
                unexpected=len(counts.keys() - sent.keys()), corrupt_pts=len(bad),
                duplicate_pts=sum(n > 1 for n in counts.values()),
                samples=len(ready), offset_half_rtt_ms=max(r1, r2) / 2000,
                offset_change_us=o2 - o1, decode_ms=percentiles(decode),
                marker_samples=len(marker), marker_to_input_ms=percentiles(marker),
                tx_to_input_ms=percentiles(inputs_ms),
                tx_to_frame_ms=percentiles(ready), flip_samples=len(flips),
                tx_to_flip_ms=percentiles(flips), conversion_ms=percentiles(conversion),
                submit_to_flip_ms=percentiles(scanout),
                first_flip_ms=first and round((first - origin) / 1000, 2),
                total_flips=sum(map(len, rows["flip"].values())),
                direct_flips=sum(map(len, rows["direct"].values())))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("target", help="user@host with verified SSH access")
    parser.add_argument("directory", help="receiver and stream.sdp on the target")
    parser.add_argument("profile", choices=PROFILES)
    parser.add_argument("--input", choices=("stream.sdp", "trace", "marker"),
                        default="stream.sdp")
    parser.add_argument("--card", help="dedicated KMS device on the target")
    parser.add_argument("--convert", help="plane, threads or a GLES render node on the target")
    parser.add_argument("--seconds", type=int, default=30)
    parser.add_argument("--join", type=int, default=0,
                        help="start this many frames after an IDR picture")
    parser.add_argument("--address", help="target IPv4 address for RTP")
    args = parser.parse_args()
    if args.convert and not args.card:
        parser.error("--convert requires --card")
    if args.seconds not in range(5, 121, 5):
        parser.error("use a multiple of five from 5 to 120 seconds")
    profile = PROFILES[args.profile]
    if not 0 <= args.join < profile[2]:
        parser.error("--join must be less than the frame rate")
    frames = fixture(*profile)
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as sock:
        sock.connect((args.address or args.target.split("@")[-1],
                      51322 if args.input == "trace" else 51320))
        for mode in ("default", "slice"):
            first = calibrate(args)
            cmd = ["/usr/bin/time", "-p", "./h264-receive", mode, args.input]
            if args.card:
                cmd.append(args.card)
                if args.convert:
                    cmd.append(args.convert)
            with remote(args, *cmd) as proc:
                if proc.stdout.readline().strip() != "event,pts,monotonic_us,corrupt":
                    raise RuntimeError("receiver did not start")
                sent = transmit(sock, frames, profile[2], args.seconds, args.join)
                lines = proc.stdout.readlines()
                if proc.wait():
                    raise RuntimeError("receiver failed")
            report = summarize(lines, sent, args.seconds, first, calibrate(args))
            print(json.dumps(dict(mode=mode, source=args.input, convert=args.convert, **report)), flush=True)
            if not report["samples"] or (args.card and not report["flip_samples"]):
                raise RuntimeError("insufficient matching timestamps")


if __name__ == "__main__":
    main()
