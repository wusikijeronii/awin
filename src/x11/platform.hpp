#pragma once

#include <acul/array.hpp>
#include <acul/lut_table.hpp>
#include <acul/pair.hpp>
#include <acul/string/string.hpp>
#include "../env.hpp"
#include "../linux_pd.hpp"
#include "../linux_transfer.hpp"
#include "keys.hpp"
#include "loaders.hpp"

namespace awin::platform::x11
{
    inline void unload(void *&handle)
    {
        if (!handle) return;
        dlclose(handle);
        handle = nullptr;
    }

    struct extension_data
    {
        int event_base;
        int error_base;
        int major;
        int minor;
        bool init = false;
    };

    struct xkb_data : extension_data, xkb_loader
    {
        int major_op_code;
        bool detectable = false;
        unsigned int group;
    };

    struct xcb_data : xcb_loader
    {
        bool is_extension_present = false;
    };

    struct xi_data : extension_data, xi_loader
    {
        int major_op_code;
    };

    struct xlib_data : xlib_loader
    {
        xkb_data xkb;
        xi_data xi;
        xcb_data xcb;
        xcursor_loader xcursor;
        struct xrandr_data : extension_data, xrandr_loader
        {
        } randr;
    };

    struct wm_atoms
    {
        Atom NET_SUPPORTED;
        Atom NET_SUPPORTING_WM_CHECK;
        Atom WM_PROTOCOLS;
        Atom WM_STATE;
        Atom WM_DELETE_WINDOW;
        Atom NET_WM_NAME;
        Atom NET_WM_ICON_NAME;
        Atom NET_WM_ICON;
        Atom NET_WM_PID;
        Atom NET_WM_PING;
        Atom NET_WM_WINDOW_TYPE;
        Atom NET_WM_WINDOW_TYPE_NORMAL;
        Atom NET_WM_STATE;
        Atom NET_WM_STATE_ABOVE;
        Atom NET_WM_STATE_FULLSCREEN;
        Atom NET_WM_STATE_MAXIMIZED_VERT;
        Atom NET_WM_STATE_MAXIMIZED_HORZ;
        Atom NET_WM_STATE_DEMANDS_ATTENTION;
        Atom NET_WM_BYPASS_COMPOSITOR;
        Atom NET_WM_FULLSCREEN_MONITORS;
        Atom NET_WM_WINDOW_OPACITY;
        Atom NET_WM_CM_Sx;
        Atom NET_WORKAREA;
        Atom NET_CURRENT_DESKTOP;
        Atom NET_ACTIVE_WINDOW;
        Atom NET_FRAME_EXTENTS;
        Atom NET_REQUEST_FRAME_EXTENTS;
        Atom MOTIF_WM_HINTS;
    };

    struct selection_atoms
    {
        Atom TARGETS;
        Atom MULTIPLE;
        Atom INCR;
        Atom CLIPBOARD;
        Atom PRIMARY;
        Atom CLIPBOARD_MANAGER;
        Atom SAVE_TARGETS;
        Atom NULL_;
        Atom UTF8_STRING;
        Atom COMPOUND_STRING;
        Atom ATOM_PAIR;
        Atom AWIN_SELECTION;
    };

    struct x11_cursor final : cursor::platform
    {
        ::Cursor handle = 0;
    };

    struct key_traits
    {
        using value_type = uint16_t;
        using enum_type = io::key;

        static constexpr enum_type unknown = io::key::unknown;

        static consteval void fill_lut_table(acul::array<enum_type, 256> &a)
        {
            a[X11_KEY_SPACE] = io::key::space;
            a[X11_KEY_APOSTROPHE] = io::key::apostroph;
            a[X11_KEY_COMMA] = io::key::comma;
            a[X11_KEY_MINUS] = io::key::minus;
            a[X11_KEY_PERIOD] = io::key::period;
            a[X11_KEY_SLASH] = io::key::slash;
            a[X11_KEY_0] = io::key::d0;
            a[X11_KEY_1] = io::key::d1;
            a[X11_KEY_2] = io::key::d2;
            a[X11_KEY_3] = io::key::d3;
            a[X11_KEY_4] = io::key::d4;
            a[X11_KEY_5] = io::key::d5;
            a[X11_KEY_6] = io::key::d6;
            a[X11_KEY_7] = io::key::d7;
            a[X11_KEY_8] = io::key::d8;
            a[X11_KEY_9] = io::key::d9;
            a[X11_KEY_SEMICOLON] = io::key::semicolon;
            a[X11_KEY_EQUAL] = io::key::equal;
            a[X11_KEY_A] = io::key::a;
            a[X11_KEY_B] = io::key::b;
            a[X11_KEY_C] = io::key::c;
            a[X11_KEY_D] = io::key::d;
            a[X11_KEY_E] = io::key::e;
            a[X11_KEY_F] = io::key::f;
            a[X11_KEY_G] = io::key::g;
            a[X11_KEY_H] = io::key::h;
            a[X11_KEY_I] = io::key::i;
            a[X11_KEY_J] = io::key::j;
            a[X11_KEY_K] = io::key::k;
            a[X11_KEY_L] = io::key::l;
            a[X11_KEY_M] = io::key::m;
            a[X11_KEY_N] = io::key::n;
            a[X11_KEY_O] = io::key::o;
            a[X11_KEY_P] = io::key::p;
            a[X11_KEY_Q] = io::key::q;
            a[X11_KEY_R] = io::key::r;
            a[X11_KEY_S] = io::key::s;
            a[X11_KEY_T] = io::key::t;
            a[X11_KEY_U] = io::key::u;
            a[X11_KEY_V] = io::key::v;
            a[X11_KEY_W] = io::key::w;
            a[X11_KEY_X] = io::key::x;
            a[X11_KEY_Y] = io::key::y;
            a[X11_KEY_Z] = io::key::z;
            a[X11_KEY_BRACKETLEFT] = io::key::lbrace;
            a[X11_KEY_BACKSLASH] = io::key::backslash;
            a[X11_KEY_BRACKETRIGHT] = io::key::rbrace;
            a[X11_KEY_GRAVE] = io::key::grave_accent;
            a[X11_KEY_ESCAPE] = io::key::escape;
            a[X11_KEY_RETURN] = io::key::enter;
            a[X11_KEY_TAB] = io::key::tab;
            a[X11_KEY_BACKSPACE] = io::key::backspace;
            a[X11_KEY_INSERT] = io::key::insert;
            a[X11_KEY_DELETE] = io::key::del;
            a[X11_KEY_RIGHT] = io::key::right;
            a[X11_KEY_LEFT] = io::key::left;
            a[X11_KEY_DOWN] = io::key::down;
            a[X11_KEY_UP] = io::key::up;
            a[X11_KEY_PRIOR] = io::key::page_up;
            a[X11_KEY_NEXT] = io::key::page_down;
            a[X11_KEY_HOME] = io::key::home;
            a[X11_KEY_END] = io::key::end;
            a[X11_KEY_CAPS_LOCK] = io::key::caps_lock;
            a[X11_KEY_SCROLL_LOCK] = io::key::scroll_lock;
            a[X11_KEY_NUM_LOCK] = io::key::num_lock;
            a[X11_KEY_PRINT] = io::key::print_screen;
            a[X11_KEY_PRINT2] = io::key::print_screen;
            a[X11_KEY_PAUSE] = io::key::pause;
            a[X11_KEY_F1] = io::key::f1;
            a[X11_KEY_F2] = io::key::f2;
            a[X11_KEY_F3] = io::key::f3;
            a[X11_KEY_F4] = io::key::f4;
            a[X11_KEY_F5] = io::key::f5;
            a[X11_KEY_F6] = io::key::f6;
            a[X11_KEY_F7] = io::key::f7;
            a[X11_KEY_F8] = io::key::f8;
            a[X11_KEY_F9] = io::key::f9;
            a[X11_KEY_F10] = io::key::f10;
            a[X11_KEY_F11] = io::key::f11;
            a[X11_KEY_F12] = io::key::f12;
            a[X11_KEY_XF86TOOLS2] = io::key::f13;
            a[X11_KEY_XF86LAUNCH5] = io::key::f14;
            a[X11_KEY_XF86LAUNCH6] = io::key::f15;
            a[X11_KEY_XF86LAUNCH7] = io::key::f16;
            a[X11_KEY_XF86LAUNCH8] = io::key::f17;
            a[X11_KEY_XF86LAUNCH9] = io::key::f18;
            a[X11_KEY_F19] = io::key::f19;
            a[X11_KEY_XF86AUDIOMICMUTE] = io::key::f20;
            a[X11_KEY_XF86TOUCHPADTOGGLE] = io::key::f21;
            a[X11_KEY_XF86TOUCHPADON] = io::key::f22;
            a[X11_KEY_XF86TOUCHPADOFF] = io::key::f23;
            a[X11_KEY_PROG3] = io::key::f24;
            a[X11_KEY_KP_INSERT] = io::key::kp_0;
            a[X11_KEY_KP_DELETE] = io::key::kp_1;
            a[X11_KEY_KP_DOWN] = io::key::kp_2;
            a[X11_KEY_KP_NEXT] = io::key::kp_3;
            a[X11_KEY_KP_LEFT] = io::key::kp_4;
            a[X11_KEY_KP_BEGIN] = io::key::kp_5;
            a[X11_KEY_KP_RIGHT] = io::key::kp_6;
            a[X11_KEY_KP_HOME] = io::key::kp_7;
            a[X11_KEY_KP_UP] = io::key::kp_8;
            a[X11_KEY_KP_PRIOR] = io::key::kp_9;
            a[X11_KEY_KP_DECIMAL] = io::key::kp_decimal;
            a[X11_KEY_KP_DIVIDE] = io::key::kp_divide;
            a[X11_KEY_KP_MULTIPLY] = io::key::kp_multiply;
            a[X11_KEY_KP_SUBTRACT] = io::key::kp_subtract;
            a[X11_KEY_KP_ADD] = io::key::kp_add;
            a[X11_KEY_KP_ENTER] = io::key::kp_enter;
            a[X11_KEY_KP_EQUAL] = io::key::kp_equal;
            a[X11_KEY_SHIFT_L] = io::key::lshift;
            a[X11_KEY_CONTROL_L] = io::key::lcontrol;
            a[X11_KEY_ALT_L] = io::key::lalt;
            a[X11_KEY_SUPER_L] = io::key::lsuper;
            a[X11_KEY_SHIFT_R] = io::key::rshift;
            a[X11_KEY_CONTROL_R] = io::key::rcontrol;
            a[X11_KEY_ALT_R] = io::key::ralt;
            a[X11_KEY_SUPER_R] = io::key::rsuper;
            a[X11_KEY_MENU] = io::key::menu;
        }
    };

    extern AWIN_EXPORT struct context
    {
        transfer::drag xdnd;
        acul::vector<Atom> xdnd_types;
        ::Window source_window = 0;

        xlib_data xlib;
        Display *display;
        int screen;
        ::Window root;
        ::Window helper_window; // Helper window for IPC
        x11_cursor hidden_cursor;
        XContext xcontext;
        bool utf8 = false;
        XIM im;
        acul::fpoint32 dpi;
        int empty_pipe[2];
        int error_code;
        XErrorHandler error_handler = NULL;
        acul::string primary_selection_string;
        window_data *focused_window = nullptr;
        struct x11_window_data *active_resize_window = nullptr;
        acul::lut_table<256, key_traits> keymap;
        wm_atoms wm;                  // Window manager atoms
        selection_atoms select_atoms; // Selection (clipboard) atoms

        ~context()
        {
            unload(xlib.randr.handle);
            unload(xlib.xcb.handle);
            unload(xlib.xi.handle);
            unload(xlib.xcursor.handle);
            unload(xlib.handle);
        }
    } *g_ctx;

    bool init_platform();

    void destroy_platform();

    // X error handler
    //
    inline int error_handler(Display *display, XErrorEvent *ev)
    {
        if (g_ctx->display != display) return 0;
        g_ctx->error_code = ev->error_code;
        char buf[128];
        g_ctx->xlib.XGetErrorText(g_ctx->display, ev->error_code, buf, sizeof(buf));
        AWIN_LOG_ERROR("error: code=%d (%s), req=%d.%d, res=0x%lx", ev->error_code, buf, ev->request_code,
                       ev->minor_code, ev->resourceid);
        return 0;
    }

    // Sets the X error handler callback
    //
    inline void grab_error_handler()
    {
        ACUL_ASSERT(g_ctx->error_handler == NULL);
        g_ctx->error_code = Success;
        g_ctx->error_handler = g_ctx->xlib.XSetErrorHandler(error_handler);
    }

    inline void release_error_handler()
    {
        // Synchronize to make sure all commands are processed
        g_ctx->xlib.XSync(g_ctx->display, False);
        g_ctx->xlib.XSetErrorHandler(g_ctx->error_handler);
        g_ctx->error_handler = NULL;
    }

    inline unsigned long get_window_property(XID window, Atom property, Atom type, unsigned char **value)
    {
        Atom actual_type;
        int actual_format;
        unsigned long item_count, bytes_after;

        g_ctx->xlib.XGetWindowProperty(g_ctx->display, window, property, 0, LONG_MAX, False, type, &actual_type,
                                       &actual_format, &item_count, &bytes_after, value);

        return item_count;
    }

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
} // namespace awin::platform::x11
