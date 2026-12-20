#include <acul/math/common.hpp>
#include <awin/awin.hpp>
#include "env.hpp"

namespace awin
{
    namespace platform
    {
        window_environment *g_env{nullptr};

        bool consume_next_window_hints(color_hint &out_background)
        {
            if (!g_env || !g_env->next_window_background_hint) return false;
            out_background = *g_env->next_window_background_hint;
            acul::release(g_env->next_window_background_hint);
            g_env->next_window_background_hint = nullptr;
            return true;
        }

        void input_key(window_data *data, io::key key, io::key_press_state action, io::key_mode mods)
        {
            if (+key >= 0 && key <= io::key::last)
            {
                bool repeated{false};
                if (action == io::key_press_state::release && data->keys[+key] == io::key_press_state::release) return;
                if (action == io::key_press_state::press && data->keys[+key] == io::key_press_state::press)
                    repeated = true;
                data->keys[+key] = action;
                if (repeated) action = io::key_press_state::repeat;
            }

            acul::events::dispatch_event_group<key_input_event>(g_env->events.key_input, data->owner, key, action,
                                                                mods);
        }
    } // namespace platform

    cursor &cursor::operator=(cursor &&other) noexcept
    {
        if (this != &other)
        {
            if (_pd != other._pd) destroy();

            _pd = other._pd;
            other._pd = nullptr;
        }
        return *this;
    }

    void update_events()
    {
        using namespace platform;

        ACUL_ASSERT(g_env && g_env->ed);
        auto *ed = g_env->ed;
        auto &events = g_env->events;
        events = {};
        acul::events::cache_event_group(event_id::drop, events.drop, ed);
        acul::events::cache_event_group(event_id::focus, events.focus, ed);
        acul::events::cache_event_group(event_id::scroll, events.scroll, ed);
        acul::events::cache_event_group(event_id::minimize, events.minimize, ed);
        acul::events::cache_event_group(event_id::maximize, events.maximize, ed);
        acul::events::cache_event_group(event_id::resize, events.resize, ed);
        acul::events::cache_event_group(event_id::move, events.move, ed);
        acul::events::cache_event_group(event_id::char_input, events.char_input, ed);
        acul::events::cache_event_group(event_id::key_input, events.key_input, ed);
        acul::events::cache_event_group(event_id::mouse_click, events.mouse_click, ed);
        acul::events::cache_event_group(event_id::mouse_enter, events.mouse_enter, ed);
        acul::events::cache_event_group(event_id::mouse_move_delta, events.mouse_move_delta, ed);
        acul::events::cache_event_group(event_id::mouse_move, events.mouse_move, ed);
        acul::events::cache_event_group(event_id::dpi_changed, events.dpi_changed, ed);
        acul::events::cache_event_group(event_id::monitor_change, events.monitor_change, ed);
    }

    void init_library(const init_config &config)
    {
        platform::g_env = acul::alloc<platform::window_environment>();
        platform::g_env->log_service = config.log_service;
        platform::g_env->logger = config.logger;
        platform::g_env->platform_flags = config.platform_flags;
        if (!platform::init_platform()) throw acul::runtime_error("failed to initialize window platform");
        platform::init_timer();
        set_time(0.0);
        platform::g_env->ed = config.events_dispatcher;
        platform::g_env->default_cursor = cursor::create(cursor::type::arrow);
    }

    void destroy_library()
    {
        ACUL_ASSERT(platform::g_env);
        AWIN_LOG_INFO("destroying window library");
        if (platform::g_env->next_window_background_hint)
        {
            acul::release(platform::g_env->next_window_background_hint);
            platform::g_env->next_window_background_hint = nullptr;
        }
        platform::g_env->default_cursor.destroy();
        platform::destroy_platform();
        acul::release(platform::g_env);
        platform::g_env = nullptr;
    }

    f64 get_time()
    {
        return static_cast<f64>(platform::get_time_value() - platform::g_env->timer.offset) /
               platform::get_time_frequency();
    }

    void set_time(f64 time)
    {
        if (acul::math::isnan(time) || time < 0.0 || time > 18446744073.0)
        {
            AWIN_LOG_ERROR("invalid time value: %f", time);
            return;
        }
        platform::g_env->timer.offset =
            platform::get_time_value() - static_cast<u64>(time * platform::get_time_frequency());
    }

    void set_next_window_hints(const color_hint *background)
    {
        if (!platform::g_env) return;
        if (platform::g_env->next_window_background_hint)
        {
            acul::release(platform::g_env->next_window_background_hint);
            platform::g_env->next_window_background_hint = nullptr;
        }

        if (!background) return;
        platform::g_env->next_window_background_hint = acul::alloc<color_hint>(*background);
    }
} // namespace awin
