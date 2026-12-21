# H.264 over RTP

Measure delay on a private IPv4 LAN. Run the receiver as a regular user.
The sender encodes five seconds of moving test video once. It replays
identical RTP payloads for two FFmpeg decoder configurations.

* `default` uses the library defaults. Check the reported thread count.
* `slice` requests four slice threads, low delay, a 512 KiB socket buffer
  and a 10 ms RTP reorder delay. The socket limit depends on the OS.
  The reorder delay does not bound total latency.

## Run

Use CMake, pkg-config, and FFmpeg 9 development files for the target.
Build with the [application SDK](https://github.com/oxtech-ember/EmberBSD-SDK/blob/main/docs/applications.md)
or use a native build with the target packages.

```sh
export PKG_CONFIG_PATH=/usr/pkg/lib/ffmpeg9/pkgconfig:/usr/pkg/lib/pkgconfig
cmake -S . -B build -DCMAKE_INSTALL_PREFIX=/usr/pkg
cmake --build build
```

Copy `build/h264-receive` and `stream.sdp` to one directory on the receiver.
Check the target library search path with `ldd ./h264-receive`. Allow UDP
51320 and 51321 from the sender. Use only a trusted source. RTP here has no
authentication. Stop other senders before each run.

The sender needs Python 3.9 or later, FFmpeg with libx264, and verified
non-interactive SSH access. Replace the example account, host and directory.

```sh
python3 measure.py user@board.local /home/user/video 1080p30
python3 measure.py user@board.local /home/user/video 720p60 --seconds 10
python3 measure.py user@board.local /home/user/video 1080p60
```

Use `--address` to select the target IPv4 interface on a multihomed board.
The generator uses YUV420P, four slices, no B frames and one IDR per second.
Each packet is at most 1200 bytes. The three target rates are 3.5 Mbit/s
for 720p60, 4.5 Mbit/s for 1080p30 and 6 Mbit/s for 1080p60.

## Interpret the report

Each JSON line reports one run. Times are p50, p95 and p99 in milliseconds.
Use the first packet send call for each frame as the start. The receiver
records the completed access unit and decoded frame.
Match events by 90 kHz PTS. Discard the first and last second, ambiguous
timestamps, flagged frames and decoder drain from the latency sample.
Keep loss, duplication and error counts for the complete run.

* `decode_ms` includes decoder queueing. Both timestamps use one clock.
* `tx_to_frame_ms` includes the sender socket, network, RTP reassembly,
  H.264 parsing and decoding. Parsing can wait for the next access unit.
* Use the minimum of 30 clock round trips before and after transmission.
  Interpolate the two offsets. Compare small changes with `offset_half_rtt_ms`
  and `offset_change_us`. Asymmetry and clock drift limit accuracy.

The sender excludes camera capture and encoding. The receiver has no display output. A frame without decoder error flags
can still contain concealed damage. Compare counts and FFmpeg diagnostics.
For CPU cost, divide user plus system time by the stream duration. One
fully occupied CPU is 100%. The receiver also waits for idle at shutdown.
