#include <X11/X.h>
#include <acul/pair.hpp>
#include <awin/native_access.hpp>
#include "env.hpp"
#include "wayland/platform.hpp"
#include "x11/platform.hpp"

namespace awin
{
    namespace platform
    {
        struct platform_data_dispatcher
        {
            int backend_type;
            linux_platform_caller pcall;
            linux_window_caller wcall;
            linux_cursor_caller ccall;
        } pd;

        bool poll_monitors(acul::vector<monitor> &result)
        {
            result.clear();
            if (!pd.pcall.poll_monitors) return false;
            return pd.pcall.poll_monitors(result);
        }

        bool get_monitor_video_modes(const monitor *monitor, acul::vector<vid_mode> &result)
        {
            result.clear();
            if (!pd.pcall.get_monitor_video_modes) return false;
            return pd.pcall.get_monitor_video_modes(monitor, result);
        }

        bool get_monitor_video_mode(const monitor *monitor, vid_mode &result)
        {
            result = {};
            if (!pd.pcall.get_monitor_video_mode) return false;
            return pd.pcall.get_monitor_video_mode(monitor, result);
        }

        void init_timer()
        {
            g_env->timer.clock_id = CLOCK_REALTIME;
            g_env->timer.frequency = 1000000000;
#if defined(_POSIX_MONOTONIC_CLOCK)
            struct timespec ts;
            if (clock_gettime(CLOCK_MONOTONIC, &ts) == 0)
            {
                g_env->timer.clock_id = CLOCK_MONOTONIC;
                g_env->timer.offset = (u64)ts.tv_sec * 1'000'000'000 + ts.tv_nsec;
                return;
            }
#endif
            g_env->timer.offset = 0;
        };

        void destroy_platform()
        {
            if (pd.backend_type != AWIN_BACKEND_UNKNOWN) pd.pcall.destroy_platform();
        };

        bool init_platform_caller()
        {
            pd.backend_type = AWIN_BACKEND_UNKNOWN;
            const char *xdg_session = getenv("XDG_SESSION_TYPE");
            if (!xdg_session) return false;
            else if (strcmp(xdg_session, "wayland") == 0)
            {
                platform::wayland::init_pcall_data(pd.pcall);
                platform::wayland::init_wcall_data(pd.wcall);
                platform::wayland::init_ccall_data(pd.ccall);
                pd.backend_type = AWIN_BACKEND_WAYLAND;
                return true;
            }
            else if (strcmp(xdg_session, "x11") == 0)
            {
                platform::x11::init_pcall_data(pd.pcall);
                platform::x11::init_wcall_data(pd.wcall);
                platform::x11::init_ccall_data(pd.ccall);
                pd.backend_type = AWIN_BACKEND_X11;
                return true;
            }
            return false;
        }

        u64 get_time_frequency() { return g_env->timer.frequency; }

        bool init_platform()
        {
            if (!init_platform_caller())
            {
                AWIN_LOG_ERROR("unknown window backend");
                return false;
            }
            if (!pd.pcall.init_platform()) return false;
            poll_monitors(g_env->monitors);
            return true;
        }

        u64 get_time_value()
        {
            struct timespec ts;
            if (clock_gettime(g_env->timer.clock_id, &ts) == 0)
                return (u64)ts.tv_sec * g_env->timer.frequency + (u64)ts.tv_nsec;
            return 0;
        }

        bool poll_posix(struct pollfd *fds, nfds_t count, f64 *timeout)
        {
            for (;;)
            {
                if (timeout)
                {
                    const u64 base = get_time_value();

#if defined(__linux__) || defined(__FreeBSD__) || defined(__OpenBSD__) || defined(__CYGWIN__)
                    const time_t seconds = (time_t)*timeout;
                    const long nanoseconds = (long)((*timeout - seconds) * 1e9);
                    const struct timespec ts = {seconds, nanoseconds};
                    const int result = ppoll(fds, count, &ts, NULL);
#elif defined(__NetBSD__)
                    const time_t seconds = (time_t)*timeout;
                    const long nanoseconds = (long)((*timeout - seconds) * 1e9);
                    const struct timespec ts = {seconds, nanoseconds};
                    const int result = pollts(fds, count, &ts, NULL);
#else
                    const int milliseconds = (int)(*timeout * 1e3);
                    const int result = poll(fds, count, milliseconds);
#endif
                    const int error = errno; // clock_gettime may overwrite our error

                    *timeout -= (get_time_value() - base) / (f64)get_time_frequency();

                    if (result > 0) return true;
                    else if (result == -1 && error != EINTR && error != EAGAIN) return false;
                    else if (*timeout <= 0.0) return false;
                }
                else
                {
                    const int result = poll(fds, count, -1);
                    if (result > 0) return true;
                    else if (result == -1 && errno != EINTR && errno != EAGAIN) return false;
                }
            }
        }

        void sync_mods_by_key(io::key key, io::key_mode &mods)
        {
            switch (key)
            {
                case io::key::lalt:
                case io::key::ralt:
                    mods |= io::key_mode::alt;
                    break;
                case io::key::lcontrol:
                case io::key::rcontrol:
                    mods |= io::key_mode::control;
                    break;

                case io::key::lshift:
                case io::key::rshift:
                    mods |= io::key_mode::shift;
                    break;

                case io::key::lsuper:
                case io::key::rsuper:
                    mods |= io::key_mode::super;
                    break;
                default:
                    break;
            }
        }
    } // namespace platform

    void cursor::destroy()
    {
        if (!_pd) return;
        awin::platform::pd.ccall.destroy(_pd);
        _pd = nullptr;
    }

    bool cursor::valid() const { return _pd && awin::platform::pd.ccall.valid(_pd); }

    window::window(const acul::string &title, i32 width, i32 height, window_flags flags)
        : _data(platform::pd.pcall.alloc_window_data())
    {
        _data->owner = this;
        platform::g_env->has_active_window_hints =
            platform::consume_next_window_hints(platform::g_env->active_window_background_hint);
        const bool created = platform::pd.wcall.create_window(_data, title, width, height, flags);
        platform::g_env->has_active_window_hints = false;
        platform::g_env->active_window_background_hint = {};
        if (!created) throw acul::runtime_error("failed to create window");
    }

    void window::destroy()
    {
        if (!_data) return;
        platform::pd.wcall.destroy(_data);
        _data = nullptr;
    }

    void window::show_window()
    {
        if (!hidden()) return;
        _data->flags &= ~window_flags::hidden;
        platform::pd.wcall.show_window(_data);
    }

    void window::hide_window()
    {
        if (hidden()) return;
        platform::pd.wcall.hide_window(_data);
        _data->flags |= window_flags::hidden;
    }

    acul::string window::title() const { return platform::pd.wcall.get_window_title(_data); }

    void window::title(const acul::string &title) { platform::pd.wcall.set_window_title(_data, title); }

    void window::enable_fullscreen()
    {
        _data->flags |= window_flags::fullscreen;
        platform::pd.wcall.enable_fullscreen(_data);
    }

    void window::disable_fullscreen()
    {
        _data->flags &= ~window_flags::fullscreen;
        platform::pd.wcall.disable_fullscreen(_data);
    }

    acul::ipoint32 window::cursor_position() const { return platform::pd.wcall.get_cursor_position(_data); }

    void window::cursor_position(acul::ipoint32 position) { platform::pd.wcall.set_cursor_position(_data, position); }

    void window::hide_cursor() { platform::pd.wcall.hide_cursor(_data); }

    void window::show_cursor() { platform::pd.wcall.show_cursor(this, _data); }

    acul::ipoint32 window::position() const { return platform::pd.wcall.get_window_position(_data); }

    void window::position(acul::ipoint32 position) { platform::pd.wcall.set_window_position(_data, position); }

    void window::center_window() { platform::pd.wcall.center_window(_data); }

    void window::update_resize_limit() { platform::pd.wcall.update_resize_limit(_data); }

    void window::minimize() { platform::pd.wcall.minimize_window(_data); }

    void window::maximize() { platform::pd.wcall.maximize_window(_data); }

    void poll_events() { platform::pd.pcall.poll_events(); }

    void wait_events() { platform::pd.pcall.wait_events(); }

    void wait_events_timeout() { platform::pd.pcall.wait_events_timeout(); }

    void set_timeout(f64 timeout) { platform::g_env->timeout = timeout; }

    void push_empty_event() { platform::pd.pcall.push_empty_event(); }

    f32 get_dpi(const window &window) { return platform::pd.pcall.get_dpi(get_window_data(window)); }

    acul::ipoint32 get_window_size(const window &window) { return platform::pd.pcall.get_window_size(window); }

    acul::ipoint32 get_window_size_origin(const window &window) { return get_window_size(window); }

    acul::string get_clipboard_string(const window &window) { return platform::pd.pcall.get_clipboard_string(); }

    void set_clipboard_string(const window &window, const acul::string &text)
    {
        platform::pd.pcall.set_clipboard_string(text);
    }

    void set_window_icon(window &window, const acul::vector<image> &images)
    {
        platform::pd.wcall.set_window_icon(get_window_data(window), images);
    }

    int native_access::get_backend_type() { return platform::pd.backend_type; }

    window_flags get_window_flags(const window &window) { return get_window_data(window)->flags; }

    cursor cursor::create(cursor::type type) { return {awin::platform::pd.ccall.create(type)}; }

    void cursor::assign(window *window) { awin::platform::pd.ccall.assign(window, _pd); }
} // namespace awin
