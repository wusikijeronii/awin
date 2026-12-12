#pragma once

#include <acul/string/string.hpp>
#include <awin/awin.hpp>
#include <awin/types.hpp>

namespace awin
{
    namespace platform
    {
        // A structure that contains event-related data and listeners for window events
        struct event_registry
        {
            acul::events::event_group *focus;
            acul::events::event_group *char_input;
            acul::events::event_group *key_input;
            acul::events::event_group *mouse_click;
            acul::events::event_group *mouse_enter;
            acul::events::event_group *mouse_move_delta;
            acul::events::event_group *mouse_move;
            acul::events::event_group *scroll;
            acul::events::event_group *minimize;
            acul::events::event_group *maximize;
            acul::events::event_group *resize;
            acul::events::event_group *move;
            acul::events::event_group *dpi_changed;
            acul::events::event_group *monitor_change;
        };

        extern AWIN_EXPORT struct window_environment
        {
            acul::string clipboard_data; // clipboard data storage.
            struct timer
            {
#ifndef _WIN32
                clockid_t clock_id;
#endif
                u64 offset;                 // time offset
                u64 frequency;              // timer frequency
            } timer;                        // timer information for time tracking.
            f64 timeout = AWIN_TIMEOUT_INF; // global timeout for waking up the main loop.
            acul::events::dispatcher *ed = nullptr;
            acul::log::log_service *log_service = nullptr;
            acul::log::logger_base *logger = nullptr;
            u32 platform_flags = 0;
            color_hint *next_window_background_hint = nullptr;
            color_hint active_window_background_hint{};
            bool has_active_window_hints{false};
            cursor default_cursor;
            acul::vector<monitor> monitors;
            const monitor *primary_monitor = nullptr;
            event_registry events;
        } *g_env;

        AWIN_EXPORT bool consume_next_window_hints(color_hint &out_background);
    } // namespace platform

    inline window_data *get_window_data(const window &window) { return window._data; }

    bool update_window_monitor(window_data *window, const monitor *monitor, bool notify = true);
    const monitor *find_window_monitor_by_overlap(const window_data *window);
    bool update_window_monitor_by_overlap(window_data *window, bool notify = true);
} // namespace awin

#define AWIN_LOG_DEFAULT(level, ...) \
    acul::log::write(platform::g_env->log_service, platform::g_env->logger, level, __VA_ARGS__)
#define AWIN_LOG_INFO(...)  AWIN_LOG_DEFAULT(acul::log::level::info, __VA_ARGS__)
#define AWIN_LOG_DEBUG(...) AWIN_LOG_DEFAULT(acul::log::level::debug, __VA_ARGS__)
#define AWIN_LOG_TRACE(...) AWIN_LOG_DEFAULT(acul::log::level::trace, __VA_ARGS__)
#define AWIN_LOG_WARN(...)  AWIN_LOG_DEFAULT(acul::log::level::warn, __VA_ARGS__)
#define AWIN_LOG_ERROR(...) AWIN_LOG_DEFAULT(acul::log::level::error, __VA_ARGS__)
#define AWIN_LOG_FATAL(...) AWIN_LOG_DEFAULT(acul::log::level::fatal, __VA_ARGS__)
