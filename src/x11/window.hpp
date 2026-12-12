#pragma once

#include <X11/Xlib.h>
#include <acul/pair.hpp>
#include <acul/string/string.hpp>
#include <awin/awin.hpp>
#include <poll.h>

namespace awin::platform::x11
{
    struct x11_window_data final : window_data
    {
        ::Window window = 0, parent = 0;
        XIC ic;
        Colormap colormap;
        acul::ipoint window_pos;
        struct
        {
            bool active{false};
            bool candidate{false};
            f64 last_time{0.0};
            acul::ipoint32 last_dimensions{};
        } resize_tracker;
        // The time of the last KeyPress event per keycode, for discarding
        // duplicate key events generated for some keys by ibus
        Time key_press_times[256] = {0};
    };

    // Push contents of our selection to clipboard manager
    void push_selection_to_manager_x11();

    void create_input_context(x11_window_data *window_data);

    bool create_window(window_data *window_data, const acul::string &title, i32 width, i32 height, window_flags flags);

    bool wait_for_x11_event(f64 *timeout);

    void show_window(window_data *window_data);
    void hide_window(window_data *window_data);

    acul::string get_window_title(window_data *window_data);
    void set_window_title(window_data *window_data, const acul::string &title);

    void enable_fullscreen(window_data *window_data);
    void disable_fullscreen(window_data *window_data);

    acul::ipoint32 get_cursor_position(window_data *window_data);
    void set_cursor_position(window_data *window_data, acul::ipoint32 position);

    void hide_cursor(window_data *window_data);
    void show_cursor(window *, window_data *window_data);

    acul::ipoint32 get_window_position(window_data *window);
    void set_window_position(window_data *window, acul::ipoint32 position);
    void center_window(window_data *window);
    void update_resize_limit(window_data *window);

    void minimize_window(window_data *window);
    void maximize_window(window_data *window);

    void destroy(window_data *);

    void poll_events();
    void wait_events();
    void wait_events_timeout();
    void push_empty_event();

    f32 get_dpi(window_data *);
    acul::ipoint32 get_window_size(const window &window);

    acul::string get_clipboard_string();
    void set_clipboard_string(const acul::string &text);

    void set_window_icon(window_data *, const acul::vector<image> &);
} // namespace awin::platform::x11