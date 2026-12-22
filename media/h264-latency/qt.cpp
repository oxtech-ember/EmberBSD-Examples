// SPDX-License-Identifier: MIT
// Copyright (c) 2026 EmberBSD contributors (AI-assisted).
// Full-screen Qt window with the video in its own Wayland surface. The frames
// use linear buffers of the display controller, so the compositor can put
// them on screen without a GPU pass or a copy.
#include <cinttypes>
#include <condition_variable>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <string>
#include <thread>

#include <fcntl.h>
#include <sys/mman.h>
#include <unistd.h>

#include <drm_fourcc.h>
#include <xf86drm.h>
#include <xf86drmMode.h>

#include <QGuiApplication>
#include <QPainter>
#include <QRasterWindow>
#include <QSemaphore>
#include <QThread>
#include <qpa/qplatformnativeinterface.h>

#include "linux-dmabuf-v1-client-protocol.h"
#include "presentation-time-client-protocol.h"

extern "C" {
#include <libswscale/swscale.h>
#include "display.h"
int receiver_main(int, char **);
}

namespace {

struct Buffer {
    wl_buffer *wl;
    uint8_t *pixels;
    uint32_t pitch;
    int width, height;
    bool busy;
};

// One on screen, one queued in the compositor and one for the converter.
Buffer buffers[4];
QSize screen;
wl_display *display;
wl_event_queue *events;
wl_compositor *compositor;
wl_subcompositor *subcompositor;
zwp_linux_dmabuf_v1 *dmabuf;
wp_presentation *presentation;
wl_surface *video;
QSemaphore ready;

std::thread worker;
std::mutex lock;
std::condition_variable wake;
AVFrame *latest;
bool done, failed;

void clock_id(void *, wp_presentation *, uint32_t id)
{
    if (id != CLOCK_MONOTONIC)
        std::fprintf(stderr, "presentation clock %u is not monotonic\n", id);
}
const wp_presentation_listener clock_listener = {clock_id};

const wl_registry_listener registry_listener = {
    [](void *, wl_registry *r, uint32_t name, const char *iface, uint32_t v) {
        const auto bind = [&](auto *&object, const wl_interface &type,
            uint32_t version) {
            if (!std::strcmp(iface, type.name) && v >= version)
                object = static_cast<std::remove_reference_t<decltype(object)>>(
                    wl_registry_bind(r, name, &type, version));
        };
        bind(compositor, wl_compositor_interface, 4);
        bind(subcompositor, wl_subcompositor_interface, 1);
        bind(dmabuf, zwp_linux_dmabuf_v1_interface, 3);
        bind(presentation, wp_presentation_interface, 1);
    },
    [](void *, wl_registry *, uint32_t) {}};

const wl_buffer_listener buffer_listener = {
    [](void *data, wl_buffer *) { static_cast<Buffer *>(data)->busy = false; }};

void presented(void *data, struct wp_presentation_feedback *fb, uint32_t hi,
    uint32_t lo, uint32_t ns, uint32_t, uint32_t, uint32_t, uint32_t flags)
{
    const int64_t pts = *static_cast<int64_t *>(data);
    const int64_t us = int64_t(uint64_t(hi) << 32 | lo) * 1000000 + ns / 1000;
    if (pts != AV_NOPTS_VALUE) {
        std::printf("flip,%" PRId64 ",%" PRId64 ",0\n", pts, us);
        if (flags & WP_PRESENTATION_FEEDBACK_KIND_ZERO_COPY)
            std::printf("direct,%" PRId64 ",%" PRId64 ",0\n", pts, us);
    } else {
        ready.release();
    }
    delete static_cast<int64_t *>(data);
    wp_presentation_feedback_destroy(fb);
}

// The compositor replaced the frame with a newer one before the refresh.
void discarded(void *data, struct wp_presentation_feedback *fb)
{
    if (*static_cast<int64_t *>(data) == AV_NOPTS_VALUE)
        ready.release();
    delete static_cast<int64_t *>(data);
    wp_presentation_feedback_destroy(fb);
}
const wp_presentation_feedback_listener feedback_listener = {
    [](void *, struct wp_presentation_feedback *, wl_output *) {}, presented,
    discarded};

bool allocate(int fd, Buffer &b)
{
    const uint32_t w = uint32_t(screen.width()), h = uint32_t(screen.height());
    uint32_t handle;
    uint64_t size, offset;
    int dma;

    if (drmModeCreateDumbBuffer(fd, w, h, 32, 0, &handle, &b.pitch, &size) ||
        drmModeMapDumbBuffer(fd, handle, &offset) ||
        drmPrimeHandleToFD(fd, handle, DRM_CLOEXEC | DRM_RDWR, &dma))
        return false;
    void *map = mmap(nullptr, size, PROT_READ | PROT_WRITE, MAP_SHARED, fd,
        off_t(offset));
    if (map == MAP_FAILED)
        return false;
    b.pixels = static_cast<uint8_t *>(map);
    std::memset(b.pixels, 0, size);
    auto *params = zwp_linux_dmabuf_v1_create_params(dmabuf);
    zwp_linux_buffer_params_v1_add(params, dma, 0, 0, b.pitch,
        uint32_t(DRM_FORMAT_MOD_LINEAR >> 32), uint32_t(DRM_FORMAT_MOD_LINEAR));
    b.wl = zwp_linux_buffer_params_v1_create_immed(params, int(w), int(h),
        DRM_FORMAT_XRGB8888, 0);
    zwp_linux_buffer_params_v1_destroy(params);
    close(dma);
    return wl_buffer_add_listener(b.wl, &buffer_listener, &b) == 0;
}

void commit(Buffer &b, int64_t pts)
{
    b.busy = true;
    if (pts != AV_NOPTS_VALUE)
        std::printf("submit,%" PRId64 ",%" PRId64 ",0\n", pts, now_us());
    wp_presentation_feedback_add_listener(
        wp_presentation_feedback(presentation, video), &feedback_listener,
        new int64_t(pts));
    wl_surface_attach(video, b.wl, 0, 0);
    wl_surface_damage_buffer(video, 0, 0, INT32_MAX, INT32_MAX);
    wl_surface_commit(video);
    wl_display_flush(display);
}

// Fit the square-pixel picture and leave black bars.
bool convert(SwsContext *scaler, AVFrame *picture, const AVFrame *f, Buffer &b)
{
    int w = screen.width(), h = screen.height();
    if (int64_t(w) * f->height > int64_t(h) * f->width)
        w = int(int64_t(h) * f->width / f->height) & ~1;
    else
        h = int(int64_t(w) * f->height / f->width) & ~1;
    if (b.width != w || b.height != h) {
        std::memset(b.pixels, 0, size_t(b.pitch) * size_t(screen.height()));
        b.width = w;
        b.height = h;
    }
    picture->width = w;
    picture->height = h;
    picture->format = AV_PIX_FMT_BGR0;
    picture->data[0] = b.pixels + size_t((screen.height() - h) / 2) * b.pitch +
        size_t((screen.width() - w) / 2) * 4;
    picture->linesize[0] = int(b.pitch);
    return sws_scale_frame(scaler, picture, f) >= 0;
}

// Convert the newest frame. The compositor shows the last commit at refresh.
void run()
{
    SwsContext *scaler = sws_alloc_context();
    AVFrame *picture = av_frame_alloc();
    if (scaler) {
        // One thread needs more than a 60 Hz period for 1080p on Cortex-A76.
        scaler->flags = SWS_FAST_BILINEAR;
        scaler->threads = 4;
    }
    commit(buffers[0], AV_NOPTS_VALUE);
    // The black frame proves the path before the first network packet.
    while (!ready.available() && wl_display_dispatch_queue(display, events) >= 0)
        ;
    for (;;) {
        AVFrame *f;
        {
            std::unique_lock guard(lock);
            wake.wait(guard, [] { return latest || done; });
            f = std::exchange(latest, nullptr);
        }
        if (!f)
            break;
        const int64_t begin = now_us();
        Buffer *b = nullptr;
        wl_display_dispatch_queue_pending(display, events);
        while (!b) {
            for (Buffer &i : buffers)
                if (!i.busy)
                    b = &i;
            if (!b && wl_display_dispatch_queue(display, events) < 0)
                break;
        }
        const bool ok = b && scaler && picture && convert(scaler, picture, f, *b);
        if (ok) {
            std::printf("convert,%" PRId64 ",%" PRId64 ",0\n", f->pts, begin);
            commit(*b, f->pts);
        }
        av_frame_free(&f);
        if (!ok) {
            std::lock_guard guard(lock);
            failed = true;
            break;
        }
    }
    av_frame_free(&picture);
    sws_free_context(&scaler);
    wl_display_roundtrip_queue(display, events);
}

class Window : public QRasterWindow {
    void paintEvent(QPaintEvent *) override
    {
        QPainter(this).fillRect(QRect({}, size()), Qt::black);
    }
};

} // namespace

int display_open(const char *path, const char *card)
{
    if (std::string(path) != "qt")
        return -1;
    const int fd = open(card ? card : "/dev/dri/card1", O_RDWR | O_CLOEXEC);
    if (fd < 0)
        return -1;
    for (Buffer &b : buffers)
        if (!allocate(fd, b)) {
            close(fd);
            return -1;
        }
    worker = std::thread(run);
    // The window can stay hidden. Do not wait without a limit.
    if (!ready.tryAcquire(1, 10000)) {
        std::fprintf(stderr, "the video surface was not presented\n");
        return -1;
    }
    ready.release();
    return 0;
}

int display_offer(const AVFrame *f)
{
    if (!worker.joinable())
        return 0;
    AVFrame *copy = av_frame_clone(f);
    if (!copy)
        return AVERROR(ENOMEM);
    std::lock_guard guard(lock);
    av_frame_free(&latest);
    latest = copy;
    wake.notify_one();
    return failed ? AVERROR(EIO) : 0;
}

int display_close(void)
{
    {
        std::lock_guard guard(lock);
        done = true;
        wake.notify_one();
    }
    if (worker.joinable() && ready.available())
        worker.join();
    else if (worker.joinable())
        worker.detach();
    av_frame_free(&latest);
    return failed ? -1 : 0;
}

int main(int argc, char **argv)
{
    if (argc < 4) // Clock calibration and decoding without output.
        return receiver_main(argc, argv);

    QGuiApplication app(argc, argv);
    auto *wayland = app.nativeInterface<QNativeInterface::QWaylandApplication>();
    if (!wayland)
        return 1;
    Window window;
    window.setCursor(Qt::BlankCursor);
    window.showFullScreen();
    display = wayland->display();
    events = wl_display_create_queue(display);
    auto *proxy = static_cast<wl_display *>(wl_proxy_create_wrapper(display));
    wl_proxy_set_queue(reinterpret_cast<wl_proxy *>(proxy), events);
    wl_registry *registry = wl_display_get_registry(proxy);
    wl_proxy_wrapper_destroy(proxy);
    wl_registry_add_listener(registry, &registry_listener, nullptr);
    wl_display_roundtrip_queue(display, events);
    auto *parent = static_cast<wl_surface *>(
        QGuiApplication::platformNativeInterface()->nativeResourceForWindow(
            "surface", &window));
    if (!compositor || !subcompositor || !dmabuf || !presentation || !parent)
        return 1;
    wp_presentation_add_listener(presentation, &clock_listener, nullptr);
    while (!window.isExposed())
        app.processEvents(QEventLoop::WaitForMoreEvents, 1000);
    if (window.devicePixelRatio() != 1) {
        std::fprintf(stderr, "set the display scale to 100%%\n");
        return 1;
    }
    screen = window.size();

    video = wl_compositor_create_surface(compositor);
    wl_subsurface *sub =
        wl_subcompositor_get_subsurface(subcompositor, video, parent);
    wl_subsurface_set_desync(sub);
    wl_region *region = wl_compositor_create_region(compositor);
    wl_region_add(region, 0, 0, screen.width(), screen.height());
    wl_surface_set_opaque_region(video, region);
    wl_region_destroy(region);
    // The Qt window receives the pointer events and hides the cursor.
    region = wl_compositor_create_region(compositor);
    wl_surface_set_input_region(video, region);
    wl_region_destroy(region);
    // The parent commit maps the subsurface.
    window.update();

    int rc = 1;
    QThread *receiver = QThread::create([&] { rc = receiver_main(argc, argv); });
    QObject::connect(receiver, &QThread::finished, &app, &QCoreApplication::quit);
    receiver->start();
    app.exec();
    receiver->wait();
    std::fflush(stdout);
    std::_Exit(rc);
}
