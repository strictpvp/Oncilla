#include "overlay/window_tracker.hpp"
#include "core/keys.hpp"

#include <xcb/randr.h>
#include <xcb/res.h>

#include <chrono>
#include <cstdlib>
#include <cstring>
#include <memory>

namespace {
struct Free {
    void operator()(void* pointer) const {
        std::free(pointer);
    }
};

template <typename T>
std::unique_ptr<T, Free> own(T* reply) {
    return std::unique_ptr<T, Free>(reply);
}
}

// LWJGL 2 is X11-only, so on Wayland the game window lives in XWayland
struct WindowTracker::Display {
    Display();
    ~Display();

    bool connected() const;
    xcb_atom_t atom(const char* name) const;
    xcb_window_t activeGame(int pid) const;
    int ownerPid(xcb_window_t window) const;

    xcb_connection_t* connection = nullptr;
    xcb_window_t root = 0;
    int screenNumber = 0;
    xcb_atom_t activeWindow = 0;
};

WindowTracker::WindowTracker() : display(std::make_unique<Display>()) {
}

WindowTracker::~WindowTracker() = default;

bool WindowTracker::connected() const {
    return display->connected();
}

WindowTracker::Display::Display() {
    connection = xcb_connect(nullptr, &screenNumber);
    if (!connected()) return;
    auto screens = xcb_setup_roots_iterator(xcb_get_setup(connection));
    for (int i = 0; i < screenNumber && screens.rem > 1; i++) {
        xcb_screen_next(&screens);
    }
    root = screens.data->root;
    activeWindow = atom("_NET_ACTIVE_WINDOW");
}

WindowTracker::Display::~Display() {
    xcb_disconnect(connection);
}

bool WindowTracker::Display::connected() const {
    return !xcb_connection_has_error(connection);
}

bool WindowTracker::composited() const {
    if (!connected()) return false;
    std::string name = "_NET_WM_CM_S" + std::to_string(display->screenNumber);
    auto owner = own(xcb_get_selection_owner_reply(display->connection, xcb_get_selection_owner(display->connection, display->atom(name.c_str())), nullptr));
    return owner && owner->owner;
}

xcb_atom_t WindowTracker::Display::atom(const char* name) const {
    auto reply = own(xcb_intern_atom_reply(connection, xcb_intern_atom(connection, 0, std::strlen(name), name), nullptr));
    return reply ? reply->atom : xcb_atom_t{XCB_ATOM_NONE};
}

int WindowTracker::Display::ownerPid(xcb_window_t window) const {
    xcb_res_client_id_spec_t spec{window, XCB_RES_CLIENT_ID_MASK_LOCAL_CLIENT_PID};
    auto reply = own(xcb_res_query_client_ids_reply(connection, xcb_res_query_client_ids(connection, 1, &spec), nullptr));
    if (!reply) return 0;
    for (auto ids = xcb_res_query_client_ids_ids_iterator(reply.get()); ids.rem; xcb_res_client_id_value_next(&ids)) {
        if (ids.data->spec.mask & XCB_RES_CLIENT_ID_MASK_LOCAL_CLIENT_PID && xcb_res_client_id_value_value_length(ids.data) > 0) return static_cast<int>(*xcb_res_client_id_value_value(ids.data));
    }
    return 0;
}

xcb_window_t WindowTracker::Display::activeGame(int pid) const {
    if (pid <= 0 || !connected()) return 0;
    auto property = own(xcb_get_property_reply(connection, xcb_get_property(connection, 0, root, activeWindow, XCB_ATOM_WINDOW, 0, 1), nullptr));
    if (!property || xcb_get_property_value_length(property.get()) < 4) return 0;
    xcb_window_t window = *static_cast<xcb_window_t*>(xcb_get_property_value(property.get()));
    return window && ownerPid(window) == pid ? window : 0;
}

std::array<std::uint8_t, 256> WindowTracker::keys(int pid) const {
    std::array<std::uint8_t, 256> pressed{};
    if (!display->activeGame(pid)) return pressed;
    auto keymap = own(xcb_query_keymap_reply(display->connection, xcb_query_keymap(display->connection), nullptr));
    // X key codes are evdev codes plus 8
    for (int code = 8; keymap && code < 256; code++) {
        int key = lwjglKey(code - 8);
        if (key && keymap->keys[code / 8] & 1 << code % 8) pressed[key] = 1;
    }
    return pressed;
}

// The pointer state only follows real input, so events sent by sendButton do not show up here
MouseButtons WindowTracker::buttons(int pid) const {
    xcb_window_t window = display->activeGame(pid);
    if (!window) return {};
    auto pointer = own(xcb_query_pointer_reply(display->connection, xcb_query_pointer(display->connection, window), nullptr));
    if (!pointer) return {};
    return {(pointer->mask & XCB_BUTTON_MASK_1) != 0, (pointer->mask & XCB_BUTTON_MASK_3) != 0};
}

// The game reads this from its X11 event queue exactly like a hardware click
void WindowTracker::sendButton(int pid, MouseButton button, bool down) const {
    xcb_window_t window = display->activeGame(pid);
    auto pointer = window ? own(xcb_query_pointer_reply(display->connection, xcb_query_pointer(display->connection, window), nullptr)) : nullptr;
    if (!pointer) return;
    auto time = std::chrono::steady_clock::now().time_since_epoch();
    xcb_button_press_event_t event{};
    event.response_type = down ? XCB_BUTTON_PRESS : XCB_BUTTON_RELEASE;
    event.detail = button == MouseButton::Left ? XCB_BUTTON_INDEX_1 : XCB_BUTTON_INDEX_3;
    event.time = static_cast<xcb_timestamp_t>(std::chrono::duration_cast<std::chrono::milliseconds>(time).count());
    event.root = display->root;
    event.event = window;
    event.root_x = pointer->root_x;
    event.root_y = pointer->root_y;
    event.event_x = pointer->win_x;
    event.event_y = pointer->win_y;
    event.state = pointer->mask;
    event.same_screen = 1;
    // An empty event mask delivers to the client that created the window
    xcb_send_event(display->connection, 0, window, XCB_EVENT_MASK_NO_EVENT, reinterpret_cast<const char*>(&event));
    xcb_flush(display->connection);
}

std::optional<WindowTracker::Placement> WindowTracker::locate(int pid) const {
    xcb_window_t window = display->activeGame(pid);
    if (!window) return std::nullopt;

    auto geometry = own(xcb_get_geometry_reply(display->connection, xcb_get_geometry(display->connection, window), nullptr));
    auto origin = own(xcb_translate_coordinates_reply(display->connection, xcb_translate_coordinates(display->connection, window, display->root, 0, 0), nullptr));
    auto monitors = own(xcb_randr_get_monitors_reply(display->connection, xcb_randr_get_monitors(display->connection, display->root, 1), nullptr));
    if (!geometry || !origin || !monitors) return std::nullopt;

    QRectF rectangle(origin->dst_x, origin->dst_y, geometry->width, geometry->height);
    for (auto monitor = xcb_randr_get_monitors_monitors_iterator(monitors.get()); monitor.rem; xcb_randr_monitor_info_next(&monitor)) {
        QRectF bounds(monitor.data->x, monitor.data->y, monitor.data->width, monitor.data->height);
        if (bounds.isEmpty() || !bounds.contains(rectangle.center())) continue;
        auto name = own(xcb_get_atom_name_reply(display->connection, xcb_get_atom_name(display->connection, monitor.data->name), nullptr));
        if (!name) return std::nullopt;
        return Placement{
            QString::fromUtf8(xcb_get_atom_name_name(name.get()), xcb_get_atom_name_name_length(name.get())),
            QRectF((rectangle.x() - bounds.x()) / bounds.width(), (rectangle.y() - bounds.y()) / bounds.height(), rectangle.width() / bounds.width(), rectangle.height() / bounds.height()),
        };
    }
    return std::nullopt;
}
