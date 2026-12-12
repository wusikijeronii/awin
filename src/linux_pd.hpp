#pragma once

#include <X11/X.h>
#include <acul/string/string.hpp>
#include <acul/vector.hpp>
#include <awin/types.hpp>
#include <sys/poll.h>

#define AWIN_RESIZE_END_TIMEOUT 0.120
#define AWIN_RESIZE_POLL_TICK   0.016

namespace awin
{
    struct monitor;
    struct vid_mode;

    struct cursor::platform
    {
    };

    inline cursor::platform *get_cursor_pd(cursor *cursor) { return cursor->_pd; }

    namespace platform
    {
        bool poll_posix(struct pollfd *fds, nfds_t count, f64 *timeout);

        struct linux_window_caller
        {
            bool (*create_window)(window_data *, const acul::string &, i32, i32, window_flags);
            void (*set_window_icon)(window_data *, const acul::vector<image> &);
            void (*show_window)(window_data *);
            void (*hide_window)(window_data *);
            acul::string (*get_window_title)(window_data *);
            void (*set_window_title)(window_data *, const acul::string &);
            void (*enable_fullscreen)(window_data *);
            void (*disable_fullscreen)(window_data *);
            acul::ipoint32 (*get_cursor_position)(window_data *);
            void (*set_cursor_position)(window_data *, acul::ipoint32);
            void (*hide_cursor)(window_data *);
            void (*show_cursor)(window *, window_data *);
            acul::ipoint32 (*get_window_position)(window_data *);
            void (*set_window_position)(window_data *, acul::ipoint32);
            void (*center_window)(window_data *);
            void (*update_resize_limit)(window_data *);
            void (*minimize_window)(window_data *);
            void (*maximize_window)(window_data *);
            void (*destroy)(window_data *);
        };

        struct linux_platform_caller
        {
            bool (*init_platform)();
            void (*destroy_platform)();
            bool (*poll_monitors)(acul::vector<monitor> &);
            bool (*get_monitor_video_modes)(const monitor *, acul::vector<vid_mode> &);
            bool (*get_monitor_video_mode)(const monitor *, vid_mode &);
            window_data *(*alloc_window_data)();
            void (*poll_events)();
            void (*wait_events)();
            void (*wait_events_timeout)();
            void (*push_empty_event)();
            f32 (*get_dpi)(window_data *);
            acul::ipoint32 (*get_window_size)(const window &);
            acul::string (*get_clipboard_string)();
            void (*set_clipboard_string)(const acul::string &);
        };

        struct linux_cursor_caller
        {
            cursor::platform *(*create)(cursor::type) = NULL;
            void (*assign)(window *, cursor::platform *) = NULL;
            void (*destroy)(cursor::platform *) = NULL;
            bool (*valid)(const cursor::platform *) = NULL;
        };

        void init_call_cdata(linux_cursor_caller &caller);

        void sync_mods_by_key(io::key key, io::key_mode &mods);
    } // namespace platform
} // namespace awin
