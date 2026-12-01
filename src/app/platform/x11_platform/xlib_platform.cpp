#include "app/platform/x11_platform/xlib_platform.h"

#include <X11/Xatom.h>
#include <X11/Xutil.h>
#include <X11/extensions/Xrandr.h>

#include <algorithm>
#include <vector>
#include <utility>

#include <unistd.h>

namespace gargantua::platform {
namespace {

bool readActiveOutputs(Display* display, std::vector<OutputGeometry>& outputs, std::string& error) {
    outputs.clear();
    int count = 0;
    XRRMonitorInfo* monitors = XRRGetMonitors(display, DefaultRootWindow(display), True, &count);
    if (!monitors || count <= 0) {
        if (monitors) XRRFreeMonitors(monitors);
        error = "XRandR reports no active monitor outputs.";
        return false;
    }

    outputs.reserve(static_cast<size_t>(count));
    for (int i = 0; i < count; ++i) {
        char* atom_name = XGetAtomName(display, monitors[i].name);
        if (!atom_name) continue;

        OutputGeometry output;
        output.name = atom_name;
        output.x = monitors[i].x;
        output.y = monitors[i].y;
        output.width = monitors[i].width;
        output.height = monitors[i].height;
        output.primary = monitors[i].primary != False;
        XFree(atom_name);

        if (!output.name.empty() && output.width > 0 && output.height > 0)
            outputs.push_back(std::move(output));
    }
    XRRFreeMonitors(monitors);

    if (outputs.empty()) {
        error = "XRandR returned no usable active monitor geometry.";
        return false;
    }
    return true;
}

void setAtomList(Display* display, Window window, const char* property_name,
                 const std::vector<const char*>& atom_names) {
    std::vector<Atom> atoms;
    atoms.reserve(atom_names.size());
    for (const char* name : atom_names) atoms.push_back(XInternAtom(display, name, False));

    const Atom property = XInternAtom(display, property_name, False);
    XChangeProperty(display, window, property, XA_ATOM, 32, PropModeReplace,
                    reinterpret_cast<const unsigned char*>(atoms.data()), static_cast<int>(atoms.size()));
}

void setWindowProperties(Display* display, Window window, const std::string& title) {
    const Atom net_wm_name = XInternAtom(display, "_NET_WM_NAME", False);
    const Atom utf8_string = XInternAtom(display, "UTF8_STRING", False);
    XChangeProperty(display, window, net_wm_name, utf8_string, 8, PropModeReplace,
                    reinterpret_cast<const unsigned char*>(title.c_str()), static_cast<int>(title.size()));
    XStoreName(display, window, title.c_str());

    const unsigned long pid = static_cast<unsigned long>(getpid());
    XChangeProperty(display, window, XInternAtom(display, "_NET_WM_PID", False), XA_CARDINAL, 32,
                    PropModeReplace, reinterpret_cast<const unsigned char*>(&pid), 1);

    setAtomList(display, window, "_NET_WM_WINDOW_TYPE", {"_NET_WM_WINDOW_TYPE_DESKTOP"});
    setAtomList(display, window, "_NET_WM_STATE",
                {"_NET_WM_STATE_BELOW", "_NET_WM_STATE_STICKY", "_NET_WM_STATE_SKIP_TASKBAR",
                 "_NET_WM_STATE_SKIP_PAGER"});

    XClassHint class_hint{};
    class_hint.res_name = const_cast<char*>("purple-hole-wallpapers");
    class_hint.res_class = const_cast<char*>("PurpleHoleWallpapers");
    XSetClassHint(display, window, &class_hint);
}

}  // namespace

bool selectOutputGeometry(const std::vector<OutputGeometry>& outputs, const std::string& requested_name,
                          OutputGeometry& selected, std::string& error) {
    error.clear();
    if (outputs.empty()) {
        error = "No active XRandR outputs were provided.";
        return false;
    }

    if (!requested_name.empty()) {
        const auto found = std::find_if(outputs.begin(), outputs.end(), [&requested_name](const OutputGeometry& output) {
            return output.name == requested_name;
        });
        if (found == outputs.end()) {
            error = "Requested XRandR output was not found: " + requested_name;
            return false;
        }
        selected = *found;
        return true;
    }

    const auto primary = std::find_if(outputs.begin(), outputs.end(),
                                      [](const OutputGeometry& output) { return output.primary; });
    selected = primary != outputs.end() ? *primary : outputs.front();
    return true;
}

XlibPlatform::~XlibPlatform() {
    shutdown();
}

bool XlibPlatform::initialize(const Config& config, std::string& error) {
    error.clear();
    if (display_) {
        error = "XlibPlatform is already initialized.";
        return false;
    }

    last_error_.clear();
    close_requested_ = false;
    requested_output_ = config.output_name;
    display_ = XOpenDisplay(nullptr);
    if (!display_) {
        error = "Could not open the X11 display; check DISPLAY and the current session.";
        last_error_ = error;
        return false;
    }

    if (!XRRQueryExtension(display_, &randr_event_base_, &randr_error_base_)) {
        error = "The X11 server does not expose the XRandR extension.";
        last_error_ = error;
        shutdown();
        return false;
    }

    int randr_major = 1;
    int randr_minor = 5;
    if (!XRRQueryVersion(display_, &randr_major, &randr_minor) ||
        randr_major < 1 || (randr_major == 1 && randr_minor < 5)) {
        error = "XRandR 1.5 or newer is required for monitor geometry.";
        last_error_ = error;
        shutdown();
        return false;
    }

    std::vector<OutputGeometry> outputs;
    if (!readActiveOutputs(display_, outputs, error)) {
        last_error_ = error;
        shutdown();
        return false;
    }
    if (!selectOutputGeometry(outputs, requested_output_, output_, error)) {
        last_error_ = error;
        shutdown();
        return false;
    }

    width_ = output_.width;
    height_ = output_.height;

    const Window root = DefaultRootWindow(display_);
    XRRSelectInput(display_, root, RRScreenChangeNotifyMask | RROutputChangeNotifyMask | RRCrtcChangeNotifyMask);

    XSetWindowAttributes attributes{};
    attributes.background_pixel = BlackPixel(display_, DefaultScreen(display_));
    attributes.event_mask = StructureNotifyMask | ExposureMask | PointerMotionMask | EnterWindowMask |
                            LeaveWindowMask | ButtonPressMask | ButtonReleaseMask;
    window_ = XCreateWindow(display_, root, output_.x, output_.y, static_cast<unsigned int>(width_),
                            static_cast<unsigned int>(height_), 0, CopyFromParent, InputOutput, CopyFromParent,
                            CWBackPixel | CWEventMask, &attributes);
    if (window_ == None) {
        error = "XCreateWindow failed for the selected output.";
        last_error_ = error;
        shutdown();
        return false;
    }

    setWindowProperties(display_, window_, config.window_title.empty() ? "GARGANTUA-Δ9" : config.window_title);

    wm_protocols_ = XInternAtom(display_, "WM_PROTOCOLS", False);
    wm_delete_window_ = XInternAtom(display_, "WM_DELETE_WINDOW", False);
    Atom protocols[] = {wm_delete_window_};
    XSetWMProtocols(display_, window_, protocols, 1);

    XMapWindow(display_, window_);
    XFlush(display_);
    return true;
}

void XlibPlatform::shutdown() noexcept {
    if (display_ && window_ != None) {
        XDestroyWindow(display_, window_);
        XFlush(display_);
    }
    window_ = None;
    if (display_) XCloseDisplay(display_);
    display_ = nullptr;

    wm_protocols_ = None;
    wm_delete_window_ = None;
    randr_event_base_ = -1;
    randr_error_base_ = -1;
    width_ = 0;
    height_ = 0;
    close_requested_ = false;
    requested_output_.clear();
    output_ = {};
}

bool XlibPlatform::refreshOutputGeometry(Event& event) {
    std::vector<OutputGeometry> outputs;
    std::string error;
    if (!readActiveOutputs(display_, outputs, error)) {
        last_error_ = error;
        close_requested_ = true;
        event.type = EventType::OutputUnavailable;
        return true;
    }

    OutputGeometry selected;
    if (!selectOutputGeometry(outputs, requested_output_, selected, error)) {
        last_error_ = error;
        close_requested_ = true;
        event.type = EventType::OutputUnavailable;
        return true;
    }

    const bool changed = selected.name != output_.name || selected.x != output_.x || selected.y != output_.y ||
                         selected.width != output_.width || selected.height != output_.height;
    if (!changed) return false;

    output_ = std::move(selected);

    // XMoveResizeWindow is asynchronous. Keep width_/height_ as the actual client-window
    // extent until the matching ConfigureNotify arrives; the RandR output geometry is
    // already available separately through output_.
    XMoveResizeWindow(display_, window_, output_.x, output_.y,
                      static_cast<unsigned int>(output_.width),
                      static_cast<unsigned int>(output_.height));
    XFlush(display_);

    event.type = EventType::OutputChanged;
    event.width = width_;
    event.height = height_;
    return true;
}

bool XlibPlatform::pollEvent(Event& event) {
    event = {};
    if (!display_ || window_ == None) return false;

    while (XPending(display_) > 0) {
        XEvent native_event{};
        XNextEvent(display_, &native_event);

        if (randr_event_base_ >= 0 && native_event.type == randr_event_base_ + RRScreenChangeNotify) {
            XRRUpdateConfiguration(&native_event);
            if (refreshOutputGeometry(event)) return true;
            continue;
        }
        if (randr_event_base_ >= 0 && native_event.type == randr_event_base_ + RRNotify) {
            if (refreshOutputGeometry(event)) return true;
            continue;
        }

        if (native_event.type == ClientMessage && native_event.xclient.window == window_ &&
            native_event.xclient.message_type == wm_protocols_ &&
            static_cast<Atom>(native_event.xclient.data.l[0]) == wm_delete_window_) {
            close_requested_ = true;
            event.type = EventType::CloseRequested;
            return true;
        }

        if (native_event.type == DestroyNotify && native_event.xdestroywindow.window == window_) {
            window_ = None;
            close_requested_ = true;
            event.type = EventType::CloseRequested;
            return true;
        }

        if (native_event.type == Expose && native_event.xexpose.window == window_) {
            event.type = EventType::Exposed;
            return true;
        }

        if (native_event.type == ConfigureNotify && native_event.xconfigure.window == window_) {
            width_ = native_event.xconfigure.width;
            height_ = native_event.xconfigure.height;
            event.type = EventType::Resized;
            event.width = width_;
            event.height = height_;
            return true;
        }

        if (native_event.type == MotionNotify && native_event.xmotion.window == window_) {
            event.type = EventType::PointerMoved;
            event.x = native_event.xmotion.x;
            event.y = native_event.xmotion.y;
            return true;
        }

        if (native_event.type == EnterNotify && native_event.xcrossing.window == window_) {
            event.type = EventType::PointerEntered;
            event.x = native_event.xcrossing.x;
            event.y = native_event.xcrossing.y;
            return true;
        }

        if (native_event.type == LeaveNotify && native_event.xcrossing.window == window_) {
            event.type = EventType::PointerLeft;
            event.x = native_event.xcrossing.x;
            event.y = native_event.xcrossing.y;
            return true;
        }

        if ((native_event.type == ButtonPress || native_event.type == ButtonRelease) &&
            native_event.xbutton.window == window_) {
            event.type = native_event.type == ButtonPress ? EventType::ButtonPressed : EventType::ButtonReleased;
            event.x = native_event.xbutton.x;
            event.y = native_event.xbutton.y;
            event.button = native_event.xbutton.button;
            return true;
        }
    }
    return false;
}

bool XlibPlatform::queryPointer(PointerPosition& position) const {
    if (!display_ || window_ == None) return false;

    Window root_return = None;
    Window child_return = None;
    int root_x = 0;
    int root_y = 0;
    int window_x = 0;
    int window_y = 0;
    unsigned int mask = 0;
    if (!XQueryPointer(display_, DefaultRootWindow(display_), &root_return, &child_return,
                       &root_x, &root_y, &window_x, &window_y, &mask))
        return false;

    position.x = root_x - output_.x;
    position.y = root_y - output_.y;
    position.inside = position.x >= 0 && position.y >= 0 &&
                      position.x < output_.width && position.y < output_.height;
    return true;
}

}  // namespace gargantua::platform
