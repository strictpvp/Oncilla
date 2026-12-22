#include "overlay/surface.hpp"

#include <LayerShellQt/window.h>

#include <QGuiApplication>
#include <QWindow>

#include <wayland-client.h>

#include <cstring>

namespace {
bool hasLayerShell() {
    auto* application = qApp->nativeInterface<QNativeInterface::QWaylandApplication>();
    if (!application) return false;
    wl_display* display = application->display();
    // Query on a separate queue to leave Qt's event queue alone
    wl_event_queue* queue = wl_display_create_queue(display);
    auto* wrapper = static_cast<wl_display*>(wl_proxy_create_wrapper(display));
    wl_proxy_set_queue(reinterpret_cast<wl_proxy*>(wrapper), queue);
    wl_registry* registry = wl_display_get_registry(wrapper);
    wl_proxy_wrapper_destroy(wrapper);

    bool found = false;
    static constexpr wl_registry_listener listener = {
        [](void* data, wl_registry*, uint32_t, const char* interface, uint32_t) {
            if (std::strcmp(interface, "zwlr_layer_shell_v1") == 0) *static_cast<bool*>(data) = true;
        },
        [](void*, wl_registry*, uint32_t) {
        },
    };
    wl_registry_add_listener(registry, &listener, &found);
    wl_display_roundtrip_queue(display, queue);
    wl_registry_destroy(registry);
    wl_event_queue_destroy(queue);
    return found;
}

bool onWayland() {
    return QGuiApplication::platformName().startsWith("wayland");
}
}

QString surface::problem(const WindowTracker& tracker) {
    bool wayland = onWayland();
    if (!tracker.connected()) return wayland ? "Cannot connect to XWayland." : "Cannot connect to the X server.";
    if (wayland && !hasLayerShell()) return "This compositor has no layer-shell support. Use KWin or a wlroots-based one.";
    if (!wayland && !tracker.composited()) return "X11 needs a running compositor such as picom.";
    return {};
}

QString surface::monitor(const QScreen& screen) {
    return screen.name();
}

void surface::prepare(QWidget& window, QScreen* screen) {
    bool wayland = onWayland();
    window.setWindowFlags(Qt::FramelessWindowHint | Qt::WindowTransparentForInput | Qt::WindowDoesNotAcceptFocus | (wayland ? Qt::Window : Qt::BypassWindowManagerHint));
    window.setGeometry(screen->geometry());
    window.setScreen(screen);
    if (!wayland) return;

    window.winId();
    using Layer = LayerShellQt::Window;
    Layer* layer = Layer::get(window.windowHandle());
    layer->setScope("oncilla");
    layer->setLayer(Layer::LayerOverlay);
    layer->setAnchors(Layer::Anchors(Layer::AnchorTop | Layer::AnchorBottom | Layer::AnchorLeft | Layer::AnchorRight));
    layer->setExclusiveZone(-1);
    layer->setKeyboardInteractivity(Layer::KeyboardInteractivityNone);
    layer->setActivateOnShow(false);
    layer->setScreen(screen);
}
