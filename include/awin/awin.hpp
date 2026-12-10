/***********************************************************************************
 * App3D Window Library
 * A library for creating and managing 3D windows within the App3D environment.
 * ----------------------------------------------------------------------------------
 * Copyright (c) 2023, Wusiki Jeronii <wusikijeronii@gmail.com>
 ***********************************************************************************/

#ifndef APP_AWIN_AWIN_H
#define APP_AWIN_AWIN_H

#include <acul/type_traits.hpp>
#include <acul/event.hpp>
#include <acul/log.hpp>
#include <acul/point.hpp>
#include <acul/vector.hpp>
#include "types.hpp"

#define AWIN_BACKEND_UNKNOWN -1
#define AWIN_BACKEND_X11     0
#define AWIN_BACKEND_WAYLAND 1
#define AWIN_TIMEOUT_INF     -1
#define AWIN_DONT_CARE       -1

namespace awin
{
    struct VidMode
    {
        int width{};
        int height{};
        struct Color
        {
            u8 r, g, b;
        } color_bits;
        int refresh_rate = 0;

        inline int bpp() const { return color_bits.r + color_bits.g + color_bits.b; }

        bool operator<(const VidMode &rhs) const
        {
            const int lhs_bpp = bpp();
            const int rhs_bpp = rhs.bpp();
            if (lhs_bpp != rhs_bpp) return lhs_bpp < rhs_bpp;

            const int lhs_area = width * height;
            const int rhs_area = rhs.width * rhs.height;
            if (lhs_area != rhs_area) return lhs_area < rhs_area;
            if (width != rhs.width) return width < rhs.width;
            return refresh_rate < rhs.refresh_rate;
        }

        bool operator==(const VidMode &rhs) const
        {
            return width == rhs.width && height == rhs.height && color_bits.r == rhs.color_bits.r &&
                   color_bits.g == rhs.color_bits.g && color_bits.b == rhs.color_bits.b &&
                   refresh_rate == rhs.refresh_rate;
        }
    };

    struct Monitor
    {
        acul::string name;
        acul::string system_name;
        acul::ipoint32 position;
        acul::ipoint32 work_position;
        acul::ipoint32 dimensions;
        acul::ipoint32 work_dimensions;
        acul::ipoint32 physical_size_mm;
        acul::fpoint32 content_scale{1.f, 1.f};
    };

    struct ColorHint
    {
        bool enabled{false};
        u8 a{255};
        u8 r{0};
        u8 g{0};
        u8 b{0};
    };

    inline constexpr ColorHint make_color_hint(u8 r, u8 g, u8 b, u8 a = 255)
    {
        return ColorHint{.enabled = true, .a = a, .r = r, .g = g, .b = b};
    }

    // A window entity in the windowing system
    class Window
    {
    public:
        // Initialize a window with a title, dimensions, and creation flags.
        AWIN_EXPORT explicit Window(const acul::string &title, i32 width = AWIN_DONT_CARE, i32 height = AWIN_DONT_CARE,
                                    WindowFlags flags = AWIN_DEFAULT_FLAGS);

        // Destroy the window
        AWIN_EXPORT void destroy();

        // Get the window title
        AWIN_EXPORT acul::string title() const;

        // Set the window title
        AWIN_EXPORT void title(const acul::string &title);

        // Returns the width of the window.
        acul::ipoint32 dimensions() const { return _data->dimenstions; }

        // Check if the window has decorations
        inline bool decorated() const { return (_data->flags & WindowFlagBits::decorated) != 0; }

        // Check if the window is resizable.
        inline bool resizable() const { return (_data->flags & WindowFlagBits::resizable) != 0; }

        // Check if the window is in fullscreen mode.
        bool fullscreen() const { return (_data->flags & WindowFlagBits::fullscreen) != 0; }

        // Enable fullscreen mode.
        AWIN_EXPORT void enable_fullscreen();

        // Disable fullscreen mode.
        AWIN_EXPORT void disable_fullscreen();

        // Get the current cursor position.
        AWIN_EXPORT acul::ipoint32 cursor_position() const;

        // Set the cursor position
        AWIN_EXPORT void cursor_position(acul::ipoint32 position);

        // Show the cursor.
        AWIN_EXPORT void show_cursor();

        // Hide the cursor.
        AWIN_EXPORT void hide_cursor();

        // Check if the cursor is hidden.
        inline bool is_cursor_hidden() const { return _data->state_flags & WindowStateFlagBits::cursor_hidden; }

        // Set cursor
        inline void set_cursor(Cursor *cursor) { _data->cursor = cursor; }

        // Check if the window is focused.
        inline bool focused() const { return _data->state_flags & WindowStateFlagBits::focused; }

        // Check whether the owner may update this window surface from the main render loop.
        inline bool accepts_surface_update() const
        {
            return _data->state_flags & WindowStateFlagBits::accepts_surface_update;
        }

        // Check whether the window is currently inside an active resize series.
        inline bool is_active_resizing() const { return _data->state_flags & WindowStateFlagBits::active_resizing; }

        // Check if the window is minimized.
        inline bool minimized() const { return _data->flags & WindowFlagBits::minimized; }

        // Minimize the window
        AWIN_EXPORT void minimize();

        // Check if the window is maximized.
        inline bool maximized() const { return _data->flags & WindowFlagBits::maximized; }

        // Maximize the window
        AWIN_EXPORT void maximize();

        // Check if the window is hidden.
        inline bool hidden() const { return _data->flags & awin::WindowFlagBits::hidden; }

        // Get the window's resize limits.
        inline acul::ipoint32 resize_limit() const { return _data->resize_limit; }

        // Set the window's resize limits.
        void resize_limit(acul::ipoint32 size)
        {
            _data->resize_limit = size;
            update_resize_limit();
        }

        // Check if the window is ready to be closed.
        inline bool ready_to_close() const { return _data->state_flags & WindowStateFlagBits::ready_to_close; }

        // Change the window's ready-to-close state.
        inline void ready_to_close(bool ready_to_close)
        {
            set_window_state_flag(_data->state_flags, WindowStateFlagBits::ready_to_close, ready_to_close);
        }

        // Show the window if it is hidden.
        AWIN_EXPORT void show_window();

        // Hide the window
        AWIN_EXPORT void hide_window();

        // Get current window position
        AWIN_EXPORT acul::ipoint32 position() const;

        // Set window position
        AWIN_EXPORT void position(acul::ipoint32 position);

        // Center the window to the parent
        AWIN_EXPORT void center_window();

    private:
        WindowData *_data;

        AWIN_EXPORT void update_resize_limit();
        friend WindowData *get_window_data(const Window &);
    };

    // Updates the event registry by associating different types of window events with their listeners.
    // This function gathers listeners for various event types like mouse clicks, keyboard input,
    // focus changes, etc., and registers them to corresponding events. This allows the system
    // to efficiently dispatch events to the appropriate listeners as they occur.
    // Specific actions are taken for different platforms (e.g., Windows-specific event listeners)
    // to ensure compatibility and proper handling across different operating systems.
    AWIN_EXPORT void update_events();

    // Data structures and platform-specific functions that are utilized by internal Window API and offer secure data
    // exchange with external API interfaces.
    namespace platform
    {
        // Initializes the platform-specific components and sets up the windowing system environment.
        bool init_platform();

        // Initializes the timer subsystem to enable precise time management for various window-related operations.
        void init_timer();

        // Retrieves the current time value from the timer subsystem, which is crucial for time-dependent calculations.
        u64 get_time_value();

        // Retrieves the timer frequency, an essential parameter for accurate time-based calculations.
        u64 get_time_frequency();

        // Performs cleanup and releases platform-specific resources associated with the windowing system environment.
        void destroy_platform();

        // A utility function responsible for processing keyboard input events specific to a particular window
        // implementation. It manages key presses, releases, and key modifiers, facilitating their propagation to the
        // appropriate event handlers.
        void input_key(WindowData *data, io::Key key, io::KeyPressState action, io::KeyMode mods);
    } // namespace platform

    // Events
    namespace event_id
    {
        enum : u64
        {
            unknown = 0x0,
            focus = 0x05AC2ABF9E301AD1,
            char_input = 0x0B37F6873EA5B017,
            key_input = 0x0E8A91707EFCEB90,
            mouse_click = 0x06254FC551B67986,
            mouse_enter = 0x1DFE0E9A4D85B1EE,
            mouse_move_delta = 0x15F068FC45DB86CE,
            mouse_move = 0x037E8253212E7276,
            scroll = 0x0D66A892FC053357,
            dpi_changed = 0x37516DB961C1BF7A,
            monitor_change = 0x32F251D7114348D8,
            minimize = 0x16AB16E6670A5AC2,
            maximize = 0x0A8C9013D84CEC08,
            resize = 0x1FB82ED0F4C701CB,
            move = 0x2A5416AB994F5AAE
        };
    }; // namespace event_id

    struct ResizeFlagBits
    {
        enum enum_type : u8
        {
            none = 0x0,
            repeat = 0x1,
            repeat_begin = 0x2,
            repeat_end = 0x4
        };

        using flag_bitmask = acul::true_type;
    };

    using ResizeFlags = acul::flags<ResizeFlagBits>;

    // Represents a focus change event in a window.
    struct FocusEvent : public acul::events::event
    {
        // Pointer to the associated Window object.
        awin::Window *window;

        // Whether the window is focused or not.
        bool focused;

        explicit FocusEvent(awin::Window *window = nullptr, bool focused = false)
            : event(event_id::focus), window(window), focused(focused)
        {
        }
    };

    // Represents a character input event in a window.
    struct CharInputEvent : public acul::events::event
    {
        awin::Window *window; // Pointer to the associated Window object.
        u32 char_code;        // Unicode character code.

        explicit CharInputEvent(awin::Window *window = nullptr, u32 char_code = 0)
            : event(event_id::char_input), window(window), char_code(char_code)
        {
        }
    };

    // Represents a keyboard input event in a window.
    struct KeyInputEvent : acul::events::event
    {
        awin::Window *window;     // Pointer to the associated Window object.
        io::Key key;              // The key involved in the event.
        io::KeyPressState action; // The action (press, release, repeat) associated with the key.
        io::KeyMode mods;         // The key modifiers associated with the key.

        explicit KeyInputEvent(awin::Window *window = nullptr, io::Key key = io::Key::unknown,
                               io::KeyPressState action = io::KeyPressState::release, io::KeyMode mods = io::KeyMode{})
            : event(event_id::key_input), window(window), key(key), action(action), mods(mods)
        {
        }
    };

    // Represents a mouse click event in a window.
    struct MouseClickEvent : public acul::events::event
    {
        awin::Window *window;     // Pointer to the associated Window object.
        io::MouseKey button;      // The mouse button involved in the event.
        io::KeyPressState action; // The action (press, release, repeat) associated with the key.
        io::KeyMode mods;         // The key modifiers associated with the key.

        explicit MouseClickEvent(awin::Window *window = nullptr, io::MouseKey button = io::MouseKey::unknown,
                                 io::KeyPressState action = io::KeyPressState::release,
                                 io::KeyMode mods = io::KeyMode{})
            : event(event_id::mouse_click), window(window), button(button), action(action), mods(mods)
        {
        }
    };

    // Represents a mouse position event in a window. This one is dispatchted when the mouse enters or leaves the
    // window.
    struct MouseEnterEvent : public acul::events::event
    {
        awin::Window *window; // Pointer to the associated Window object.
        bool entered;         // Whether the mouse entered or left the window.

        explicit MouseEnterEvent(awin::Window *window = nullptr, bool entered = false)
            : event(event_id::mouse_enter), window(window), entered(entered)
        {
        }
    };

    // Represents a window state change event in a window.
    struct StateEvent : public acul::events::event
    {
        awin::Window *window; // Pointer to the associated Window object.
        bool state;           // The new state.

        explicit StateEvent(u64 id, awin::Window *window = nullptr, bool state = false)
            : event(id), window(window), state(state)
        {
        }
    };

    // Represents a position change event in a window.
    struct PosEvent : public acul::events::event
    {
        awin::Window *window;    // Pointer to the associated Window object.
        acul::ipoint32 position; // The new position.

        explicit PosEvent(u64 id = 0, awin::Window *window = nullptr, acul::ipoint32 position = {})
            : event(id), window(window), position(position)
        {
        }
    };

    struct ResizeEvent : public acul::events::event
    {
        awin::Window *window;
        acul::ipoint32 position;
        ResizeFlags flags;

        explicit ResizeEvent(awin::Window *window = nullptr, acul::ipoint32 position = {},
                             ResizeFlags flags = ResizeFlagBits::none)
            : event(event_id::resize), window(window), position(position), flags(flags)
        {
        }
    };

    // Represents a scroll event in a window.
    struct ScrollEvent : public acul::events::event
    {
        awin::Window *window; // Pointer to the associated Window object.
        f32 h;                // The Horizontal scroll value.
        f32 v;                // The Vertical scroll value.

        explicit ScrollEvent(awin::Window *window = nullptr, f32 hscroll = 0.0f, f32 vscroll = 0.0f)
            : event(event_id::scroll), window(window), h(hscroll), v(vscroll)
        {
        }
    };

    // Represents a DPI change event in a window.
    struct DpiChangedEvent : public acul::events::event
    {
        awin::Window *window; // Pointer to the associated Window object.
        acul::fpoint32 dpi;

        explicit DpiChangedEvent(awin::Window *window = nullptr, f32 x_dpi = 0.0f, f32 y_dpi = 0.0f)
            : event(event_id::dpi_changed), window(window), dpi(x_dpi, y_dpi)
        {
        }
    };

    struct MonitorChangeEvent : public acul::events::event
    {
        awin::Window *window;
        const Monitor *monitor;

        explicit MonitorChangeEvent(awin::Window *window = nullptr, const Monitor *monitor = nullptr)
            : event(event_id::monitor_change), window(window), monitor(monitor)
        {
        }
    };

    // Get the time elapsed since library initialization in seconds as a floating-point value.
    AWIN_EXPORT f64 get_time();

    // Set the window library initialization time to the specified value in seconds.
    AWIN_EXPORT void set_time(f64 time);

    AWIN_EXPORT void set_timeout(f64 timeout = AWIN_TIMEOUT_INF);

    // Retrieves monitor list cached during platform initialization.
    AWIN_EXPORT const acul::vector<Monitor> &get_monitors();

    // Retrieves the primary monitor. Returns nullptr if no monitors are available.
    // Returned pointer is valid until monitor list is repolled or library is destroyed.
    AWIN_EXPORT const Monitor *get_primary_monitor();

    // Retrieves the current monitor for the given window. Returns primary monitor as fallback.
    AWIN_EXPORT const Monitor *get_window_monitor(const Window &window);

    // Retrieves all supported video modes for the given monitor.
    AWIN_EXPORT acul::vector<VidMode> get_monitor_video_modes(const Monitor *monitor);

    // Retrieves the current video mode for the given monitor.
    AWIN_EXPORT VidMode get_monitor_video_mode(const Monitor *monitor);

    // Processes all pending events in the event queue. This function checks the state
    // of all windows and other event sources, processes those events, and returns
    // control after all events have been processed. Typically used in an application's
    // update loop to handle events as they occur.
    AWIN_EXPORT void poll_events();

    // Waits for new events to occur and processes them as soon as they appear.
    // Unlike pollEvents, this function blocks the execution of the program until
    // new events are available. Useful in situations where you want to conserve CPU
    // usage when the application is idle or when you need to wait for user input
    // without continuously polling.
    AWIN_EXPORT void wait_events();

    // Waits for events with a global timeout and processes them. If no events occur
    // within the given timeout period, the function returns. This is useful for
    // scenarios where you want to wait for events but also perform some other action
    // if no events occur within a certain time frame, such as updating the UI or
    // handling non-event-related logic.
    AWIN_EXPORT void wait_events_timeout();

    // Pushes an empty event to the event queue.
    AWIN_EXPORT void push_empty_event();

    // Retrieves the current dots per inch (DPI) value of the display.
    AWIN_EXPORT f32 get_dpi(const Window &window);

    // Get the client area size
    AWIN_EXPORT acul::ipoint32 get_window_size(const Window &window);

    // Get the size used to restore the native window bounds.
    AWIN_EXPORT acul::ipoint32 get_window_size_origin(const Window &window);

    // Get text string from the clipboard buffer
    AWIN_EXPORT acul::string get_clipboard_string(const Window &window);

    // Set text string in the clipboard buffer
    AWIN_EXPORT void set_clipboard_string(const Window &window, const acul::string &text);

    // Sets one-shot background color for the next created window. Pass nullptr to clear pending hint.
    AWIN_EXPORT void set_next_window_hints(const ColorHint *background);

    struct InitConfig
    {
        acul::events::dispatcher *events_dispatcher = nullptr;
        acul::log::log_service *log_service = nullptr;
        acul::log::logger_base *logger = nullptr;
        u32 platform_flags = 0;
    };

    // Initialize the library.
    AWIN_EXPORT void init_library(const InitConfig &config);

    // Destroy the library and release associated resources.
    AWIN_EXPORT void destroy_library();

#ifndef _WIN32
    AWIN_EXPORT void set_window_icon(Window &window, const acul::vector<Image> &images);
#endif

    AWIN_EXPORT WindowFlags get_window_flags(const Window &window);
} // namespace awin

#endif
