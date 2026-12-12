#pragma once

#include <acul/string/string.hpp>
#include <awin/types.hpp>
#include "loaders.hpp"
#include "platform.hpp"

namespace awin::platform::wayland
{
    struct fallback_edge_wayland
    {
        wl_surface *surface;
        wl_subsurface *subsurface;
        wp_viewport *viewport;
    };

    struct wayland_window_data final : window_data
    {
        wl_surface *surface;
        acul::string title;
        bool hovered, activated;
        i32 buffer_scale;
        acul::point<f64> cursor_pos;
        struct output *output;
        acul::vector<struct output_scale> output_scales;
        bool scale_framebuffer;
        u32 scaling_numerator;
        wp_viewport *scaling_viewport;
        wp_fractional_scale_v1 *fractional_scale;
        zwp_idle_inhibitor_v1 *idle_inhibitor;
        zwp_relative_pointer_v1 *relative_pointer;
        ::libdecor_frame *libdecor_frame;
        struct
        {
            bool decorations;
            wl_buffer *buffer;
            fallback_edge_wayland top, left, right, bottom;
            wl_surface *focus;
        } fallback;
        struct
        {
            xdg_surface *surface;
            xdg_toplevel *toplevel;
            zxdg_toplevel_decoration_v1 *decoration;
            u32 decoration_mode;
        } xdg;
        struct pending
        {
            acul::point<int> dimensions;
            window_flags flags;
            bool activated{false};
            bool resizing{false};
        } pending;
        struct
        {
            bool active{false};
            bool candidate{false};
            bool platform_active{false};
            f64 last_time{0.0};
            acul::ipoint32 last_dimensions{};
        } resize_tracker;
    };

    bool create_window(window_data *window_data, const acul::string &title, i32 width, i32 height, window_flags flags);

    void destroy(window_data *);
    void update_buffer_scale_from_outputs(wayland_window_data *window);
    void refresh_all_window_monitors();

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

    void poll_events();
    void wait_events();
    void wait_events_timeout();
    void push_empty_event();

    acul::ipoint32 get_window_position(window_data *window);
    void set_window_position(window_data *window, acul::ipoint32 position);

    f32 get_dpi(window_data *);
    acul::ipoint32 get_window_size(const window &window);

    acul::string get_clipboard_string();
    void set_clipboard_string(const acul::string &text);

    void set_window_icon(window_data *, const acul::vector<image> &);

    void center_window(window_data *window);
    void update_resize_limit(window_data *window);

    void minimize_window(window_data *window);
    void maximize_window(window_data *window);
} // namespace awin::platform::wayland
