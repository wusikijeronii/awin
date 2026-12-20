#pragma once

#include <acul/event.hpp>
#include <acul/log.hpp>
#include <acul/point.hpp>
#include <acul/type_traits.hpp>
#include <acul/vector.hpp>
#include "mime_types.hpp"
#include "types.hpp"

#define AWIN_BACKEND_UNKNOWN -1
#define AWIN_BACKEND_X11     0
#define AWIN_BACKEND_WAYLAND 1
#define AWIN_TIMEOUT_INF     -1
#define AWIN_DONT_CARE       -1

namespace awin
{
    struct vid_mode
    {
        int width{};
        int height{};

        struct color
        {
            u8 r, g, b;
        } color_bits;
        int refresh_rate = 0;

        inline int bpp() const { return color_bits.r + color_bits.g + color_bits.b; }

        bool operator<(const vid_mode &rhs) const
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

        bool operator==(const vid_mode &rhs) const
        {
            return width == rhs.width && height == rhs.height && color_bits.r == rhs.color_bits.r &&
                   color_bits.g == rhs.color_bits.g && color_bits.b == rhs.color_bits.b &&
                   refresh_rate == rhs.refresh_rate;
        }
    };

    struct monitor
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

    struct color_hint
    {
        bool enabled{false};
        u8 a{255};
        u8 r{0};
        u8 g{0};
        u8 b{0};
    };

    inline constexpr color_hint make_color_hint(u8 r, u8 g, u8 b, u8 a = 255)
    {
        return color_hint{.enabled = true, .a = a, .r = r, .g = g, .b = b};
    }

    // A window entity in the windowing system
    class window
    {
    public:
        // initialize a window with a title, dimensions, and creation flags.
        AWIN_EXPORT explicit window(const acul::string &title, i32 width = AWIN_DONT_CARE, i32 height = AWIN_DONT_CARE,
                                    window_flags flags = AWIN_DEFAULT_FLAGS);

        // destroy the window
        AWIN_EXPORT void destroy();

        // get the window title
        AWIN_EXPORT acul::string title() const;

        // set the window title
        AWIN_EXPORT void title(const acul::string &title);

        // returns the width of the window.
        acul::ipoint32 dimensions() const { return _data->dimenstions; }

        // check if the window has decorations
        inline bool decorated() const { return (_data->flags & window_flags::decorated) != 0; }

        // check if the window is resizable.
        inline bool resizable() const { return (_data->flags & window_flags::resizable) != 0; }

        // check if the window is in fullscreen mode.
        bool fullscreen() const { return (_data->flags & window_flags::fullscreen) != 0; }

        // enable fullscreen mode.
        AWIN_EXPORT void enable_fullscreen();

        // disable fullscreen mode.
        AWIN_EXPORT void disable_fullscreen();

        // get the current cursor position.
        AWIN_EXPORT acul::ipoint32 cursor_position() const;

        // set the cursor position
        AWIN_EXPORT void cursor_position(acul::ipoint32 position);

        // show the cursor.
        AWIN_EXPORT void show_cursor();

        // hide the cursor.
        AWIN_EXPORT void hide_cursor();

        // check if the cursor is hidden.
        inline bool is_cursor_hidden() const { return _data->state_flags & window_state_flags::cursor_hidden; }

        // set cursor
        inline void set_cursor(cursor *cursor) { _data->cursor = cursor; }

        // check if the window is focused.
        inline bool focused() const { return _data->state_flags & window_state_flags::focused; }

        // check whether the owner may update this window surface from the main render loop.
        inline bool accepts_surface_update() const
        {
            constexpr auto mask = window_state_flags::accepts_surface_update | window_state_flags::ready_to_close;
            return (_data->state_flags & mask) == window_state_flags::accepts_surface_update &&
                   !(_data->flags & (window_flags::minimized | window_flags::hidden));
        }

        // check whether the window is currently inside an active resize series.
        inline bool is_active_resizing() const { return _data->state_flags & window_state_flags::active_resizing; }

        // check if the window is minimized.
        inline bool minimized() const { return _data->flags & window_flags::minimized; }

        // minimize the window
        AWIN_EXPORT void minimize();

        // check if the window is maximized.
        inline bool maximized() const { return _data->flags & window_flags::maximized; }

        // maximize the window
        AWIN_EXPORT void maximize();

        // check if the window is hidden.
        inline bool hidden() const { return _data->flags & window_flags::hidden; }

        // get the window's resize limits.
        inline acul::ipoint32 resize_limit() const { return _data->resize_limit; }

        // set the window's resize limits.
        void resize_limit(acul::ipoint32 size)
        {
            _data->resize_limit = size;
            update_resize_limit();
        }

        // check if the window is ready to be closed.
        inline bool ready_to_close() const { return _data->state_flags & window_state_flags::ready_to_close; }

        // change the window's ready-to-close state.
        inline void ready_to_close(bool ready_to_close)
        {
            set_window_state_flag(_data->state_flags, window_state_flags::ready_to_close, ready_to_close);
        }

        // show the window if it is hidden.
        AWIN_EXPORT void show_window();

        // hide the window
        AWIN_EXPORT void hide_window();

        // get current window position
        AWIN_EXPORT acul::ipoint32 position() const;

        // set window position
        AWIN_EXPORT void position(acul::ipoint32 position);

        // center the window to the parent
        AWIN_EXPORT void center_window();

    private:
        window_data *_data;

        AWIN_EXPORT void update_resize_limit();
        friend window_data *get_window_data(const window &);
    };

    // updates the event registry by associating different types of window events with their listeners.
    // this function gathers listeners for various event types like mouse clicks, keyboard input,
    // focus changes, etc., and registers them to corresponding events. this allows the system
    // to efficiently dispatch events to the appropriate listeners as they occur.
    // specific actions are taken for different platforms (e.g., windows-specific event listeners)
    // to ensure compatibility and proper handling across different operating systems.
    AWIN_EXPORT void update_events();

    // data structures and platform-specific functions that are utilized by internal window API and offer secure data
    // exchange with external API interfaces.
    namespace platform
    {
        // initializes the platform-specific components and sets up the windowing system environment.
        bool init_platform();

        // initializes the timer subsystem to enable precise time management for various window-related operations.
        void init_timer();

        // retrieves the current time value from the timer subsystem, which is crucial for time-dependent calculations.
        u64 get_time_value();

        // retrieves the timer frequency, an essential parameter for accurate time-based calculations.
        u64 get_time_frequency();

        // performs cleanup and releases platform-specific resources associated with the windowing system environment.
        void destroy_platform();

        // A utility function responsible for processing keyboard input events specific to a particular window
        // implementation. it manages key presses, releases, and key modifiers, facilitating their propagation to the
        // appropriate event handlers.
        void input_key(window_data *data, io::key key, io::key_press_state action, io::key_mode mods);
    } // namespace platform

    // events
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
            drop = 0xAE069EBAE57673CF,
            scroll = 0x0D66A892FC053357,
            dpi_changed = 0x37516DB961C1BF7A,
            monitor_change = 0x32F251D7114348D8,
            minimize = 0x16AB16E6670A5AC2,
            maximize = 0x0A8C9013D84CEC08,
            resize = 0x1FB82ED0F4C701CB,
            move = 0x2A5416AB994F5AAE
        };
    }; // namespace event_id

    struct resize_flags_scope
    {
        enum enum_type : u8
        {
            none = 0x0,
            repeat = 0x1,
            repeat_begin = 0x2,
            repeat_end = 0x4
        };
    };

    ACUL_ENUM_FLAGS(resize_flags);

    // Offer and payload spans are valid only during synchronous dispatch.
    struct drop_event : public acul::events::event
    {
        class window *window;
        drag_phase phase;
        acul::ipoint32 position;
        acul::span<const mime_type> offer;
        data_payload payload;

        drop_event(class window *window, drag_phase phase, acul::ipoint32 position, acul::span<const mime_type> offer,
                   data_payload payload)
            : event(event_id::drop), window(window), phase(phase), position(position), offer(offer), payload(payload)
        {
        }

        mime_type accepted_type() const { return _accepted; }
        void accept(mime_type type) const
        {
            if (!_accepted) _accepted = type;
        }

    private:
        mutable mime_type _accepted = 0;
    };

    // represents a focus change event in a window.
    struct focus_event : public acul::events::event
    {
        // pointer to the associated window object.
        class window *window;

        // whether the window is focused or not.
        bool focused;

        explicit focus_event(class window *window = nullptr, bool focused = false)
            : event(event_id::focus), window(window), focused(focused)
        {
        }
    };

    // represents a character input event in a window.
    struct char_input_event : public acul::events::event
    {
        class window *window; // pointer to the associated window object.
        u32 char_code;        // unicode character code.

        explicit char_input_event(class window *window = nullptr, u32 char_code = 0)
            : event(event_id::char_input), window(window), char_code(char_code)
        {
        }
    };

    // represents a keyboard input event in a window.
    struct key_input_event : acul::events::event
    {
        class window *window;       // pointer to the associated window object.
        io::key key;                // the key involved in the event.
        io::key_press_state action; // the action (press, release, repeat) associated with the key.
        io::key_mode mods;          // the key modifiers associated with the key.

        explicit key_input_event(class window *window = nullptr, io::key key = io::key::unknown,
                                 io::key_press_state action = io::key_press_state::release,
                                 io::key_mode mods = io::key_mode::none)
            : event(event_id::key_input), window(window), key(key), action(action), mods(mods)
        {
        }
    };

    // represents a mouse click event in a window.
    struct mouse_click_event : public acul::events::event
    {
        class window *window;       // pointer to the associated window object.
        io::mouse_key button;       // the mouse button involved in the event.
        io::key_press_state action; // the action (press, release, repeat) associated with the key.
        io::key_mode mods;          // the key modifiers associated with the key.

        explicit mouse_click_event(class window *window = nullptr, io::mouse_key button = io::mouse_key::unknown,
                                   io::key_press_state action = io::key_press_state::release,
                                   io::key_mode mods = io::key_mode::none)
            : event(event_id::mouse_click), window(window), button(button), action(action), mods(mods)
        {
        }
    };

    // represents a mouse position event in a window. this one is dispatchted when the mouse enters or leaves the
    // window.
    struct mouse_enter_event : public acul::events::event
    {
        class window *window; // pointer to the associated window object.
        bool entered;         // whether the mouse entered or left the window.

        explicit mouse_enter_event(class window *window = nullptr, bool entered = false)
            : event(event_id::mouse_enter), window(window), entered(entered)
        {
        }
    };

    // represents a window state change event in a window.
    struct state_event : public acul::events::event
    {
        class window *window; // pointer to the associated window object.
        bool state;           // the new state.

        explicit state_event(u64 id, class window *window = nullptr, bool state = false)
            : event(id), window(window), state(state)
        {
        }
    };

    // represents a position change event in a window.
    struct pos_event : public acul::events::event
    {
        class window *window;    // pointer to the associated window object.
        acul::ipoint32 position; // the new position.

        explicit pos_event(u64 id = 0, class window *window = nullptr, acul::ipoint32 position = {})
            : event(id), window(window), position(position)
        {
        }
    };

    struct resize_event : public acul::events::event
    {
        class window *window;
        acul::ipoint32 position;
        resize_flags flags;

        explicit resize_event(class window *window = nullptr, acul::ipoint32 position = {},
                              resize_flags flags = resize_flags::none)
            : event(event_id::resize), window(window), position(position), flags(flags)
        {
        }
    };

    // represents a scroll event in a window.
    struct scroll_event : public acul::events::event
    {
        class window *window; // pointer to the associated window object.
        f32 h;                // the horizontal scroll value.
        f32 v;                // the vertical scroll value.

        explicit scroll_event(class window *window = nullptr, f32 hscroll = 0.0f, f32 vscroll = 0.0f)
            : event(event_id::scroll), window(window), h(hscroll), v(vscroll)
        {
        }
    };

    // represents a DPI change event in a window.
    struct dpi_change_event : public acul::events::event
    {
        class window *window; // pointer to the associated window object.
        acul::fpoint32 dpi;

        explicit dpi_change_event(class window *window = nullptr, f32 x_dpi = 0.0f, f32 y_dpi = 0.0f)
            : event(event_id::dpi_changed), window(window), dpi(x_dpi, y_dpi)
        {
        }
    };

    struct monitor_change_event : public acul::events::event
    {
        class window *window;
        const struct monitor *monitor;

        explicit monitor_change_event(class window *window = nullptr, const struct monitor *monitor = nullptr)
            : event(event_id::monitor_change), window(window), monitor(monitor)
        {
        }
    };

    // get the time elapsed since library initialization in seconds as a floating-point value.
    AWIN_EXPORT f64 get_time();

    // set the window library initialization time to the specified value in seconds.
    AWIN_EXPORT void set_time(f64 time);

    AWIN_EXPORT void set_timeout(f64 timeout = AWIN_TIMEOUT_INF);

    // retrieves monitor list cached during platform initialization.
    AWIN_EXPORT const acul::vector<monitor> &get_monitors();

    // retrieves the primary monitor. returns nullptr if no monitors are available.
    // returned pointer is valid until monitor list is repolled or library is destroyed.
    AWIN_EXPORT const monitor *get_primary_monitor();

    // retrieves the current monitor for the given window. returns primary monitor as fallback.
    AWIN_EXPORT const monitor *get_window_monitor(const window &window);

    // retrieves all supported video modes for the given monitor.
    AWIN_EXPORT acul::vector<vid_mode> get_monitor_video_modes(const monitor *monitor);

    // retrieves the current video mode for the given monitor.
    AWIN_EXPORT vid_mode get_monitor_video_mode(const monitor *monitor);

    // processes all pending events in the event queue. this function checks the state
    // of all windows and other event sources, processes those events, and returns
    // control after all events have been processed. typically used in an application's
    // update loop to handle events as they occur.
    AWIN_EXPORT void poll_events();

    // waits for new events to occur and processes them as soon as they appear.
    // unlike pollEvents, this function blocks the execution of the program until
    // new events are available. useful in situations where you want to conserve CPU
    // usage when the application is idle or when you need to wait for user input
    // without continuously polling.
    AWIN_EXPORT void wait_events();

    // waits for events with a global timeout and processes them. if no events occur
    // within the given timeout period, the function returns. this is useful for
    // scenarios where you want to wait for events but also perform some other action
    // if no events occur within a certain time frame, such as updating the UI or
    // handling non-event-related logic.
    AWIN_EXPORT void wait_events_timeout();

    // pushes an empty event to the event queue.
    AWIN_EXPORT void push_empty_event();

    // retrieves the current dots per inch (DPI) value of the display.
    AWIN_EXPORT f32 get_dpi(const window &window);

    // get the client area size
    AWIN_EXPORT acul::ipoint32 get_window_size(const window &window);

    // get the size used to restore the native window bounds.
    AWIN_EXPORT acul::ipoint32 get_window_size_origin(const window &window);

    // get text string from the clipboard buffer
    AWIN_EXPORT acul::string get_clipboard_string(const window &window);

    // set text string in the clipboard buffer
    AWIN_EXPORT void set_clipboard_string(const window &window, const acul::string &text);

    // sets one-shot background color for the next created window. pass nullptr to clear pending hint.
    AWIN_EXPORT void set_next_window_hints(const color_hint *background);

    struct init_config
    {
        acul::events::dispatcher *events_dispatcher = nullptr;
        acul::log::log_service *log_service = nullptr;
        acul::log::logger_base *logger = nullptr;
        u32 platform_flags = 0;
    };

    // initialize the library.
    AWIN_EXPORT void init_library(const init_config &config);

    // destroy the library and release associated resources.
    AWIN_EXPORT void destroy_library();

#ifndef _WIN32
    AWIN_EXPORT void set_window_icon(window &window, const acul::vector<image> &images);
#endif

    AWIN_EXPORT window_flags get_window_flags(const window &window);
} // namespace awin
