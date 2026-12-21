# H.264 over RTP

Measure delay on a private IPv4 LAN. Run the receiver as a regular user.
The sender encodes five seconds of moving test video once. It replays
identical RTP payloads for two FFmpeg decoder configurations.

* `default` uses the library defaults. Check the reported thread count.
* `slice` requests four slice threads, low delay, a 512 KiB socket buffer
  and a 10 ms reorder delay with SDP. The socket limit depends on the OS.
  The reorder delay does not bound total latency.

## Run

Use CMake, pkg-config, libdrm and FFmpeg 9 development files for the target.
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
python3 measure.py user@board.local /home/user/video 1080p60 --card /dev/dri/card1
```

Use `--address` to select the target IPv4 interface on a multihomed board.
The generator uses YUV420P, four slices, no B frames and one IDR per second.
Each packet is at most 1200 bytes. The three target rates are 3.5 Mbit/s
for 720p60, 4.5 Mbit/s for 1080p30 and 6 Mbit/s for 1080p60.

## Frame boundary

The default input is FFmpeg with `stream.sdp`. Use `--input trace` to time
the last packet of each picture. The receiver timestamps UDP port 51322
and forwards packets to the normal demuxer on loopback port 51320. Allow
the extra input port. The interval includes this local hop and any time
spent decoding earlier frames. Use the default input as a control.

Use `--input marker` for the ordered test stream. The receiver assembles
one Annex B access unit per RTP timestamp and submits it at the marker.
The decoder and the display queue stay the same. This mode uses UDP port
51320 and a requested 512 KiB receive buffer. It bypasses libavformat.

Both instrumented paths expect one source, payload type 96, a 90 kHz clock
and a fixed 12-byte RTP header. The generator sends in-band parameter sets.
The direct path accepts single NAL units, STAP-A and FU-A. It discards
incomplete units on gaps or invalid fragments. It has no reordering or
retransmission. Loss of the first parameter sets can stop decoding.
Use SDP for other streams.

## Display

Omit `--card` to measure reception and software decoding alone. Use a
dedicated KMS display with no compositor for direct output. The account
needs access to the primary DRM node and must be its first client. Use one
connector, one CRTC and one primary plane with atomic modesetting,
XRGB8888 and monotonic flip events.
The first mode must be progressive and at most 1920 × 1080.

A worker fits the newest square-pixel frame to the display.
It preserves the aspect ratio and fills unused space with black. One frame
can wait for the worker. A newer frame replaces it without blocking decode.
The worker reuses a buffer only after a later flip replaces it.
This test leaves the last image on the dedicated display. It does not restore
a desktop session.

The default converter uses libswscale and two display buffers.
Use `--convert threads` to compare two scaler threads with the frame API.
Decoder threads are independent.

For the optional GPU experiment build with `-DH264_GLES=ON`. Install the
EGL, GBM and GLES development files and a driver for the render node.
Use an account with access to both DRM nodes. The driver must support
GLES 3 and a surfaceless EGL context without a config. EGL must import
linear DMA-BUF images as R8 textures and XRGB8888 render targets.
Use a KMS device with CPU-visible, coherent dumb buffers, PRIME import
and export, and the plane property `IN_FENCE_FD`. EGL must export
native fences with `EGL_ANDROID_native_fence_sync`.
Check the renderer in stderr.
The experimental Mesa PowerVR driver requires a test session with
`PVR_I_WANT_A_BROKEN_VULKAN_DRIVER=1` on the receiver. The application
does not set driver policy.

```sh
python3 measure.py user@board.local /home/user/video 1080p60 --input marker \
  --card /dev/dri/card1 --convert /dev/dri/renderD128
```

The worker copies each decoded plane into a mapped buffer. The shader
samples these buffers directly and scales the image in the color pass.
Use even dimensions and limited-range YUV420P with BT.601 or BT.709.
Each matrix has a separate shader. Unspecified coefficients select BT.601.
An unsupported input, import or fence stops the GPU test.

Three sets of input planes and output buffers let the GPU render while
one frame is on screen and one flip is pending. KMS waits for the GPU
fence before it uses the output. The worker checks the previous flip
before it submits the next one. It drains the last flip on exit.

## Interpret the report

Each JSON line reports one run. Times are p50, p95 and p99 in milliseconds.
Use the first packet send call for each frame as the start. The receiver
records the completed access unit, decoded frame and optional KMS event.
Match events by 90 kHz PTS. Discard the first and last second, ambiguous
timestamps, flagged frames and decoder drain from the latency sample.
Keep loss, duplication and error counts for the complete run.

* `decode_ms` includes decoder queueing. Both timestamps use one clock.
* `tx_to_input_ms` ends at packet delivery to the decoder.
  `marker_to_input_ms` starts at the socket timestamp of the last packet.
  Check `marker_samples` and loss counts. The receiver translates socket
  time to monotonic time. Discard runs with wall-clock steps.
* `tx_to_frame_ms` includes the sender socket, network, RTP reassembly,
  H.264 parsing and decoding. Parsing can wait for the next access unit.
* `tx_to_flip_ms` also includes conversion, display scheduling and scanout
  start. Check `flip_samples` against `samples`. A low delay with few flips
  can indicate skipped frames. Divide `flip_samples` by the stream duration
  minus two seconds for the rate of matched frames.
* `conversion_ms` runs from the start of preparation to the atomic request.
  With GLES it includes any wait for the previous flip. The interval
  `submit_to_flip_ms` includes any remaining GPU work and KMS scheduling.
  Both use displayed frames. Neither interval isolates shader time.
* Use the minimum of 30 clock round trips before and after transmission.
  Interpolate the two offsets. Compare small changes with `offset_half_rtt_ms`
  and `offset_change_us`. Asymmetry and clock drift limit accuracy.

The sender excludes camera capture and encoding. Measure panel response
separately with an optical reference. A frame without decoder error flags
can still contain concealed damage. Compare counts and FFmpeg diagnostics.
For CPU cost, divide user plus system time by the stream duration. One
fully occupied CPU is 100%. The receiver also waits for idle at shutdown.
