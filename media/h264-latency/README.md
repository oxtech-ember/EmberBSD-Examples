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
retransmission. After a gap or a decoder error it sends an RTCP Picture
Loss Indication to the source address of the RTP stream, at most ten times
per second. The sender must accept reduced-size RTCP on its RTP port.
`measure.py` then continues with an IDR picture, like an encoder on request.
Without this reply the picture returns at the next periodic IDR.
Use `--join N` to start the stream N frames after an IDR.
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
The display opens before the first packet. The worker sets the mode and
shows black frames, so the first video frame needs only one flip.
This test leaves the last image on the dedicated display. It does not restore
a desktop session.

The worker waits for each flip before it takes the next frame. A queue of
flips would add one refresh period of delay. A missed refresh has the same
effect: each later frame waits for the previous flip. The worker then drops one
frame that waited more than 5 ms, at most once in half a second. The next frame
finds a free display.

### Refresh that follows the video

The EmberBSD driver of the Allwinner A733 can change the refresh period by up to
two percent without a restart of the HDMI link. `pace.c` uses this control
automatically for each output method. It computes the frame rate from the RTP
timestamps. It then moves the refresh until each frame arrives shortly before
the next refresh, with a reserve for the slowest frames. The lock needs a few
seconds. Without driver support, or if the rate of the source is outside of the
limits, the refresh does not change. The kernel restores the normal period when
the program ends.

The interface is
[`ember_drm_refresh.h`](https://github.com/oxtech-ember/EmberBSD/blob/main/sys/external/bsd/drm2/include/drm/ember_drm_refresh.h).

Use `--convert plane` if the primary plane supports `YUV420`, as on the
Allwinner A733. The display controller converts the colors and scales the
picture. The worker only copies the decoded planes into a dumb buffer. This
is the fastest method, and it needs neither the GPU nor a scaler.
The A733 reduces a picture to not less than one half of its size.
Use even dimensions and limited-range YUV420P. BT.709 frames select this
matrix. All other frames use BT.601.

The default converter uses libswscale.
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

KMS waits for the GPU fence before it uses the output. The copy of the
planes and the GPU pass must fit in one refresh period.

## Qt under a Wayland compositor

Build with `-DH264_QT=ON`. Install the Qt 6 and Wayland development files,
`wayland-protocols` and `wayland-scanner`. The account needs access to the
display DRM node for dumb buffers. The compositor remains the DRM master.
Set the display scale to 100%.

```sh
python3 measure.py user@board.local /home/user/video 720p60 --input marker \
  --card qt --convert /dev/dri/card1
```

Here `measure.py` starts `h264-receive`. Install `h264-qt` under this name
or use a wrapper that sets the session variables `XDG_RUNTIME_DIR` and
`WAYLAND_DISPLAY`.

The program opens a full-screen Qt window. The video has its own Wayland surface
with NV12 buffers of the display controller. The program copies the decoded
planes and does not scale or convert them. KWin gives such a buffer directly to
the display controller if the primary plane supports NV12 and scaling, as on the
Allwinner A733. This needs KWin with the EmberBSD patch
`patch-14-plane-yuv-conversion`. Otherwise KWin uses the GPU.

A surface with one black pixel covers the Qt window behind the video, because
KWin accepts only this background for direct output. Put controls into another
surface above the video, and only when they are necessary: an overlapping
surface makes the compositor use the GPU again.

`direct_flips` counts the frames that the compositor scanned out directly.
It must be close to `total_flips`. The compositor commits at a fixed point
before the refresh, and `submit_to_flip_ms` contains this wait. The program
keeps 6.5 ms between its commit and the refresh. This fits the default safety
margin of KWin. If the session sets `KWIN_DRM_OVERRIDE_SAFETY_MARGIN`, add the
difference to 1000 and set `H264_MARGIN_US`. For example, 4000 needs 9500.

KWin plans the output from the render time of the last seconds. With
`patch-15-scanout-render-time`, it ignores the slow desktop frames half a
second after the start of direct output. Without this patch, the delay is up
to two refresh periods higher for about 20 seconds.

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
  The interval `submit_to_flip_ms` includes any remaining GPU work and
  KMS scheduling.
  Both use displayed frames. Neither interval isolates shader time.
* Use the minimum of 30 clock round trips before and after transmission.
  Interpolate the two offsets. Compare small changes with `offset_half_rtt_ms`
  and `offset_change_us`. Asymmetry and clock drift limit accuracy.

The sender excludes camera capture and encoding. Measure panel response
separately with an optical reference. A frame without decoder error flags
can still contain concealed damage. Compare counts and FFmpeg diagnostics.
For CPU cost, divide user plus system time by the stream duration. One
fully occupied CPU is 100%. The receiver also waits for idle at shutdown.
