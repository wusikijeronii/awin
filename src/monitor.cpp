#include <acul/algorithm.hpp>
#include <acul/map.hpp>
#include <awin/awin.hpp>
#include "env.hpp"

namespace awin
{
    namespace platform
    {
        bool poll_monitors(acul::vector<monitor> &result);
        bool get_monitor_video_modes(const monitor *monitor, acul::vector<vid_mode> &result);
        bool get_monitor_video_mode(const monitor *monitor, vid_mode &result);
    } // namespace platform

    const acul::vector<monitor> &get_monitors()
    {
        ACUL_ASSERT(platform::g_env);
        return platform::g_env->monitors;
    }

    const monitor *get_primary_monitor()
    {
        const auto &monitors = get_monitors();
        if (platform::g_env->primary_monitor) return platform::g_env->primary_monitor;
        return monitors.empty() ? nullptr : &monitors[0];
    }

    namespace
    {
        struct rect
        {
            i32 x;
            i32 y;
            i32 width;
            i32 height;
        };

        static i64 intersection_area(const rect &lhs, const rect &rhs)
        {
            const i32 left = acul::max(lhs.x, rhs.x);
            const i32 top = acul::max(lhs.y, rhs.y);
            const i32 right = acul::min(lhs.x + lhs.width, rhs.x + rhs.width);
            const i32 bottom = acul::min(lhs.y + lhs.height, rhs.y + rhs.height);
            if (right <= left || bottom <= top) return 0;
            return static_cast<i64>(right - left) * static_cast<i64>(bottom - top);
        }

        static rect monitor_rect(const monitor &monitor)
        {
            return {monitor.position.x, monitor.position.y, monitor.dimensions.x, monitor.dimensions.y};
        }

        static bool contains(const rect &outer, const rect &inner)
        {
            return inner.x >= outer.x && inner.y >= outer.y && inner.x + inner.width <= outer.x + outer.width &&
                   inner.y + inner.height <= outer.y + outer.height;
        }

        static rect window_rect(const window_data *window)
        {
            const auto pos = window->owner->position();
            return {pos.x, pos.y, window->dimenstions.x, window->dimenstions.y};
        }
    } // namespace

    const monitor *get_window_monitor(const window &window)
    {
        auto *data = get_window_data(window);
        return data && data->active_monitor ? data->active_monitor : get_primary_monitor();
    }

    const monitor *find_window_monitor_by_overlap(const window_data *window)
    {
        if (!window || !window->owner) return get_primary_monitor();

        const rect rect = window_rect(window);
        const monitor *best = nullptr;
        i64 best_area = 0;
        for (const auto &monitor : get_monitors())
        {
            const i64 area = intersection_area(rect, monitor_rect(monitor));
            if (area > best_area)
            {
                best = &monitor;
                best_area = area;
            }
        }
        return best ? best : get_primary_monitor();
    }

    bool update_window_monitor_by_overlap(window_data *window, bool notify)
    {
        if (!window || !window->owner) return false;
        if (window->active_monitor && contains(monitor_rect(*window->active_monitor), window_rect(window)))
            return false;
        return update_window_monitor(window, find_window_monitor_by_overlap(window), notify);
    }

    bool update_window_monitor(window_data *window, const monitor *monitor, bool notify)
    {
        if (!window) return false;
        if ((!window->active_monitor && !monitor) ||
            (window->active_monitor && monitor && window->active_monitor->position == monitor->position))
        {
            window->active_monitor = monitor;
            return false;
        }

        window->active_monitor = monitor;
        if (notify && platform::g_env->events.monitor_change)
            acul::events::dispatch_event_group<monitor_change_event>(platform::g_env->events.monitor_change,
                                                                     window->owner, monitor);
        return true;
    }

    acul::vector<vid_mode> get_monitor_video_modes(const monitor *monitor)
    {
        acul::vector<vid_mode> raw_modes;
        if (!monitor || !platform::get_monitor_video_modes(monitor, raw_modes)) return {};

        acul::map<vid_mode, bool> unique_modes;
        for (const auto &mode : raw_modes) unique_modes.emplace(mode, true);

        acul::vector<vid_mode> result;
        result.reserve(unique_modes.size());
        for (const auto &[mode, _] : unique_modes) result.push_back(mode);

        return result;
    }

    vid_mode get_monitor_video_mode(const monitor *monitor)
    {
        vid_mode result{};
        if (!monitor) return result;
        platform::get_monitor_video_mode(monitor, result);
        return result;
    }

} // namespace awin
