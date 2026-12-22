// SPDX-License-Identifier: MIT
// Copyright (c) 2026 EmberBSD contributors (AI-assisted).
// Full-screen Qt window with the video in its own Wayland surface. The frames
// are NV12 in linear buffers of the display controller. The controller can
// convert and scale them, so the compositor needs no GPU pass and no copy.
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

#include "color-representation-v1-client-protocol.h"
#include "linux-dmabuf-v1-client-protocol.h"
#include "presentation-time-client-protocol.h"
#include "single-pixel-buffer-v1-client-protocol.h"
#include "viewporter-client-protocol.h"

extern "C" {
#include <libavutil/imgutils.h>
#include "display.h"
#include "pace.h"
int receiver_main(int, char **);
}

namespace {

struct Buffer {
    wl_buffer *wl;
    uint8_t *pixels;
    uint32_t pitch;
    int dma, width, height;
    bool busy;
};

struct Shown {
    int64_t pts, arrival, need;
};

// One on screen, one queued in the compositor and one for the next frame.
Buffer buffers[4];
QSize screen;
wl_display *display;
wl_event_queue *events;
wl_compositor *compositor;
wl_subcompositor *subcompositor;
zwp_linux_dmabuf_v1 *dmabuf;
wp_presentation *presentation;
wp_viewporter *viewporter;
wp_single_pixel_buffer_manager_v1 *pixels;
wp_color_representation_manager_v1 *representations;
wl_surface *video;
wl_subsurface *place;
wp_viewport *viewport;
wp_color_representation_surface_v1 *representation;
QSemaphore ready;
bool prepared; // The worker thread only.

std::thread worker;
std::mutex lock;
std::condition_variable wake;
AVFrame *latest;
int64_t arrival;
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
        bind(viewporter, wp_viewporter_interface, 1);
        bind(pixels, wp_single_pixel_buffer_manager_v1_interface, 1);
        bind(representations, wp_color_representation_manager_v1_interface, 1);
    },
    [](void *, wl_registry *, uint32_t) {}};

const wl_buffer_listener buffer_listener = {
    [](void *data, wl_buffer *) { static_cast<Buffer *>(data)->busy = false; }};

void presented(void *data, struct wp_presentation_feedback *fb, uint32_t hi,
    uint32_t lo, uint32_t ns, uint32_t, uint32_t, uint32_t, uint32_t flags)
{
    const auto *shown = static_cast<Shown *>(data);
    const int64_t us = int64_t(uint64_t(hi) << 32 | lo) * 1000000 + ns / 1000;
    if (shown->arrival) {
        std::printf("flip,%" PRId64 ",%" PRId64 ",0\n", shown->pts, us);
        if (flags & WP_PRESENTATION_FEEDBACK_KIND_ZERO_COPY)
            std::printf("direct,%" PRId64 ",%" PRId64 ",0\n", shown->pts, us);
        pace_frame(shown->pts, shown->arrival, us, shown->need);
    } else {
        prepared = true;
    }
    delete shown;
    wp_presentation_feedback_destroy(fb);
}

// The compositor replaced the frame with a newer one before the refresh.
void discarded(void *data, struct wp_presentation_feedback *fb)
{
    const auto *shown = static_cast<Shown *>(data);
    if (!shown->arrival)
        prepared = true;
    delete shown;
    wp_presentation_feedback_destroy(fb);
}
const wp_presentation_feedback_listener feedback_listener = {
    [](void *, struct wp_presentation_feedback *, wl_output *) {}, presented,
    discarded};

// Storage for the largest picture that the display controller accepts.
bool allocate(int fd, Buffer &b)
{
    uint32_t handle;
    uint64_t size, offset;

    if (drmModeCreateDumbBuffer(fd, 1920, 1088 * 3 / 2, 8, 0, &handle, &b.pitch,
            &size) ||
        drmModeMapDumbBuffer(fd, handle, &offset) ||
        drmPrimeHandleToFD(fd, handle, DRM_CLOEXEC | DRM_RDWR, &b.dma))
        return false;
    void *map = mmap(nullptr, size, PROT_READ | PROT_WRITE, MAP_SHARED, fd,
        off_t(offset));
    if (map == MAP_FAILED)
        return false;
    b.pixels = static_cast<uint8_t *>(map);
    return true;
}

// Describe the storage as an NV12 picture of the size of the frame.
bool describe(Buffer &b, int w, int h)
{
    if (b.width == w && b.height == h)
        return true;
    if (b.wl)
        wl_buffer_destroy(b.wl);
    auto *params = zwp_linux_dmabuf_v1_create_params(dmabuf);
    for (uint32_t i = 0; i < 2; i++)
        zwp_linux_buffer_params_v1_add(params, b.dma, i, i * b.pitch * uint32_t(h),
            b.pitch, uint32_t(DRM_FORMAT_MOD_LINEAR >> 32),
            uint32_t(DRM_FORMAT_MOD_LINEAR));
    b.wl = zwp_linux_buffer_params_v1_create_immed(params, w, h,
        DRM_FORMAT_NV12, 0);
    zwp_linux_buffer_params_v1_destroy(params);
    b.width = w;
    b.height = h;
    return wl_buffer_add_listener(b.wl, &buffer_listener, &b) == 0;
}

// Fit the square-pixel picture. The black surface below fills the rest.
void fit(const AVFrame *f)
{
    static int width, height, colorspace = -1;
    int w = screen.width(), h = screen.height();

    if (width == f->width && height == f->height && colorspace == f->colorspace)
        return;
    width = f->width;
    height = f->height;
    colorspace = f->colorspace;
    if (int64_t(w) * f->height > int64_t(h) * f->width)
        w = int(int64_t(h) * f->width / f->height);
    else
        h = int(int64_t(w) * f->height / f->width);
    wp_viewport_set_destination(viewport, w, h);
    wl_subsurface_set_position(place, (screen.width() - w) / 2,
        (screen.height() - h) / 2);
    wp_color_representation_surface_v1_set_coefficients_and_range(representation,
        f->colorspace == AVCOL_SPC_BT709 ?
        WP_COLOR_REPRESENTATION_SURFACE_V1_COEFFICIENTS_BT709 :
        WP_COLOR_REPRESENTATION_SURFACE_V1_COEFFICIENTS_BT601,
        WP_COLOR_REPRESENTATION_SURFACE_V1_RANGE_LIMITED);
    wl_region *region = wl_compositor_create_region(compositor);
    wl_region_add(region, 0, 0, w, h);
    wl_surface_set_opaque_region(video, region);
    wl_region_destroy(region);
    // The parent applies the position with its next commit.
    QMetaObject::invokeMethod(qApp, [] {
        static_cast<QRasterWindow *>(
            QGuiApplication::allWindows().constFirst())->update();
    });
}

// Copy the luma plane and join the chroma planes.
bool convert(const AVFrame *f, Buffer &b)
{
    if (f->format != AV_PIX_FMT_YUV420P || f->color_range == AVCOL_RANGE_JPEG ||
        (f->width | f->height) & 1 || f->width > 1920 || f->height > 1088 ||
        !describe(b, f->width, f->height))
        return false;
    av_image_copy_plane(b.pixels, int(b.pitch), f->data[0], f->linesize[0],
        f->width, f->height);
    // The mapping is write-combining, so join each line in the cache first.
    for (int y = 0; y < f->height / 2; y++) {
        uint8_t line[1920];
        const uint8_t *u = f->data[1] + y * f->linesize[1];
        const uint8_t *v = f->data[2] + y * f->linesize[2];
        for (int x = 0; x < f->width / 2; x++) {
            line[2 * x] = u[x];
            line[2 * x + 1] = v[x];
        }
        std::memcpy(b.pixels + size_t(f->height + y) * b.pitch, line,
            size_t(f->width));
    }
    return true;
}

void commit(Buffer &b, const AVFrame *f, int64_t since, int64_t begin)
{
    // KWin takes the last commit at a fixed time before the refresh.
    static const int margin = qEnvironmentVariableIntValue("H264_MARGIN_US");
    const int64_t now = now_us();

    b.busy = true;
    if (since)
        std::printf("submit,%" PRId64 ",%" PRId64 ",0\n", f->pts, now);
    wp_presentation_feedback_add_listener(
        wp_presentation_feedback(presentation, video), &feedback_listener,
        new Shown{f->pts, since, now - begin + (margin ? margin : 6500)});
    fit(f);
    wl_surface_attach(video, b.wl, 0, 0);
    wl_surface_damage_buffer(video, 0, 0, INT32_MAX, INT32_MAX);
    wl_surface_commit(video);
    wl_display_flush(display);
}

bool show(const AVFrame *f, int64_t since)
{
    const int64_t begin = now_us();
    Buffer *b = nullptr;

    wl_display_dispatch_queue_pending(display, events);
    while (!b) {
        for (Buffer &i : buffers)
            if (!i.busy)
                b = &i;
        if (!b && wl_display_dispatch_queue(display, events) < 0)
            return false;
    }
    if (!convert(f, *b))
        return false;
    if (since)
        std::printf("convert,%" PRId64 ",%" PRId64 ",0\n", f->pts, begin);
    commit(*b, f, since, begin);
    return true;
}

// A small black picture proves the path before the first network packet.
bool prepare()
{
    AVFrame *f = av_frame_alloc();
    bool ok = false;

    if (!f)
        return false;
    f->width = f->height = 64;
    f->format = AV_PIX_FMT_YUV420P;
    if (av_frame_get_buffer(f, 0) == 0) {
        for (int i = 0; i < 3; i++)
            std::memset(f->data[i], i ? 128 : 16,
                size_t(f->linesize[i]) * (i ? 32 : 64));
        ok = show(f, 0);
    }
    av_frame_free(&f);
    while (ok && !prepared)
        ok = wl_display_dispatch_queue(display, events) >= 0;
    if (ok)
        ready.release();
    return ok;
}

// Show the newest frame. The compositor takes the last commit at refresh.
void run()
{
    bool ok = prepare();

    while (ok) {
        AVFrame *f;
        int64_t since;
        {
            std::unique_lock guard(lock);
            wake.wait(guard, [] { return latest || done; });
            f = std::exchange(latest, nullptr);
            since = arrival;
        }
        if (!f)
            break;
        ok = show(f, since);
        av_frame_free(&f);
    }
    if (!ok) {
        std::lock_guard guard(lock);
        failed = true;
    }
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
    pace_open(fd);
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
    arrival = now_us();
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
    if (!compositor || !subcompositor || !dmabuf || !presentation || !parent ||
        !viewporter || !pixels || !representations)
        return 1;
    wp_presentation_add_listener(presentation, &clock_listener, nullptr);
    while (!window.isExposed())
        app.processEvents(QEventLoop::WaitForMoreEvents, 1000);
    if (window.devicePixelRatio() != 1) {
        std::fprintf(stderr, "set the display scale to 100%%\n");
        return 1;
    }
    screen = window.size();

    // KWin skips a single black pixel behind the video. The Qt picture would
    // force a GPU pass, so this surface covers it.
    wl_surface *black = wl_compositor_create_surface(compositor);
    wl_subsurface_set_desync(
        wl_subcompositor_get_subsurface(subcompositor, black, parent));
    wp_viewport_set_destination(wp_viewporter_get_viewport(viewporter, black),
        screen.width(), screen.height());
    wl_region *region = wl_compositor_create_region(compositor);
    wl_region_add(region, 0, 0, screen.width(), screen.height());
    wl_surface_set_opaque_region(black, region);
    wl_region_destroy(region);
    wl_surface_attach(black,
        wp_single_pixel_buffer_manager_v1_create_u32_rgba_buffer(pixels, 0, 0, 0,
            UINT32_MAX), 0, 0);

    video = wl_compositor_create_surface(compositor);
    place = wl_subcompositor_get_subsurface(subcompositor, video, parent);
    wl_subsurface_set_desync(place);
    viewport = wp_viewporter_get_viewport(viewporter, video);
    representation = wp_color_representation_manager_v1_get_surface(
        representations, video);
    // The Qt window receives the pointer events and hides the cursor.
    region = wl_compositor_create_region(compositor);
    wl_surface_set_input_region(black, region);
    wl_surface_set_input_region(video, region);
    wl_region_destroy(region);
    wl_surface_commit(black);
    // The parent commit maps the subsurfaces.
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
