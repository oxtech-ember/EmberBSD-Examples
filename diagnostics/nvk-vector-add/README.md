# Offline NVK vector addition

Run two small Vulkan compute dispatches on an NVIDIA GeForce RTX 5090 Laptop
GPU (`10de:2c18`). The example requires Mesa NVK, the selected PCI address and
the character device with the render major and minor reported by Vulkan.
It uses system memory through NVK's GART mode. The program runs without a
window or network access.

## Build

Use an EmberBSD amd64 SDK Clang and the Ports packages `vulkan-headers`,
`vulkan-loader`, `glslang` and `pkgconf`. For a native build, use the paths of
the selected native prefix.

```sh
make CC=/usr/pkg/bin/clang PKG_CONFIG=/usr/pkg/bin/pkg-config \
    GLSLANG=/usr/pkg/bin/glslangValidator
```

For a cross-build, use the SDK target compiler for `CC`, a host shader
compiler for `GLSLANG`, and the target headers and loader libraries in
`VULKAN_CFLAGS` and `VULKAN_LIBS`.

The example and shader have been cross-built for EmberBSD amd64 with SDK
Clang 23.1.6, the signed Vulkan Loader package `1.4.363.0nb2`, and glslang
16.6.0. Device verification is pending.

## Run on the device

Boot the trial kernel with Nouveau and GSP firmware. Install a Mesa package
that provides the NVK ICD. Pass the actual render node and its PCI address.
The paths below are examples. Use a fresh trace filename for each run.

```sh
pcictl pci0 list -N
NVK_DEBUG=gart VK_DRIVER_FILES=/usr/pkg/share/vulkan/icd.d/nouveau_icd.x86_64.json \
    ktrace -t cnu -f nvk-vector-add.trace \
    ./nvk-vector-add 0000:01:00.0 /dev/dri/renderD128 ./vector-add.spv \
    > nvk-vector-add.log 2>&1
kdump -f nvk-vector-add.trace > nvk-vector-add.kdump
uname -a
pkg_info | grep -E '^(MesaLib|vulkan-loader|libdrm|glslang)-'
cksum -a SHA256 ./nvk-vector-add ./vector-add.spv
```

A successful run reports the NVK driver, the PCI address, the selected
render device, the compute queue and two timestamp intervals. Each
`cpu_match` must be 256. The first and last sums are `-121` and `899` for
round 1, and `-122` and `898` for round 2. Guards must survive both dispatches.
The program exits with an error for a mismatched address, an ICD other than
NVK, a fence timeout, a missing timestamp interval or an incorrect result.
For an identity failure check, repeat the command with a different PCI
address and require a nonzero exit before any submission.

In the trace, match the successful render-node open to its file descriptor.
Follow `dup`, `fcntl` duplication and `close` if the loader changes the
descriptor. For each `nvk-vector-add` user record with `round=N submit`,
require a successful Nouveau EXEC on that render descriptor before the same
process records `round=N fence=complete`. EXEC is ioctl group `d`, number
`0x52`. Match the `round=N cpu_match=256` record to the program output and
GPU timestamps for that round. Keep the trace, stdout, stderr, versions and
hashes with the trial kernel and firmware revisions.
