#pragma once

#include <acul/enum.hpp>
#include <acul/point.hpp>
#include <acul/scalars.hpp>
#include <acul/type_traits.hpp>
#include <acul/vector.hpp>
#include <awin/symbol_export.h>

#define KEY_MOD_START_INDEX 106

// keys
namespace awin
{
    class window;
    struct monitor;

    namespace io
    {
        struct key_scope
        {
            enum enum_type : i16
            {
                unknown,
                space,
                apostroph,
                comma,
                minus,
                period,
                slash,
                d0,
                d1,
                d2,
                d3,
                d4,
                d5,
                d6,
                d7,
                d8,
                d9,
                semicolon,
                equal,
                a,
                b,
                c,
                d,
                e,
                f,
                g,
                h,
                i,
                j,
                k,
                l,
                m,
                n,
                o,
                p,
                q,
                r,
                s,
                t,
                u,
                v,
                w,
                x,
                y,
                z,
                lbrace,
                backslash,
                rbrace,
                grave_accent,
                escape,
                enter,
                tab,
                backspace,
                insert,
                del,
                right,
                left,
                down,
                up,
                page_up,
                page_down,
                home,
                end,
                print_screen,
                pause,
                f1,
                f2,
                f3,
                f4,
                f5,
                f6,
                f7,
                f8,
                f9,
                f10,
                f11,
                f12,
                f13,
                f14,
                f15,
                f16,
                f17,
                f18,
                f19,
                f20,
                f21,
                f22,
                f23,
                f24,
                kp_0,
                kp_1,
                kp_2,
                kp_3,
                kp_4,
                kp_5,
                kp_6,
                kp_7,
                kp_8,
                kp_9,
                kp_decimal,
                kp_divide,
                kp_multiply,
                kp_subtract,
                kp_add,
                kp_enter,
                kp_equal,
                caps_lock,
                scroll_lock,
                num_lock,
                lshift,
                lcontrol,
                lalt,
                lsuper,
                rshift,
                rcontrol,
                ralt,
                rsuper,
                menu,
                last = menu
            };
        };

        using key = key_scope::enum_type;

        struct mouse_key_scope
        {
            enum enum_type : i8
            {
                unknown = -1,
                left = 0,
                right = 1,
                middle = 2
            };
        };

        using mouse_key = mouse_key_scope::enum_type;

        struct key_press_state_scope
        {
            enum enum_type : i8
            {
                release,
                press,
                repeat
            };
        };

        using key_press_state = key_press_state_scope::enum_type;

        struct key_mode_scope
        {
            enum enum_type : i8
            {
                none = 0x0000,
                shift = 0x0001,
                control = 0x0002,
                alt = 0x0004,
                super = 0x0008,
                caps_lock = 0x0010,
                num_lock = 0x0020
            };
        };

        ACUL_ENUM_FLAGS(key_mode);
    } // namespace io

    class cursor
    {
    public:
        struct platform;

        enum class type
        {
            arrow,       // the regular arrow cursor.
            ibeam,       // the text input I-beam cursor.
            crosshair,   // the crosshair cursor.
            hand,        // the pointing hand cursor.
            resize_ew,   // the horizontal resize/move arrow cursor.  this is usually a horizontal double-headed arrow.
            resize_ns,   // the vertical resize/move cursor. this is usually a vertical double-headed arrow.
            resize_nwse, // the top-left to bottom-right diagonal resize/move cursor.  this is usually a diagonal
                         // double-headed arrow.
            resize_nesw, // the top-right to bottom-left diagonal resize/move cursor.  this is usually a diagonal
                         // double-headed arrow.
            resize_all,  // the omni-directional resize cursor/move.  this is usually either a combined horizontal and
                         // vertical double-headed arrow or a grabbing hand.
            not_allowed  // the operation-not-allowed shape.  this is usually a circle with a diagonal line through it.
        };

        cursor(platform *pd = NULL) : _pd(pd) {}

        cursor(const cursor &) = delete;
        cursor &operator=(const cursor &) = delete;

        AWIN_EXPORT cursor &operator=(cursor &&other) noexcept;

        // check if cursor is valid and was initialized.
        bool valid() const;

        // create a new cursor with the given type.
        AWIN_EXPORT static cursor create(type type);

        // assign cursor to the platform context
        void assign(window *window);

        AWIN_EXPORT void destroy();

    private:
        platform *_pd;

        friend cursor::platform *get_cursor_pd(cursor *cursor);
    };

    // flags for window creation, stored as u16 for memory efficiency.
    struct window_flags_scope
    {
        enum enum_type : u16
        {
            none = 0x0000,          // none
            resizable = 0x0001,     // allows window resizing.
            decorated = 0x0002,     // adds decorations like title bar and borders.
            fullscreen = 0x0004,    // enables fullscreen mode.
            minimize_box = 0x0008,  // includes a minimize button.
            maximize_box = 0x00010, // includes a maximize button.
            hidden = 0x00020,       // does not show the window on creation.
            minimized = 0x00040,    // minimized.
            maximized = 0x0080,     // maximized.
            extended_nc_area = 0x00100,
        };
    };

    ACUL_ENUM_FLAGS(window_flags);

    struct window_state_flags_scope
    {
        enum enum_type : u8
        {
            none = 0x0,
            cursor_hidden = 0x1,
            focused = 0x2,
            accepts_surface_update = 0x4,
            ready_to_close = 0x8,
            active_resizing = 0x10
        };
    };

    ACUL_ENUM_FLAGS(window_state_flags);

    inline void set_window_state_flag(window_state_flags &flags, window_state_flags flag, bool value)
    {
        if (value) flags |= flag;
        else flags &= ~flag;
    }

#define AWIN_DEFAULT_FLAGS                                                                                \
    awin::window_flags::resizable | awin::window_flags::minimize_box | awin::window_flags::maximize_box | \
        awin::window_flags::decorated

    struct image
    {
        acul::ipoint32 dimenstions;
        const void *pixels;
    };

    struct window_data
    {
        window *owner;
        acul::ipoint32 dimenstions;
        window_flags flags;
        window_state_flags state_flags{window_state_flags::accepts_surface_update};
        const monitor *active_monitor = nullptr;
        acul::ipoint32 resize_limit{0, 0};
        io::key_press_state keys[io::key::last + 1];
        class cursor *cursor{NULL};
    };
} // namespace awin
