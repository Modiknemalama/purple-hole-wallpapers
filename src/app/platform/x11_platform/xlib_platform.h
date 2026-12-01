#ifndef GARGANTUA_XLIB_PLATFORM_H
#define GARGANTUA_XLIB_PLATFORM_H

#include <X11/Xlib.h>

#include <string>
#include <vector>

namespace gargantua::platform {

struct OutputGeometry {
    std::string name;
    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;
    bool primary = false;
};

// Select an exact named output, or the primary output when requested_name is empty.
// If the server does not report a primary output, the first active output is used.
bool selectOutputGeometry(const std::vector<OutputGeometry>& outputs, const std::string& requested_name,
                          OutputGeometry& selected, std::string& error);

struct PointerPosition {
    int x = 0;  // Pixels local to the selected output; may be outside its bounds.
    int y = 0;
    bool inside = false;
};

enum class EventType {
    NoEvent,
    CloseRequested,
    Exposed,
    Resized,
    PointerMoved,
    PointerEntered,
    PointerLeft,
    ButtonPressed,
    ButtonReleased,
    OutputChanged,
    OutputUnavailable,
};

struct Event {
    EventType type = EventType::NoEvent;
    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;
    unsigned int button = 0;  // X11 button number: 1=left, 2=middle, 3=right.
};

class XlibPlatform {
   public:
    struct Config {
        std::string output_name;  // Empty selects the primary active output.
        std::string window_title = "GARGANTUA-Δ9";
    };

    XlibPlatform() = default;
    ~XlibPlatform();

    XlibPlatform(const XlibPlatform&) = delete;
    XlibPlatform& operator=(const XlibPlatform&) = delete;
    XlibPlatform(XlibPlatform&&) = delete;
    XlibPlatform& operator=(XlibPlatform&&) = delete;

    // Creates the native desktop window and subscribes to RandR changes.
    // The returned Display* and Window remain owned by this object.
    bool initialize(const Config& config, std::string& error);
    void shutdown() noexcept;

    // Returns one recognized pending event. Unknown X events are consumed internally.
    bool pollEvent(Event& event);
    bool queryPointer(PointerPosition& position) const;

    void requestClose() noexcept { close_requested_ = true; }
    bool closeRequested() const noexcept { return close_requested_; }
    bool initialized() const noexcept { return display_ != nullptr && window_ != None; }

    Display* display() const noexcept { return display_; }
    Window window() const noexcept { return window_; }
    const OutputGeometry& output() const noexcept { return output_; }
    // Actual X11 client-window extent; updated only by ConfigureNotify.
    int width() const noexcept { return width_; }
    int height() const noexcept { return height_; }
    const std::string& lastError() const noexcept { return last_error_; }

   private:
    bool refreshOutputGeometry(Event& event);

    Display* display_ = nullptr;
    Window window_ = None;
    Atom wm_protocols_ = None;
    Atom wm_delete_window_ = None;
    int randr_event_base_ = -1;
    int randr_error_base_ = -1;
    int width_ = 0;
    int height_ = 0;
    bool close_requested_ = false;
    std::string requested_output_;
    std::string last_error_;
    OutputGeometry output_;
};

}  // namespace gargantua::platform

#endif  // GARGANTUA_XLIB_PLATFORM_H
