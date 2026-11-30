#include "app/platform/x11_platform/xlib_platform.h"

#include <X11/Xatom.h>
#include <X11/Xlib.h>

#include <charconv>
#include <chrono>
#include <iostream>
#include <string>
#include <system_error>
#include <thread>

namespace {

using gargantua::platform::Event;
using gargantua::platform::EventType;
using gargantua::platform::PointerPosition;
using gargantua::platform::XlibPlatform;

struct Options {
    unsigned int seconds = 0;
    std::string output_name;
    bool help = false;
};

void printUsage(const char* executable) {
    std::cout << "Usage: " << executable
              << " --seconds 1..30 [--output XRANDR_OUTPUT]\n"
                 "Creates a temporary black desktop window and closes it automatically.\n"
                 "Use only in an X11 session. The window covers the selected output while running.\n";
}

bool parseOptions(int argc, char** argv, Options& options) {
    for (int i = 1; i < argc; ++i) {
        const std::string argument = argv[i];
        if (argument == "--help" || argument == "-h") {
            options.help = true;
            return true;
        }
        if (argument == "--seconds") {
            if (++i >= argc) {
                std::cerr << "Missing value for --seconds.\n";
                return false;
            }
            const std::string value = argv[i];
            unsigned int seconds = 0;
            const auto result = std::from_chars(value.data(), value.data() + value.size(), seconds);
            if (result.ec != std::errc{} || result.ptr != value.data() + value.size() ||
                seconds < 1 || seconds > 30) {
                std::cerr << "--seconds must be an integer from 1 through 30.\n";
                return false;
            }
            options.seconds = seconds;
            continue;
        }
        if (argument == "--output") {
            if (++i >= argc || argv[i][0] == '\0') {
                std::cerr << "Missing value for --output.\n";
                return false;
            }
            options.output_name = argv[i];
            continue;
        }
        std::cerr << "Unknown argument: " << argument << '\n';
        return false;
    }

    if (options.seconds == 0) {
        std::cerr << "An explicit --seconds value is required.\n";
        return false;
    }
    return true;
}

bool propertyContainsAtom(Display* display, Window window, const char* property_name,
                          const char* expected_atom_name) {
    const Atom property = XInternAtom(display, property_name, True);
    const Atom expected_atom = XInternAtom(display, expected_atom_name, True);
    if (property == None || expected_atom == None) return false;

    Atom actual_type = None;
    int actual_format = 0;
    unsigned long item_count = 0;
    unsigned long bytes_after = 0;
    unsigned char* raw_data = nullptr;
    const int status = XGetWindowProperty(display, window, property, 0, 64, False, XA_ATOM,
                                          &actual_type, &actual_format, &item_count,
                                          &bytes_after, &raw_data);
    bool found = false;
    if (status == Success && actual_type == XA_ATOM && actual_format == 32 && raw_data) {
        const auto* atoms = reinterpret_cast<const Atom*>(raw_data);
        for (unsigned long i = 0; i < item_count; ++i) {
            if (atoms[i] == expected_atom) {
                found = true;
                break;
            }
        }
    }
    if (raw_data) XFree(raw_data);
    return found;
}

bool checkProperty(Display* display, Window window, const char* property,
                   const char* expected_atom) {
    const bool present = propertyContainsAtom(display, window, property, expected_atom);
    std::cout << (present ? "[OK]   " : "[FAIL] ") << property << " contains "
              << expected_atom << '\n';
    return present;
}

const char* eventName(EventType type) {
    switch (type) {
        case EventType::NoEvent: return "NoEvent";
        case EventType::CloseRequested: return "CloseRequested";
        case EventType::Exposed: return "Exposed";
        case EventType::Resized: return "Resized";
        case EventType::PointerMoved: return "PointerMoved";
        case EventType::PointerEntered: return "PointerEntered";
        case EventType::PointerLeft: return "PointerLeft";
        case EventType::ButtonPressed: return "ButtonPressed";
        case EventType::ButtonReleased: return "ButtonReleased";
        case EventType::OutputChanged: return "OutputChanged";
        case EventType::OutputUnavailable: return "OutputUnavailable";
    }
    return "Unknown";
}

}  // namespace

int main(int argc, char** argv) {
    Options options;
    if (!parseOptions(argc, argv, options)) {
        printUsage(argv[0]);
        return 2;
    }
    if (options.help) {
        printUsage(argv[0]);
        return 0;
    }

    XlibPlatform platform;
    XlibPlatform::Config config;
    config.output_name = options.output_name;
    config.window_title = "GARGANTUA-Delta9 Xlib smoke test (temporary black window)";

    std::string error;
    if (!platform.initialize(config, error)) {
        std::cerr << "[FAIL] XlibPlatform::initialize: " << error << '\n';
        return 1;
    }

    Display* display = platform.display();
    const Window window = platform.window();
    XSync(display, False);

    std::cout << "X11 display: " << DisplayString(display) << '\n';
    std::cout << "Selected output: " << platform.output().name << " at "
              << platform.output().x << ',' << platform.output().y << " "
              << platform.output().width << 'x' << platform.output().height << '\n';
    std::cout << "Window ID: 0x" << std::hex << window << std::dec << '\n';

    // Give the window manager a short opportunity to process the MapRequest.
    XWindowAttributes attributes{};
    bool attributes_available = false;
    const auto map_deadline = std::chrono::steady_clock::now() + std::chrono::seconds(2);
    do {
        XSync(display, False);
        attributes_available = XGetWindowAttributes(display, window, &attributes) != 0;
        if (attributes_available && attributes.map_state == IsViewable) break;
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    } while (std::chrono::steady_clock::now() < map_deadline);

    const bool mapped = attributes_available && attributes.map_state == IsViewable;
    std::cout << (mapped ? "[OK]   " : "[FAIL] ")
              << "window map state is "
              << (attributes_available && attributes.map_state == IsViewable ? "IsViewable" :
                  attributes_available && attributes.map_state == IsUnviewable ? "IsUnviewable" :
                  "IsUnmapped")
              << '\n';

    Window geometry_root = None;
    int geometry_x = 0;
    int geometry_y = 0;
    unsigned int geometry_width = 0;
    unsigned int geometry_height = 0;
    unsigned int border_width = 0;
    unsigned int depth = 0;
    int root_x = 0;
    int root_y = 0;
    Window child = None;
    const bool geometry_available =
        XGetGeometry(display, window, &geometry_root, &geometry_x, &geometry_y,
                     &geometry_width, &geometry_height, &border_width, &depth) != 0 &&
        XTranslateCoordinates(display, window, DefaultRootWindow(display), 0, 0,
                              &root_x, &root_y, &child) != False;
    const bool geometry_matches = geometry_available &&
        root_x == platform.output().x && root_y == platform.output().y &&
        geometry_width == static_cast<unsigned int>(platform.output().width) &&
        geometry_height == static_cast<unsigned int>(platform.output().height);
    std::cout << (geometry_matches ? "[OK]   " : "[FAIL] ")
              << "window geometry: ";
    if (geometry_available) {
        std::cout << root_x << ',' << root_y << ' '
                  << geometry_width << 'x' << geometry_height;
    } else {
        std::cout << "query failed";
    }
    std::cout << " (expected " << platform.output().x << ',' << platform.output().y << ' '
              << platform.output().width << 'x' << platform.output().height << ")\n";

    bool ewmh_ok = true;
    ewmh_ok &= checkProperty(display, window, "_NET_WM_WINDOW_TYPE", "_NET_WM_WINDOW_TYPE_DESKTOP");
    ewmh_ok &= checkProperty(display, window, "_NET_WM_STATE", "_NET_WM_STATE_BELOW");
    ewmh_ok &= checkProperty(display, window, "_NET_WM_STATE", "_NET_WM_STATE_STICKY");
    ewmh_ok &= checkProperty(display, window, "_NET_WM_STATE", "_NET_WM_STATE_SKIP_TASKBAR");
    ewmh_ok &= checkProperty(display, window, "_NET_WM_STATE", "_NET_WM_STATE_SKIP_PAGER");

    PointerPosition pointer;
    if (platform.queryPointer(pointer)) {
        std::cout << "Pointer on selected output: " << pointer.x << ',' << pointer.y
                  << " inside=" << (pointer.inside ? "yes" : "no") << '\n';
    } else {
        std::cout << "[WARN] XQueryPointer did not return a pointer position.\n";
    }

    std::cout << "Temporary desktop window is active for " << options.seconds
              << " second(s). It will close automatically.\n";

    unsigned int events_seen = 0;
    bool output_unavailable = false;
    const auto stop_at = std::chrono::steady_clock::now() +
                         std::chrono::seconds(options.seconds);
    while (std::chrono::steady_clock::now() < stop_at && !platform.closeRequested()) {
        Event event;
        while (platform.pollEvent(event)) {
            ++events_seen;
            std::cout << "Event: " << eventName(event.type);
            if (event.type == EventType::Resized || event.type == EventType::OutputChanged) {
                std::cout << " " << event.width << 'x' << event.height;
            } else if (event.type == EventType::OutputUnavailable) {
                output_unavailable = true;
                std::cout << " (" << platform.lastError() << ')';
            } else if (event.type == EventType::PointerMoved || event.type == EventType::PointerEntered ||
                       event.type == EventType::PointerLeft) {
                std::cout << " at " << event.x << ',' << event.y;
            }
            std::cout << '\n';
            if (event.type == EventType::CloseRequested ||
                event.type == EventType::OutputUnavailable) {
                break;
            }
        }
        if (platform.closeRequested()) break;
        std::this_thread::sleep_for(std::chrono::milliseconds(8));
    }

    std::cout << "Events observed: " << events_seen << '\n';
    if (platform.closeRequested()) {
        std::cout << "Window loop stopped by a close request or output removal.\n";
    } else {
        std::cout << "Smoke-test timeout reached; closing the temporary window.\n";
    }
    platform.shutdown();

    if (!mapped || !geometry_matches || !ewmh_ok || output_unavailable) {
        std::cerr << "Xlib window smoke test reported a failed check.\n";
        return 1;
    }
    std::cout << "Xlib window smoke test: initial checks passed.\n";
    return 0;
}
