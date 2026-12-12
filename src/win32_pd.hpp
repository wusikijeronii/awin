#pragma once

#include <acul/array.hpp>
#include <acul/lut_table.hpp>
#include <acul/pair.hpp>
#include <awin/types.hpp>
#include <windows.h>

namespace awin::platform
{
    struct key_traits
    {
        using value_type = u16;
        using enum_type = io::key;

        static constexpr enum_type unknown = io::key::unknown;

        static ACUL_CONSTEVAL void fill_lut_table(acul::array<enum_type, 256> &a)
        {
            a[VK_SPACE] = io::key::space;
            a[VK_OEM_7] = io::key::apostroph;
            a[VK_OEM_COMMA] = io::key::comma;
            a[VK_OEM_MINUS] = io::key::minus;
            a[VK_OEM_PERIOD] = io::key::period;
            a[VK_OEM_2] = io::key::slash;
            a[0x30] = io::key::d0;
            a[0x31] = io::key::d1;
            a[0x32] = io::key::d2;
            a[0x33] = io::key::d3;
            a[0x34] = io::key::d4;
            a[0x35] = io::key::d5;
            a[0x36] = io::key::d6;
            a[0x37] = io::key::d7;
            a[0x38] = io::key::d8;
            a[0x39] = io::key::d9;
            a[VK_OEM_1] = io::key::semicolon;
            a[VK_OEM_PLUS] = io::key::equal;
            a[0x41] = io::key::a;
            a[0x42] = io::key::b;
            a[0x43] = io::key::c;
            a[0x44] = io::key::d;
            a[0x45] = io::key::e;
            a[0x46] = io::key::f;
            a[0x47] = io::key::g;
            a[0x48] = io::key::h;
            a[0x49] = io::key::i;
            a[0x4A] = io::key::j;
            a[0x4B] = io::key::k;
            a[0x4C] = io::key::l;
            a[0x4D] = io::key::m;
            a[0x4E] = io::key::n;
            a[0x4F] = io::key::o;
            a[0x50] = io::key::p;
            a[0x51] = io::key::q;
            a[0x52] = io::key::r;
            a[0x53] = io::key::s;
            a[0x54] = io::key::t;
            a[0x55] = io::key::u;
            a[0x56] = io::key::v;
            a[0x57] = io::key::w;
            a[0x58] = io::key::x;
            a[0x59] = io::key::y;
            a[0x5A] = io::key::z;
            a[VK_OEM_4] = io::key::lbrace;
            a[VK_OEM_5] = io::key::backslash;
            a[VK_OEM_6] = io::key::rbrace;
            a[VK_OEM_3] = io::key::grave_accent;
            a[VK_ESCAPE] = io::key::escape;
            a[VK_RETURN] = io::key::enter;
            a[VK_TAB] = io::key::tab;
            a[VK_BACK] = io::key::backspace;
            a[VK_INSERT] = io::key::insert;
            a[VK_DELETE] = io::key::del;
            a[VK_RIGHT] = io::key::right;
            a[VK_LEFT] = io::key::left;
            a[VK_DOWN] = io::key::down;
            a[VK_UP] = io::key::up;
            a[VK_PRIOR] = io::key::page_up;
            a[VK_NEXT] = io::key::page_down;
            a[VK_HOME] = io::key::home;
            a[VK_END] = io::key::end;
            a[VK_CAPITAL] = io::key::caps_lock;
            a[VK_SCROLL] = io::key::scroll_lock;
            a[VK_NUMLOCK] = io::key::num_lock;
            a[VK_SNAPSHOT] = io::key::print_screen;
            a[VK_PAUSE] = io::key::pause;
            a[VK_F1] = io::key::f1;
            a[VK_F2] = io::key::f2;
            a[VK_F3] = io::key::f3;
            a[VK_F4] = io::key::f4;
            a[VK_F5] = io::key::f5;
            a[VK_F6] = io::key::f6;
            a[VK_F7] = io::key::f7;
            a[VK_F8] = io::key::f8;
            a[VK_F9] = io::key::f9;
            a[VK_F10] = io::key::f10;
            a[VK_F11] = io::key::f11;
            a[VK_F12] = io::key::f12;
            a[VK_F13] = io::key::f13;
            a[VK_F14] = io::key::f14;
            a[VK_F15] = io::key::f15;
            a[VK_F16] = io::key::f16;
            a[VK_F17] = io::key::f17;
            a[VK_F18] = io::key::f18;
            a[VK_F19] = io::key::f19;
            a[VK_F20] = io::key::f20;
            a[VK_F21] = io::key::f21;
            a[VK_F22] = io::key::f22;
            a[VK_F23] = io::key::f23;
            a[VK_F24] = io::key::f24;
            a[VK_NUMPAD0] = io::key::kp_0;
            a[VK_NUMPAD1] = io::key::kp_1;
            a[VK_NUMPAD2] = io::key::kp_2;
            a[VK_NUMPAD3] = io::key::kp_3;
            a[VK_NUMPAD4] = io::key::kp_4;
            a[VK_NUMPAD5] = io::key::kp_5;
            a[VK_NUMPAD6] = io::key::kp_6;
            a[VK_NUMPAD7] = io::key::kp_7;
            a[VK_NUMPAD8] = io::key::kp_8;
            a[VK_NUMPAD9] = io::key::kp_9;
            a[VK_DECIMAL] = io::key::kp_decimal;
            a[VK_DIVIDE] = io::key::kp_divide;
            a[VK_MULTIPLY] = io::key::kp_multiply;
            a[VK_SUBTRACT] = io::key::kp_subtract;
            a[VK_ADD] = io::key::kp_add;
            a[VK_RETURN] = io::key::kp_enter;
            a[VK_OEM_PLUS] = io::key::kp_equal;
            a[VK_LSHIFT] = io::key::lshift;
            a[VK_LCONTROL] = io::key::lcontrol;
            a[VK_LMENU] = io::key::lalt;
            a[VK_LWIN] = io::key::lsuper;
            a[VK_RSHIFT] = io::key::rshift;
            a[VK_RCONTROL] = io::key::rcontrol;
            a[VK_RMENU] = io::key::ralt;
            a[VK_RWIN] = io::key::rsuper;
            a[VK_APPS] = io::key::menu;
        }
    };

    extern struct context
    {
        HINSTANCE instance;
        WNDCLASSEXW win32_class;
        DWORD thread_id;
        int padding;
        acul::ipoint32 frame, screen;
        UINT dpi;
        u32 platform_flags{0};
        bool com_initialized{false};
        acul::lut_table<256, key_traits> keymap;
    } ctx;
} // namespace awin::platform
