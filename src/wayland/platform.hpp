#pragma once

#include <acul/array.hpp>
#include <acul/list.hpp>
#include <acul/lut_table.hpp>
#include <awin/symbol_export.h>
#include <linux/input-event-codes.h>
#include "../linux_pd.hpp"
#include "../linux_transfer.hpp"
#include "loaders.hpp"
// client
#define wl_display_connect           awin::platform::wayland::g_ctx->wl.client.wl_display_connect
#define wl_display_flush             awin::platform::wayland::g_ctx->wl.client.wl_display_flush
#define wl_display_cancel_read       awin::platform::wayland::g_ctx->wl.client.wl_display_cancel_read
#define wl_display_dispatch_pending  awin::platform::wayland::g_ctx->wl.client.wl_display_dispatch_pending
#define wl_display_read_events       awin::platform::wayland::g_ctx->wl.client.wl_display_read_events
#define wl_display_disconnect        awin::platform::wayland::g_ctx->wl.client.wl_display_disconnect
#define wl_display_roundtrip         awin::platform::wayland::g_ctx->wl.client.wl_display_roundtrip
#define wl_display_get_fd            awin::platform::wayland::g_ctx->wl.client.wl_display_get_fd
#define wl_display_prepare_read      awin::platform::wayland::g_ctx->wl.client.wl_display_prepare_read
#define wl_proxy_marshal             awin::platform::wayland::g_ctx->wl.client.wl_proxy_marshal
#define wl_proxy_add_listener        awin::platform::wayland::g_ctx->wl.client.wl_proxy_add_listener
#define wl_proxy_destroy             awin::platform::wayland::g_ctx->wl.client.wl_proxy_destroy
#define wl_proxy_marshal_constructor awin::platform::wayland::g_ctx->wl.client.wl_proxy_marshal_constructor
#define wl_proxy_marshal_constructor_versioned \
    awin::platform::wayland::g_ctx->wl.client.wl_proxy_marshal_constructor_versioned
#define wl_proxy_get_user_data awin::platform::wayland::g_ctx->wl.client.wl_proxy_get_user_data
#define wl_proxy_set_user_data awin::platform::wayland::g_ctx->wl.client.wl_proxy_set_user_data
#define wl_proxy_get_tag       awin::platform::wayland::g_ctx->wl.client.wl_proxy_get_tag
#define wl_proxy_set_tag       awin::platform::wayland::g_ctx->wl.client.wl_proxy_set_tag
#define wl_proxy_get_version   awin::platform::wayland::g_ctx->wl.client.wl_proxy_get_version
#define wl_proxy_marshal_flags awin::platform::wayland::g_ctx->wl.client.wl_proxy_marshal_flags
// wayland-cursor
#define wl_cursor_theme_load       awin::platform::wayland::g_ctx->wl.cursor.wl_cursor_theme_load
#define wl_cursor_theme_destroy    awin::platform::wayland::g_ctx->wl.cursor.wl_cursor_theme_destroy
#define wl_cursor_theme_get_cursor awin::platform::wayland::g_ctx->wl.cursor.wl_cursor_theme_get_cursor
#define wl_cursor_image_get_buffer awin::platform::wayland::g_ctx->wl.cursor.wl_cursor_image_get_buffer
// XKB
#define xkb_compose_table_new_from_locale awin::platform::wayland::g_ctx->wl.xkb.xkb_compose_table_new_from_locale
#define xkb_compose_table_unref           awin::platform::wayland::g_ctx->wl.xkb.xkb_compose_table_unref
#define xkb_compose_state_new             awin::platform::wayland::g_ctx->wl.xkb.xkb_compose_state_new
#define xkb_compose_state_unref           awin::platform::wayland::g_ctx->wl.xkb.xkb_compose_state_unref
#define xkb_compose_state_feed            awin::platform::wayland::g_ctx->wl.xkb.xkb_compose_state_feed
#define xkb_compose_state_get_status      awin::platform::wayland::g_ctx->wl.xkb.xkb_compose_state_get_status
#define xkb_compose_state_get_one_sym     awin::platform::wayland::g_ctx->wl.xkb.xkb_compose_state_get_one_sym
#define xkb_context_new                   awin::platform::wayland::g_ctx->wl.xkb.xkb_context_new
#define xkb_context_unref                 awin::platform::wayland::g_ctx->wl.xkb.xkb_context_unref
#define xkb_keymap_new_from_string        awin::platform::wayland::g_ctx->wl.xkb.xkb_keymap_new_from_string
#define xkb_keymap_unref                  awin::platform::wayland::g_ctx->wl.xkb.xkb_keymap_unref
#define xkb_keymap_mod_get_index          awin::platform::wayland::g_ctx->wl.xkb.xkb_keymap_mod_get_index
#define xkb_keymap_key_repeats            awin::platform::wayland::g_ctx->wl.xkb.xkb_keymap_key_repeats
#define xkb_keymap_key_get_syms_by_level  awin::platform::wayland::g_ctx->wl.xkb.xkb_keymap_key_get_syms_by_level
#define xkb_state_new                     awin::platform::wayland::g_ctx->wl.xkb.xkb_state_new
#define xkb_state_unref                   awin::platform::wayland::g_ctx->wl.xkb.xkb_state_unref
#define xkb_state_key_get_syms            awin::platform::wayland::g_ctx->wl.xkb.xkb_state_key_get_syms
#define xkb_state_update_mask             awin::platform::wayland::g_ctx->wl.xkb.xkb_state_update_mask
#define xkb_state_key_get_layout          awin::platform::wayland::g_ctx->wl.xkb.xkb_state_key_get_layout
#define xkb_state_mod_index_is_active     awin::platform::wayland::g_ctx->wl.xkb.xkb_state_mod_index_is_active
#define xkb_keysym_to_utf32               awin::platform::wayland::g_ctx->wl.xkb.xkb_keysym_to_utf32
#define xkb_keysym_to_utf8                awin::platform::wayland::g_ctx->wl.xkb.xkb_keysym_to_utf8

struct wl_display;
struct wl_registry;
struct wl_compositor;
struct wl_subcompositor;
struct wl_shm;
struct wl_seat;
struct wl_pointer;
struct wl_keyboard;
struct wl_data_device_manager;
struct wl_data_device;
struct xdg_wm_base;
struct wp_viewporter;
struct wp_fractional_scale_manager_v1;
struct wl_data_offer;
struct wl_output;
struct wl_cursor_theme;
struct wl_surface;
struct wp_viewport;
struct wl_subsurface;
struct wl_data_source;
struct zwp_idle_inhibit_manager_v1;
struct zwp_relative_pointer_manager_v1;
struct zwp_relative_pointer_v1;
struct zwp_pointer_constraints_v1;
struct xdg_activation_v1;
struct xdg_activation_token_v1;
struct xdg_surface;
struct xdg_toplevel;
struct zxdg_toplevel_decoration_v1;
struct zxdg_decoration_manager_v1;
struct zwp_idle_inhibitor_v1;
struct wp_fractional_scale_v1;
struct wl_cursor_image
{
    u32 width;
    u32 height;
    u32 hotspot_x;
    u32 hotspot_y;
    u32 delay;
};
struct wl_cursor
{
    unsigned int image_count;
    struct wl_cursor_image **images;
    char *name;
};

#define libdecor_new                    awin::platform::wayland::g_ctx->wl.libdecor.libdecor_new
#define libdecor_unref                  awin::platform::wayland::g_ctx->wl.libdecor.libdecor_unref
#define libdecor_get_fd                 awin::platform::wayland::g_ctx->wl.libdecor.libdecor_get_fd
#define libdecor_dispatch               awin::platform::wayland::g_ctx->wl.libdecor.libdecor_dispatch
#define libdecor_decorate               awin::platform::wayland::g_ctx->wl.libdecor.libdecor_decorate
#define libdecor_frame_unref            awin::platform::wayland::g_ctx->wl.libdecor.libdecor_frame_unref
#define libdecor_frame_set_app_id       awin::platform::wayland::g_ctx->wl.libdecor.libdecor_frame_set_app_id
#define libdecor_frame_set_title        awin::platform::wayland::g_ctx->wl.libdecor.libdecor_frame_set_title
#define libdecor_frame_set_minimized    awin::platform::wayland::g_ctx->wl.libdecor.libdecor_frame_set_minimized
#define libdecor_frame_set_fullscreen   awin::platform::wayland::g_ctx->wl.libdecor.libdecor_frame_set_fullscreen
#define libdecor_frame_unset_fullscreen awin::platform::wayland::g_ctx->wl.libdecor.libdecor_frame_unset_fullscreen
#define libdecor_frame_map              awin::platform::wayland::g_ctx->wl.libdecor.libdecor_frame_map
#define libdecor_frame_commit           awin::platform::wayland::g_ctx->wl.libdecor.libdecor_frame_commit
#define libdecor_frame_set_min_content_size \
    awin::platform::wayland::g_ctx->wl.libdecor.libdecor_frame_set_min_content_size
#define libdecor_frame_set_max_content_size \
    awin::platform::wayland::g_ctx->wl.libdecor.libdecor_frame_set_max_content_size
#define libdecor_frame_set_maximized      awin::platform::wayland::g_ctx->wl.libdecor.libdecor_frame_set_maximized
#define libdecor_frame_unset_maximized    awin::platform::wayland::g_ctx->wl.libdecor.libdecor_frame_unset_maximized
#define libdecor_frame_set_capabilities   awin::platform::wayland::g_ctx->wl.libdecor.libdecor_frame_set_capabilities
#define libdecor_frame_unset_capabilities awin::platform::wayland::g_ctx->wl.libdecor.libdecor_frame_unset_capabilities
#define libdecor_frame_set_visibility     awin::platform::wayland::g_ctx->wl.libdecor.libdecor_frame_set_visibility
#define libdecor_frame_get_xdg_toplevel   awin::platform::wayland::g_ctx->wl.libdecor.libdecor_frame_get_xdg_toplevel
#define libdecor_configuration_get_content_size \
    awin::platform::wayland::g_ctx->wl.libdecor.libdecor_configuration_get_content_size
#define libdecor_configuration_get_window_state \
    awin::platform::wayland::g_ctx->wl.libdecor.libdecor_configuration_get_window_state
#define libdecor_state_new  awin::platform::wayland::g_ctx->wl.libdecor.libdecor_state_new
#define libdecor_state_free awin::platform::wayland::g_ctx->wl.libdecor.libdecor_state_free

namespace awin::platform::wayland
{
    void release_offers();

    struct wayland_loader
    {
        client_loader client;
        xkb_loader xkb;
        wayland_cursor_loader cursor;
        libdecor_loader libdecor;
    };

    struct output
    {
        acul::string name;
        u32 name_id;
        wl_output *handle;
        acul::ipoint32 pos, physical_size, dimensions;
        int current_mode;
        i32 scale;
        acul::vector<struct wayland_window_data *> windows;
    };

    struct output_scale
    {
        wl_output *output;
        i32 factor;
    };

    struct key_traits
    {
        using value_type = uint16_t;
        using enum_type = io::key;

        static constexpr enum_type unknown = io::key::unknown;

        static consteval void fill_lut_table(acul::array<enum_type, 256> &a)
        {
            a[KEY_SPACE] = io::key::space;
            a[KEY_APOSTROPHE] = io::key::apostroph;
            a[KEY_COMMA] = io::key::comma;
            a[KEY_MINUS] = io::key::minus;
            a[KEY_DOT] = io::key::period;
            a[KEY_SLASH] = io::key::slash;
            a[KEY_0] = io::key::d0;
            a[KEY_1] = io::key::d1;
            a[KEY_2] = io::key::d2;
            a[KEY_3] = io::key::d3;
            a[KEY_4] = io::key::d4;
            a[KEY_5] = io::key::d5;
            a[KEY_6] = io::key::d6;
            a[KEY_7] = io::key::d7;
            a[KEY_8] = io::key::d8;
            a[KEY_9] = io::key::d9;
            a[KEY_SEMICOLON] = io::key::semicolon;
            a[KEY_EQUAL] = io::key::equal;
            a[KEY_A] = io::key::a;
            a[KEY_B] = io::key::b;
            a[KEY_C] = io::key::c;
            a[KEY_D] = io::key::d;
            a[KEY_E] = io::key::e;
            a[KEY_F] = io::key::f;
            a[KEY_G] = io::key::g;
            a[KEY_H] = io::key::h;
            a[KEY_I] = io::key::i;
            a[KEY_J] = io::key::j;
            a[KEY_K] = io::key::k;
            a[KEY_L] = io::key::l;
            a[KEY_M] = io::key::m;
            a[KEY_N] = io::key::n;
            a[KEY_O] = io::key::o;
            a[KEY_P] = io::key::p;
            a[KEY_Q] = io::key::q;
            a[KEY_R] = io::key::r;
            a[KEY_S] = io::key::s;
            a[KEY_T] = io::key::t;
            a[KEY_U] = io::key::u;
            a[KEY_V] = io::key::v;
            a[KEY_W] = io::key::w;
            a[KEY_X] = io::key::x;
            a[KEY_Y] = io::key::y;
            a[KEY_Z] = io::key::z;
            a[KEY_LEFTBRACE] = io::key::lbrace;
            a[KEY_BACKSLASH] = io::key::backslash;
            a[KEY_RIGHTBRACE] = io::key::rcontrol;
            a[KEY_GRAVE] = io::key::grave_accent;
            a[KEY_ESC] = io::key::escape;
            a[KEY_ENTER] = io::key::enter;
            a[KEY_TAB] = io::key::tab;
            a[KEY_BACKSPACE] = io::key::backspace;
            a[KEY_INSERT] = io::key::insert;
            a[KEY_DELETE] = io::key::del;
            a[KEY_RIGHT] = io::key::right;
            a[KEY_LEFT] = io::key::left;
            a[KEY_DOWN] = io::key::down;
            a[KEY_UP] = io::key::up;
            a[KEY_PAGEUP] = io::key::page_up;
            a[KEY_PAGEDOWN] = io::key::page_down;
            a[KEY_HOME] = io::key::home;
            a[KEY_END] = io::key::end;
            a[KEY_CAPSLOCK] = io::key::caps_lock;
            a[KEY_SCROLLLOCK] = io::key::scroll_lock;
            a[KEY_NUMLOCK] = io::key::num_lock;
            a[KEY_PRINT] = io::key::print_screen;
            a[KEY_PAUSE] = io::key::pause;
            a[KEY_F1] = io::key::f1;
            a[KEY_F2] = io::key::f2;
            a[KEY_F3] = io::key::f3;
            a[KEY_F4] = io::key::f4;
            a[KEY_F5] = io::key::f5;
            a[KEY_F6] = io::key::f6;
            a[KEY_F7] = io::key::f7;
            a[KEY_F8] = io::key::f8;
            a[KEY_F9] = io::key::f9;
            a[KEY_F10] = io::key::f10;
            a[KEY_F11] = io::key::f11;
            a[KEY_F12] = io::key::f12;
            a[KEY_F13] = io::key::f13;
            a[KEY_F14] = io::key::f14;
            a[KEY_F15] = io::key::f15;
            a[KEY_F16] = io::key::f16;
            a[KEY_F17] = io::key::f17;
            a[KEY_F18] = io::key::f18;
            a[KEY_F19] = io::key::f19;
            a[KEY_F20] = io::key::f20;
            a[KEY_F21] = io::key::f21;
            a[KEY_F22] = io::key::f22;
            a[KEY_F23] = io::key::f23;
            a[KEY_F24] = io::key::f24;
            a[KEY_KP0] = io::key::kp_0;
            a[KEY_KP1] = io::key::kp_1;
            a[KEY_KP2] = io::key::kp_2;
            a[KEY_KP3] = io::key::kp_3;
            a[KEY_KP4] = io::key::kp_4;
            a[KEY_KP5] = io::key::kp_5;
            a[KEY_KP6] = io::key::kp_6;
            a[KEY_KP7] = io::key::kp_7;
            a[KEY_KP8] = io::key::kp_8;
            a[KEY_KP9] = io::key::kp_9;
            a[KEY_KPDOT] = io::key::kp_decimal;
            a[KEY_KPSLASH] = io::key::kp_divide;
            a[KEY_KPASTERISK] = io::key::kp_multiply;
            a[KEY_KPMINUS] = io::key::kp_subtract;
            a[KEY_KPPLUS] = io::key::kp_add;
            a[KEY_KPENTER] = io::key::kp_enter;
            a[KEY_KPEQUAL] = io::key::kp_equal;
            a[KEY_LEFTSHIFT] = io::key::lshift;
            a[KEY_LEFTCTRL] = io::key::lcontrol;
            a[KEY_LEFTALT] = io::key::lalt;
            a[KEY_LEFTMETA] = io::key::lsuper;
            a[KEY_RIGHTSHIFT] = io::key::rshift;
            a[KEY_RIGHTCTRL] = io::key::rcontrol;
            a[KEY_RIGHTALT] = io::key::ralt;
            a[KEY_RIGHTMETA] = io::key::rsuper;
            a[KEY_MENU] = io::key::menu;
        }
    };

    extern AWIN_EXPORT struct context
    {
        acul::hashmap<wl_data_offer *, acul::vector<transfer::format>> incoming;
        wl_data_offer *drag_offer = nullptr;
        transfer::drag current_drag;
        bool copy_allowed = false;
        u32 drag_serial = 0;

        wayland_loader wl;

        wl_display *display;
        wl_registry *registry;
        wl_compositor *compositor;
        wl_subcompositor *subcompositor;
        wl_shm *shm;
        wl_seat *seat;
        wl_pointer *pointer;
        wl_keyboard *keyboard;
        wl_data_device_manager *data_device_manager;
        wl_data_device *data_device;
        xdg_wm_base *wm_base;
        xdg_activation_v1 *activation = nullptr;
        zxdg_decoration_manager_v1 *decoration_manager;
        wp_viewporter *viewporter;
        zwp_relative_pointer_manager_v1 *relative_pointer_manager;
        zwp_idle_inhibit_manager_v1 *idle_inhibit_manager;
        wp_fractional_scale_manager_v1 *fractional_scale_manager;

        int key_repeat_timer_fd, key_repeat_scancode;
        i32 key_repeat_rate, key_repeat_delay;
        u32 serial;
        u32 pointer_enter_serial;
        struct wayland_window_data *pointer_focus, *keyboard_focus;
        acul::vector<wayland_window_data *> windows;
        const char *cursor_previous_name;
        const char *tag;
        wl_cursor_theme *cursor_theme;
        wl_cursor_theme *cursor_theme_hi_dpi;
        wl_surface *cursor_surface;
        int cursor_timer_fd;
        acul::vector<output> outputs;
        wl_data_offer *selection_offer;
        wl_data_source *selection_source;

        struct
        {
            xkb_context *context;
            xkb_keymap *keymap;
            xkb_state *state;

            xkb_compose_state *compose_state;

            xkb_mod_index_t control_index;
            xkb_mod_index_t alt_index;
            xkb_mod_index_t shift_index;
            xkb_mod_index_t super_index;
            xkb_mod_index_t caps_lock_index;
            xkb_mod_index_t num_lock_index;
            io::key_mode modifiers;
        } xkb;

        struct
        {
            ::libdecor *context;
            wl_callback *callback;
            bool ready;
        } libdecor;
        acul::lut_table<256, key_traits> keymap;
#ifdef AWIN_TEST_BUILD
        bool is_surface_placeholder_enabled = false;
#endif
    } *g_ctx;

    struct wayland_cursor : cursor::platform
    {
        wl_cursor *handle = nullptr;
        wl_buffer *buffer = nullptr;
        acul::point<int> size{}, hot{};
        int current_image = 0;
    };

    void add_seat_listener(wl_seat *seat);
    void add_data_device_listener(wl_data_device *device);

    void init_pcall_data(linux_platform_caller &caller);
    void init_wcall_data(linux_window_caller &caller);
    bool poll_monitors(acul::vector<monitor> &result);
    bool get_monitor_video_modes(const monitor *monitor, acul::vector<vid_mode> &result);
    bool get_monitor_video_mode(const monitor *monitor, vid_mode &result);
    void init_ccall_data(linux_cursor_caller &caller);

    cursor::platform *create_cursor(cursor::type);
    void assign_cursor(window *, cursor::platform *);
    void destroy_cursor(cursor::platform *);
    bool is_cursor_valid(const cursor::platform *);
} // namespace awin::platform::wayland
