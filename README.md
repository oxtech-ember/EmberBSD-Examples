# EmberBSD Examples

Standalone examples for [EmberBSD](https://github.com/oxtech-ember/EmberBSD),
a NetBSD-derived Unix for intelligent devices.

Read the [EmberBSD Developer Guide](https://github.com/oxtech-ember/EmberBSD-Docs/blob/main/development/README.md)
for application development and the owners of shared mechanisms.

## Purpose

This repository turns EmberBSD capabilities into small, reproducible user
workflows. Each example owns its application code, prerequisites, build and
run instructions, tests and validation limits. Reusable third-party recipes
belong in Ports; kernel and driver fixes belong in the central OS project.

## Examples

- [Offline Russian voice response using Whisper and eSpeak NG](ai/ember-voice/README.md)
- [Clock, weather and MQTT status on a Qt wall panel](desktop/ember-panel/README.md)
- [Two-interface IPv4 gateway with NPF, DHCP, DNS and WireGuard](network/gateway/README.md)
- [LVGL status and touch feedback with wsdisplay and wsmouse](desktop/lvgl-wscons/README.md)
- [A small weather screen with EmberBSD QML, Qt Quick and LVGL on Mosaico](desktop/mosaico-weather/README.md)
- [Mosaico showcase — three animated pages with images and touch](desktop/mosaico-showcase/README.md)
- [Network Lab — a touch-operated UTC clock and animated DNS lookup meter](desktop/qml-network-lab/README.md)
- [Spark Workshop — local worktree guide steps with camera photos](desktop/spark-workshop/README.md)
- [QML compiler and Runtime pixel parity against official Qt Quick scenes](desktop/qml-qt-tests/README.md)

- [Bounded integer and floating-point CPU load](diagnostics/cpu-load/README.md)
- [Offline NVK vector addition with PCI identity and GPU timestamps](diagnostics/nvk-vector-add/README.md)

- [Addressed I²C register read](diagnostics/i2c-register-read/README.md)

- [Desktop Wi-Fi manager using the supplicant control socket](desktop/ember-wifi/README.md)
- [Desktop WireGuard tunnel manager](desktop/ember-wireguard/README.md)

- [H.264 RTP latency with FFmpeg and optional KMS output](media/h264-latency/README.md)
- [H.265 over RTP with FFmpeg and GStreamer, packet loss and receiver restart](media/h265-rtp/README.md)
- [Four H.265 streams in a Qt Multimedia raster window, with pixel and CPU checks](media/qt-four-streams/README.md)
- [Local text generation and speech recognition with llama.cpp and whisper.cpp](ai/local-inference/README.md)
- [Offline parts contours with the A733 fixed NPU task](ai/a733-parts-contours/README.md)
- [ONNX Runtime CPU inference through installed C and C++ APIs](ai/onnx-cpu/README.md)
- [ncnn CPU neural-network inference with independent scalar answers](ai/ncnn-cpu/README.md)
- [Answers from local documents with SQLite FTS5 and llama.cpp](ai/local-knowledge/README.md)
- [Simulated device telemetry and commands with Zenoh and ROS 2 Jazzy](robotics/zenoh-ros2/README.md)
- [A software BPSK radio channel with GNU Radio](robotics/gnuradio-channel/README.md)
- [A receive-only Pluto frequency scanner (under development)](robotics/pluto-scanner/README.md)
- [A native receive-only IIO USB service (implementation candidate)](robotics/pluto-iio/README.md)
- [Factor-graph optimization with known scalar and planar-pose solutions](robotics/gtsam-graph/README.md)
- [Point-cloud filtering and rigid registration with PCL](robotics/pcl-cloud/README.md)
- [Offline RGB-D SLAM and trajectory evaluation with ORB-SLAM3](robotics/orb-slam3-rgbd/README.md)
- [Map recorded RGB-D frames and reference poses with RTAB-Map](robotics/rtabmap-recorded-map/README.md)
- [Plan a path around a rectangle with OMPL](robotics/ompl-path/README.md)
- [UTM framebuffer validation (retired KDE 4 setup)](desktop/kde-utm/README.md)
- [GNOME desktop in the same UTM guest](desktop/gnome-utm/README.md)
- [Wayland client and compositor nested inside Xorg](desktop/wayland-nested/README.md)
- [Native Wayland and VirGL runtime probes](desktop/wayland-utm/README.md)
- [Hardware Qt Quick client and composed KWin pixel check](desktop/kwin-frame-check/README.md)
- [Plasma Mobile source configuration probe and current blockers](desktop/plasma-mobile/README.md)
- [Native nested Phosh session in EmberBSD Ports](https://github.com/oxtech-ember/EmberBSD-Ports/tree/main/probes/phosh)

Examples contain no credentials or machine images. Review each example's
requirements and validation limits before applying it to a system.

## Related EmberBSD projects

[EmberBSD](https://github.com/oxtech-ember/EmberBSD#emberbsd-ecosystem) is the
central project and the entry point for the ecosystem.

- [EmberBSD](https://github.com/oxtech-ember/EmberBSD) — OS subsystems, drivers, source build rules, and executable checks.
- [EmberBSD-DevBoards](https://github.com/oxtech-ember/EmberBSD-DevBoards) — hardware, SoCs, bootloaders, layouts, and current support limits.
- [EmberBSD-Ports](https://github.com/oxtech-ember/EmberBSD-Ports) — third-party recipes, patches and native dependencies used by examples.
- [EmberBSD-Runtime](https://github.com/oxtech-ember/EmberBSD-Runtime) — embedded QML rendering and planned application lifecycle APIs.
- [EmberBSD-SDK](https://github.com/oxtech-ember/EmberBSD-SDK) — common build orchestration, sysroots, release kits, and development tools; stable application contracts remain in design.
- [Ember-Agent-Skills](https://github.com/oxtech-ember/Ember-Agent-Skills) — portable developer skills for AI coding assistants and tested contributions.

## Connect developer skills

[Ember Agent Skills](https://github.com/oxtech-ember/Ember-Agent-Skills) provides
portable Agent Skills packaged with Agent Plugins. Load the package or the
complete skill directory using your development environment's supported
mechanism. Follow the [installation and validation guide](https://github.com/oxtech-ember/Ember-Agent-Skills#use-in-your-development-environment)
for the shared format and the separately tested Codex adapter.

Ask the `emberbsd-repository-guide` skill to select an example, verify its
dependencies and explain its tests.
The package supplies assistant instructions; it does not install a device runtime
or create missing SDK interfaces.
