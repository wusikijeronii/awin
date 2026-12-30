#include <acul/hash/hashmap.hpp>
#include <acul/hash/hashset.hpp>
#include <acul/string/string.hpp>
#include <awin/awin.hpp>
#include <awin/mime_types.hpp>
#include <awin/native_access.hpp>
#include <dbt.h>
#include <ole2.h>
#include <shellapi.h>
#include <shlobj.h>
#include <windef.h>
#include <windowsx.h>
#include "env.hpp"
#include "win32_pd.hpp"

namespace awin
{
    struct cursor::platform
    {
        HCURSOR cursor = NULL;
    };

    void cursor::destroy()
    {
        acul::mem_allocator<platform>::deallocate(_pd);
        _pd = nullptr;
    }

    bool cursor::valid() const { return _pd->cursor != NULL; }

    namespace platform
    {
        bool poll_monitors(acul::vector<monitor> &result);

        context ctx;

        struct win32_window_data final : window_data
        {
            acul::u16string title;
            DWORD style;
            DWORD ex_style;
            HWND hwnd;
            WCHAR high_surrogate;
            acul::ipoint32 saved_cursor_pos{0, 0};
            bool cursor_tracked{false};
            bool raw_input{false};
            LPBYTE raw_input_data{nullptr};
            UINT raw_input_size{0};
            bool has_background_hint{false};
            COLORREF background_color{RGB(35, 35, 35)};
            u8 resize_flags{0};
        };

        DWORD get_window_style(window_flags flags)
        {
            DWORD style = WS_CLIPSIBLINGS | WS_CLIPCHILDREN;
            const bool decorated = flags & window_flags::decorated;
            const bool undecorated_resizable = !decorated && (flags & window_flags::resizable);
            if ((flags & window_flags::fullscreen) || (!decorated && !undecorated_resizable)) style |= WS_POPUP;
            if (decorated || (flags & (window_flags::minimize_box | window_flags::maximize_box))) style |= WS_SYSMENU;
            if (flags & window_flags::minimize_box) style |= WS_MINIMIZEBOX;
            if (flags & window_flags::maximize_box) style |= WS_MAXIMIZEBOX;
            if (flags & window_flags::resizable) style |= WS_THICKFRAME;
            if (decorated) style |= WS_CAPTION;
            return style;
        }

        static bool is_borderless_resizable(const win32_window_data *window)
        {
            return window && !(window->flags & window_flags::decorated) && (window->flags & window_flags::resizable) &&
                   !(window->flags & window_flags::fullscreen);
        }

        static acul::ipoint32 get_resize_frame(HWND hwnd)
        {
            const UINT dpi = GetDpiForWindow(hwnd);
            const i32 padding = GetSystemMetricsForDpi(SM_CXPADDEDBORDER, dpi);
            return {GetSystemMetricsForDpi(SM_CXFRAME, dpi) + padding,
                    GetSystemMetricsForDpi(SM_CYFRAME, dpi) + padding};
        }

        static void remove_frame_from_client_area(HWND hwnd, RECT *area)
        {
            const auto frame = get_resize_frame(hwnd);
            area->left += frame.x;
            area->right -= frame.x;
            area->bottom -= frame.y;

            if (IsZoomed(hwnd)) area->top += frame.y;
        }

        static acul::ipoint32 client_to_window_dimensions(i32 width, i32 height, DWORD style, DWORD ex_style,
                                                          window_flags flags)
        {
            if (width == CW_USEDEFAULT || height == CW_USEDEFAULT || (flags & window_flags::fullscreen))
                return {width, height};
            if (!(flags & window_flags::decorated) && (flags & window_flags::resizable)) return {width, height};

            RECT rect{0, 0, width, height};
            const UINT dpi = GetDpiForSystem();
            if (!AdjustWindowRectExForDpi(&rect, style, FALSE, ex_style, dpi > 0 ? dpi : 96u))
                AdjustWindowRectEx(&rect, style, FALSE, ex_style);
            return {rect.right - rect.left, rect.bottom - rect.top};
        }

        static LRESULT hit_test_borderless_resize(HWND hwnd, const win32_window_data *window, LPARAM lParam)
        {
            if (!is_borderless_resizable(window) || IsZoomed(hwnd)) return HTCLIENT;

            RECT rect{};
            if (!GetWindowRect(hwnd, &rect)) return HTCLIENT;

            const auto border = get_resize_frame(hwnd);
            const POINT point{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};

            const bool left = point.x >= rect.left && point.x < rect.left + border.x;
            const bool right = point.x < rect.right && point.x >= rect.right - border.x;
            const bool top = point.y >= rect.top && point.y < rect.top + border.y;
            const bool bottom = point.y < rect.bottom && point.y >= rect.bottom - border.y;

            if (top && left) return HTTOPLEFT;
            if (top && right) return HTTOPRIGHT;
            if (bottom && left) return HTBOTTOMLEFT;
            if (bottom && right) return HTBOTTOMRIGHT;
            if (left) return HTLEFT;
            if (right) return HTRIGHT;
            if (top) return HTTOP;
            if (bottom) return HTBOTTOM;
            return HTCLIENT;
        }

        static io::key_mode get_key_mods()
        {
            io::key_mode mods;
            if (GetKeyState(VK_SHIFT) & 0x8000) mods |= io::key_mode::shift;
            if (GetKeyState(VK_CONTROL) & 0x8000) mods |= io::key_mode::control;
            if (GetKeyState(VK_MENU) & 0x8000) mods |= io::key_mode::alt;
            if ((GetKeyState(VK_LWIN) | GetKeyState(VK_RWIN)) & 0x8000) mods |= io::key_mode::super;
            if (GetKeyState(VK_CAPITAL) & 1) mods |= io::key_mode::caps_lock;
            if (GetKeyState(VK_NUMLOCK) & 1) mods |= io::key_mode::num_lock;
            return mods;
        }

        static void update_primary_screen_cache()
        {
            const monitor *monitor = get_primary_monitor();
            if (monitor)
            {
                ctx.screen.x = monitor->dimensions.x;
                ctx.screen.y = monitor->dimensions.y;
            }
            if (ctx.screen.x <= 0 || ctx.screen.y <= 0)
            {
                ctx.screen.x = GetSystemMetrics(SM_CXSCREEN);
                ctx.screen.y = GetSystemMetrics(SM_CYSCREEN);
            }
        }

        static const monitor *find_monitor_by_position(acul::ipoint32 position)
        {
            for (const auto &monitor : get_monitors())
                if (monitor.position == position) return &monitor;
            return get_primary_monitor();
        }

        static void update_window_monitor_if_needed(win32_window_data *window)
        {
            if (!window) return;
            if (window->active_monitor &&
                (IsZoomed(window->hwnd) || (window->flags & (window_flags::maximized | window_flags::fullscreen))))
                return;

            HMONITOR hmonitor = MonitorFromWindow(window->hwnd, MONITOR_DEFAULTTONEAREST);
            if (!hmonitor) return;

            MONITORINFO info{};
            info.cbSize = sizeof(info);
            if (!GetMonitorInfoW(hmonitor, &info)) return;

            const acul::ipoint32 monitor_position{info.rcMonitor.left, info.rcMonitor.top};
            if (window->active_monitor && window->active_monitor->position == monitor_position) return;
            update_window_monitor(window, find_monitor_by_position(monitor_position));
        }

        static BOOL CALLBACK refresh_window_monitor_callback(HWND hwnd, LPARAM)
        {
            auto *window = reinterpret_cast<win32_window_data *>(GetPropW(hwnd, L"AWIN"));
            if (!window) return TRUE;
            window->active_monitor = nullptr;
            update_window_monitor_if_needed(window);
            return TRUE;
        }

        static void refresh_all_window_monitors() { EnumWindows(refresh_window_monitor_callback, 0); }

        static bool fill_window_background(win32_window_data *window, HDC hdc, const RECT &rect)
        {
            if (!window || !window->has_background_hint || !hdc) return false;
            HBRUSH brush = CreateSolidBrush(window->background_color);
            FillRect(hdc, &rect, brush);
            DeleteObject(brush);
            return true;
        }

        void on_focus_kill(win32_window_data *wd)
        {
            if (!wd) return;
            set_window_state_flag(wd->state_flags, window_state_flags::focused, false);
            acul::events::dispatch_event_group<focus_event>(g_env->events.focus, wd->owner, false);
            wd->high_surrogate = 0;
            release_pressed_keys(wd);
            if (!wd->raw_input) return;
            const RAWINPUTDEVICE rid = {0x01, 0x02, RIDEV_REMOVE, NULL};
            if (!RegisterRawInputDevices(&rid, 1, sizeof(rid)))
                AWIN_LOG_ERROR("failed to remove raw input device. Error code: %lu", GetLastError());
            else wd->raw_input = false;
        }

        LRESULT CALLBACK wnd_proc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
        {
            auto *window = (win32_window_data *)GetPropW(hwnd, L"AWIN");
            auto &events = g_env->events;
            switch (uMsg)
            {
                case WM_CREATE:
                {
                    CREATESTRUCT *create_struct = reinterpret_cast<CREATESTRUCT *>(lParam);
                    window = reinterpret_cast<win32_window_data *>(create_struct->lpCreateParams);
                    if (!window) break;
                    SetPropW(hwnd, L"AWIN", reinterpret_cast<HANDLE>(window));
                    ctx.dpi = GetDpiForWindow(hwnd);
                    update_primary_screen_cache();
                    if (window->flags & window_flags::fullscreen)
                    {
                        SetWindowPos(hwnd, HWND_NOTOPMOST, 0, 0, ctx.screen.x, ctx.screen.y, SWP_SHOWWINDOW);
                        return 0;
                    }
                    if (is_borderless_resizable(window))
                    {
                        // Force the custom non-client calculation before the first show, so the initial layout
                        // cannot retain a system caption strip.
                        SetWindowPos(hwnd, nullptr, 0, 0, 0, 0,
                                     SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
                    }
                    break;
                }
                case WM_NCCREATE:
                {
                    EnableNonClientDpiScaling(hwnd);
                    CREATESTRUCT *create_struct = reinterpret_cast<CREATESTRUCT *>(lParam);
                    window = reinterpret_cast<win32_window_data *>(create_struct->lpCreateParams);
                    if (window)
                    {
                        window->hwnd = hwnd;
                        SetPropW(hwnd, L"AWIN", reinterpret_cast<HANDLE>(window));
                    }
                    break;
                }
                case WM_NCCALCSIZE:
                {
                    if (!wParam || !is_borderless_resizable(window)) break;
                    remove_frame_from_client_area(hwnd, &reinterpret_cast<NCCALCSIZE_PARAMS *>(lParam)->rgrc[0]);
                    return 0;
                }
                case WM_NCHITTEST:
                {
                    if (!is_borderless_resizable(window)) break;
                    return hit_test_borderless_resize(hwnd, window, lParam);
                }
                case WM_ERASEBKGND:
                {
                    RECT rect{};
                    if (GetClientRect(hwnd, &rect)) fill_window_background(window, reinterpret_cast<HDC>(wParam), rect);
                    return TRUE;
                }

                case WM_PAINT:
                {
                    PAINTSTRUCT ps{};
                    HDC hdc = BeginPaint(hwnd, &ps);
                    fill_window_background(window, hdc, ps.rcPaint);
                    EndPaint(hwnd, &ps);
                    return 0;
                }
                case WM_LBUTTONDOWN:
                case WM_RBUTTONDOWN:
                case WM_MBUTTONDOWN:
                case WM_XBUTTONDOWN:
                case WM_LBUTTONUP:
                case WM_RBUTTONUP:
                case WM_MBUTTONUP:
                case WM_XBUTTONUP:
                {
                    io::mouse_key button;
                    io::key_press_state action;
                    switch (uMsg)
                    {
                        case WM_LBUTTONDOWN:
                            button = io::mouse_key::left;
                            action = io::key_press_state::press;
                            break;
                        case WM_LBUTTONUP:
                            button = io::mouse_key::left;
                            action = io::key_press_state::release;
                            break;
                        case WM_RBUTTONDOWN:
                            button = io::mouse_key::right;
                            action = io::key_press_state::press;
                            break;
                        case WM_RBUTTONUP:
                            button = io::mouse_key::right;
                            action = io::key_press_state::release;
                            break;
                        case WM_MBUTTONDOWN:
                            button = io::mouse_key::middle;
                            action = io::key_press_state::press;
                            break;
                        case WM_MBUTTONUP:
                            button = io::mouse_key::middle;
                            action = io::key_press_state::release;
                            break;
                        default:
                            button = io::mouse_key::unknown;
                            action = io::key_press_state::release;
                            break;
                    };

                    // Keep receiving button-release even when pointer leaves the window.
                    // Do not interfere with hidden-cursor capture mode.
                    if (!(window->state_flags & window_state_flags::cursor_hidden))
                    {
                        if (action == io::key_press_state::press)
                        {
                            if (GetCapture() != hwnd) SetCapture(hwnd);
                        }
                        else
                        {
                            const bool any_button_down =
                                (wParam & (MK_LBUTTON | MK_RBUTTON | MK_MBUTTON | MK_XBUTTON1 | MK_XBUTTON2)) != 0;
                            if (!any_button_down && GetCapture() == hwnd) ReleaseCapture();
                        }
                    }

                    acul::events::dispatch_event_group<mouse_click_event>(events.mouse_click, window->owner, button,
                                                                          action);
                    break;
                }
                case WM_WINDOWPOSCHANGED:
                {
                    auto *wp = reinterpret_cast<WINDOWPOS *>(lParam);
                    if (window && (wp->flags & 0x8000) && IsIconic(window->hwnd)) on_focus_kill(window);
                    if (window && (!(wp->flags & SWP_NOMOVE) || !(wp->flags & SWP_NOSIZE)))
                        update_window_monitor_if_needed(window);
                    break;
                }
                case WM_SETFOCUS:
                {
                    set_window_state_flag(window->state_flags, window_state_flags::focused, true);
                    acul::events::dispatch_event_group<focus_event>(events.focus, window->owner, true);
                    const RAWINPUTDEVICE rid = {0x01, 0x02, RIDEV_INPUTSINK, hwnd};
                    if (!RegisterRawInputDevices(&rid, 1, sizeof(rid)))
                        AWIN_LOG_ERROR("failed to register raw input device. Error code: %lu", GetLastError());
                    else window->raw_input = true;
                    break;
                }
                case WM_KILLFOCUS:
                    on_focus_kill(window);
                    break;
                case WM_CHAR:
                case WM_SYSCHAR:
                {
                    if (IS_HIGH_SURROGATE(wParam)) window->high_surrogate = wParam;
                    else if (IS_LOW_SURROGATE(wParam))
                    {
                        if (window->high_surrogate)
                        {
                            u32 codepoint = (((window->high_surrogate - 0xD800) << 10) | (wParam - 0xDC00)) + 0x10000;
                            window->high_surrogate = 0;
                            acul::events::dispatch_event_group<char_input_event>(events.char_input, window->owner,
                                                                                 codepoint);
                        }
                    }
                    else acul::events::dispatch_event_group<char_input_event>(events.char_input, window->owner, wParam);

                    if (uMsg == WM_SYSCHAR) break;
                    return 0;
                }

                case WM_UNICHAR:
                {
                    if (wParam == UNICODE_NOCHAR)
                    {
                        // WM_UNICHAR is not sent by windows, but is sent by some
                        // third-party input method engine
                        // Returning TRUE here announces support for this message
                        return TRUE;
                    }
                    acul::events::dispatch_event_group<char_input_event>(events.char_input, window->owner, wParam);
                    return 0;
                }
                case WM_SYSCOMMAND:
                {
                    switch (wParam & 0xfff0)
                    {
                        case SC_SCREENSAVE:
                        case SC_MONITORPOWER:
                        {
                            if (window->flags & window_flags::fullscreen) return 0;
                            else break;
                        }
                    }
                    break;
                }
                case WM_KEYDOWN:
                case WM_SYSKEYDOWN:
                case WM_KEYUP:
                case WM_SYSKEYUP:
                {
                    const auto action =
                        (HIWORD(lParam) & KF_UP) ? io::key_press_state::release : io::key_press_state::press;
                    const auto mods = get_key_mods();
                    io::key key = io::key::unknown;
                    switch (wParam)
                    {
                        case VK_MENU:
                            key = (HIWORD(lParam) & KF_EXTENDED) ? io::key::ralt : io::key::lalt;
                            break;
                        case VK_SHIFT:
                        {
                            if (action == io::key_press_state::release)
                            {
                                // HACK: Release both Shift keys on Shift up event, as when both
                                //       are pressed the first release does not dispatch any event
                                input_key(window, io::key::lshift, action, mods);
                                input_key(window, io::key::rshift, action, mods);
                            }
                            else key = (HIWORD(lParam) & KF_EXTENDED) ? io::key::rshift : io::key::lshift;
                            break;
                        }
                        case VK_CONTROL:
                        {
                            if (HIWORD(lParam) & KF_EXTENDED) key = io::key::rcontrol;
                            else
                            {
                                // NOTE: Alt Gr sends Left Ctrl followed by Right Alt
                                // HACK: We only want one event for Alt Gr, so if we detect
                                //       this sequence we discard this Left Ctrl message now
                                //       and later report Right Alt normally
                                MSG next;
                                const DWORD time = GetMessageTime();

                                if (PeekMessageW(&next, NULL, 0, 0, PM_NOREMOVE))
                                {
                                    if (next.message == WM_KEYDOWN || next.message == WM_SYSKEYDOWN ||
                                        next.message == WM_KEYUP || next.message == WM_SYSKEYUP)
                                    {
                                        if (next.wParam == VK_MENU && (HIWORD(next.lParam) & KF_EXTENDED) &&
                                            next.time == time)
                                            break;
                                    }
                                }

                                // This is a regular Left Ctrl message
                                key = io::key::lcontrol;
                            }
                            break;
                        }
                        case VK_PROCESSKEY:
                            // IME notifies that keys have been filtered by setting the
                            // virtual key-code to VK_PROCESSKEY
                            break;
                        case VK_SNAPSHOT:
                            // HACK: Key down is not reported for the Print Screen key
                            input_key(window, key, io::key_press_state::press, mods);
                            input_key(window, key, io::key_press_state::release, mods);
                            break;
                        default:
                        {
                            key = ctx.keymap.find(wParam);
                            break;
                        }
                    }

                    if (key != io::key::unknown) input_key(window, key, action, mods);
                    // Prevent Alt to call Menu Behavior
                    if (wParam == VK_MENU) return 0;
                    break;
                }
                case WM_MOUSEMOVE:
                {
                    if (!window->cursor_tracked)
                    {
                        TRACKMOUSEEVENT tme;
                        ZeroMemory(&tme, sizeof(tme));
                        tme.cbSize = sizeof(tme);
                        tme.dwFlags = TME_LEAVE;
                        tme.hwndTrack = window->hwnd;
                        TrackMouseEvent(&tme);
                        window->cursor_tracked = true;
                        acul::events::dispatch_event_group<mouse_enter_event>(events.mouse_enter, window->owner, true);
                    }
                    acul::events::dispatch_event_group<pos_event>(
                        events.mouse_move, event_id::mouse_move, window->owner,
                        acul::ipoint32(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)));
                    return 0;
                }
                case WM_MOUSELEAVE:
                    window->cursor_tracked = false;
                    acul::events::dispatch_event_group<mouse_enter_event>(events.mouse_enter, window->owner, false);
                    return 0;
                case WM_MOUSEWHEEL:
                    acul::events::dispatch_event_group<scroll_event>(events.scroll, window->owner, 0,
                                                                     (SHORT)HIWORD(wParam) / (f64)WHEEL_DELTA);
                    return 0;
                case WM_MOUSEHWHEEL:
                {
                    // This message is only sent on windows Vista and later
                    // NOTE: The X-axis is inverted for consistency with macOS and X11
                    acul::events::dispatch_event_group<scroll_event>(events.scroll, window->owner,
                                                                     -((SHORT)HIWORD(wParam) / (f64)WHEEL_DELTA), 0);
                    return 0;
                }
                case WM_SIZE:
                {
                    acul::ipoint32 dimenstions(LOWORD(lParam), HIWORD(lParam));
                    if (!(window->flags & window_flags::hidden))
                    {
                        bool want_min = (wParam == SIZE_MINIMIZED);
                        bool want_max = (wParam == SIZE_MAXIMIZED);
                        if ((window->flags & window_flags::minimized) != want_min)
                        {
                            if (want_min)
                            {
                                window->flags |= window_flags::minimized;
                                dimenstions = {0, 0};
                            }
                            else window->flags &= ~window_flags::minimized;
                            acul::events::dispatch_event_group<state_event>(events.minimize, event_id::minimize,
                                                                            window->owner, want_min);
                        }
                        if ((window->flags & window_flags::maximized) != want_max)
                        {
                            if (want_max) window->flags |= window_flags::maximized;
                            else window->flags &= ~window_flags::maximized;
                            acul::events::dispatch_event_group<state_event>(events.maximize, event_id::maximize,
                                                                            window->owner, want_max);
                        }
                    }
                    if (dimenstions != window->dimenstions)
                    {
                        window->dimenstions = dimenstions;
                        resize_flags resize_flags{window->resize_flags};
                        if (resize_flags & resize_flags::repeat_begin)
                        {
                            resize_flags |= resize_flags::repeat;
                            set_window_state_flag(window->state_flags, window_state_flags::active_resizing, true);
                        }
                        acul::events::dispatch_event_group<resize_event>(events.resize, window->owner, dimenstions,
                                                                         resize_flags);
                        window->resize_flags &= ~resize_flags::repeat_begin;
                        update_window_monitor_if_needed(window);
                    }
                    return 0;
                }
                case WM_ENTERSIZEMOVE:
                    if (window)
                    {
                        window->resize_flags |= resize_flags::repeat | resize_flags::repeat_begin;
                        set_window_state_flag(window->state_flags, window_state_flags::accepts_surface_update, false);
                    }
                    break;
                case WM_EXITSIZEMOVE:
                    if (window)
                    {
                        acul::events::dispatch_event_group<resize_event>(
                            events.resize, window->owner, window->dimenstions,
                            resize_flags::repeat | resize_flags::repeat_end);
                        window->resize_flags = resize_flags::none;
                        set_window_state_flag(window->state_flags, window_state_flags::active_resizing, false);
                        set_window_state_flag(window->state_flags, window_state_flags::accepts_surface_update, true);
                    }
                    break;
                case WM_MOVE:
                    update_window_monitor_if_needed(window);
                    acul::events::dispatch_event_group<pos_event>(
                        events.move, event_id::move, window->owner,
                        acul::ipoint32(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)));
                    break;
                case WM_GETMINMAXINFO:
                {
                    if (!window) break;
                    MINMAXINFO *mmi = (MINMAXINFO *)lParam;
                    mmi->ptMinTrackSize.x = window->resize_limit.x;
                    mmi->ptMinTrackSize.y = window->resize_limit.y;
                    return 0;
                }
                case WM_DPICHANGED:
                {
                    ctx.dpi = LOWORD(wParam);
                    const float xscale = LOWORD(wParam) / 96.0f;
                    const float yscale = HIWORD(wParam) / 96.0f;
                    acul::events::dispatch_event_group<dpi_change_event>(events.dpi_changed, window->owner, xscale,
                                                                         yscale);
                    break;
                }
                case WM_DISPLAYCHANGE:
                {
                    poll_monitors(g_env->monitors);
                    update_primary_screen_cache();
                    refresh_all_window_monitors();
                    break;
                }
                case WM_DEVICECHANGE:
                {
                    if (wParam == DBT_DEVNODES_CHANGED)
                    {
                        poll_monitors(g_env->monitors);
                        update_primary_screen_cache();
                        refresh_all_window_monitors();
                    }
                    break;
                }
                case WM_SETCURSOR:
                {
                    if (LOWORD(lParam) == HTCLIENT)
                    {
                        if (window->cursor->valid()) window->cursor->assign(nullptr);
                        else SetCursor(LoadCursor(NULL, IDC_ARROW));
                        return TRUE;
                    }
                    break;
                }
                case WM_INPUT:
                {
                    if (!window->raw_input) break;
                    UINT dw_size;
                    GetRawInputData((HRAWINPUT)lParam, RID_INPUT, NULL, &dw_size, sizeof(RAWINPUTHEADER));
                    if (dw_size > window->raw_input_size)
                    {
                        acul::release(window->raw_input_data);
                        window->raw_input_data = acul::alloc_n<BYTE>(dw_size);
                        window->raw_input_size = dw_size;
                    }
                    if (GetRawInputData((HRAWINPUT)lParam, RID_INPUT, window->raw_input_data, &dw_size,
                                        sizeof(RAWINPUTHEADER)) != dw_size)
                    {
                        AWIN_LOG_ERROR("GetRawInputData does not return correct size");
                        break;
                    }
                    RAWINPUT *raw = (RAWINPUT *)window->raw_input_data;

                    if (raw->header.dwType == RIM_TYPEMOUSE)
                    {
                        acul::ipoint32 delta{raw->data.mouse.lLastX, raw->data.mouse.lLastY};
                        acul::events::dispatch_event_group<pos_event>(events.mouse_move_delta,
                                                                      event_id::mouse_move_delta, window->owner, delta);
                    }
                    return 0;
                }
                case WM_CLOSE:
                    set_window_state_flag(window->state_flags, window_state_flags::ready_to_close, true);
                    return TRUE;
                case WM_DESTROY:
                    PostQuitMessage(0);
                    return 0;
                default:
                    return DefWindowProcW(hwnd, uMsg, wParam, lParam);
            }
            return DefWindowProcW(hwnd, uMsg, wParam, lParam);
        }

        void destroy_platform()
        {
            AWIN_LOG_INFO("destroying platform");
            if (ctx.com_initialized)
            {
                OleUninitialize();
                ctx.com_initialized = false;
            }
            if (ctx.instance)
            {
                if (ctx.win32_class.hIcon) DestroyIcon(ctx.win32_class.hIcon);
                UnregisterClassW(ctx.win32_class.lpszClassName, ctx.instance);
            }
        }

        void init_timer() { QueryPerformanceFrequency((LARGE_INTEGER *)&g_env->timer.frequency); }

        u64 get_time_value()
        {
            u64 value;
            QueryPerformanceCounter((LARGE_INTEGER *)&value);
            return value;
        }

        u64 get_time_frequency() { return g_env->timer.frequency; }

        bool init_platform()
        {
            ctx.platform_flags = g_env->platform_flags;
            if (!SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2))
                AWIN_LOG_WARN("failed to set process dpi awareness context");
            ctx.instance = GetModuleHandleW(nullptr);
            ctx.thread_id = GetCurrentThreadId();
            ctx.win32_class = {sizeof(ctx.win32_class)};
            ctx.win32_class.style = CS_HREDRAW | CS_VREDRAW | CS_OWNDC;
            ctx.win32_class.lpfnWndProc = wnd_proc;
            ctx.win32_class.hInstance = ctx.instance;
            ctx.win32_class.lpszClassName = L"AWINLIB";
            ctx.win32_class.hCursor = LoadCursor(NULL, IDC_ARROW);
            ctx.win32_class.hIcon = LoadIconW(ctx.instance, L"APP_ICON");
            ctx.dpi = 96u;
            if (!ctx.win32_class.hIcon)
            {
                AWIN_LOG_WARN("failed to load window icon");
                ctx.win32_class.hIcon = LoadIcon(NULL, IDI_APPLICATION);
            }
            if (!RegisterClassExW(&ctx.win32_class)) return false;
            HRESULT hr = OleInitialize(nullptr);
            if (FAILED(hr)) return false;
            ctx.com_initialized = true;
            init_mime_registry();
            if (!poll_monitors(g_env->monitors)) AWIN_LOG_WARN("failed to poll monitors during init");
            return true;
        }
    } // namespace platform

    static void register_drop_target(HWND hwnd);

    window::window(const acul::string &title, i32 width, i32 height, window_flags flags)
        : _data(acul::alloc<platform::win32_window_data>())
    {
        auto *wd = (platform::win32_window_data *)_data;
        wd->owner = this;
        wd->title = acul::utf8_to_utf16(title);
        wd->dimenstions = {width == -1 ? CW_USEDEFAULT : width, height == -1 ? CW_USEDEFAULT : height};
        wd->flags = flags;
        color_hint next_window_background{};
        const bool has_next_window_background = platform::consume_next_window_hints(next_window_background);

        wd->style = platform::get_window_style(flags);
        wd->ex_style = WS_EX_APPWINDOW;
        wd->hwnd = nullptr;
        wd->cursor = &platform::g_env->default_cursor;
        if (has_next_window_background && next_window_background.enabled)
        {
            wd->has_background_hint = true;
            wd->background_color = RGB(next_window_background.r, next_window_background.g, next_window_background.b);
        }
        const auto window_dimensions =
            platform::client_to_window_dimensions(wd->dimenstions.x, wd->dimenstions.y, wd->style, wd->ex_style, flags);
        wd->hwnd = CreateWindowExW(wd->ex_style, platform::ctx.win32_class.lpszClassName, (LPCWSTR)wd->title.c_str(),
                                   wd->style & ~WS_VISIBLE, CW_USEDEFAULT, CW_USEDEFAULT, window_dimensions.x,
                                   window_dimensions.y, nullptr, nullptr, platform::ctx.instance, (LPVOID)wd);

        if (!wd->hwnd) throw acul::runtime_error("Failed to create window");
        register_drop_target(wd->hwnd);
        if (!(flags & window_flags::hidden))
        {
            if (flags & window_flags::minimized) ShowWindow(wd->hwnd, SW_MINIMIZE);
            else if (flags & window_flags::maximized) ShowWindow(wd->hwnd, SW_MAXIMIZE);
            else ShowWindow(wd->hwnd, SW_SHOWNORMAL);
        }
        AWIN_LOG_INFO("created window descriptor");
    }

    void window::destroy()
    {
        if (!_data) return;
        auto *wd = (platform::win32_window_data *)_data;
        if (wd->raw_input_data)
        {
            acul::release(wd->raw_input_data);
            wd->raw_input_data = nullptr;
            wd->raw_input_size = 0;
        }

        if (wd->hwnd)
        {
            RemovePropW(wd->hwnd, L"AWIN");
            AWIN_LOG_INFO("destroying window descriptor");
            HWND hwnd = wd->hwnd;
            RevokeDragDrop(hwnd);
            DestroyWindow(hwnd);
            wd->hwnd = nullptr;
        }
        acul::release(wd);
        _data = nullptr;
    }

    void window::show_window()
    {
        if (!hidden()) return;
        auto *wd = (platform::win32_window_data *)_data;
        WINDOWPLACEMENT placement = {sizeof(WINDOWPLACEMENT)};
        GetWindowPlacement(wd->hwnd, &placement);
        placement.showCmd = wd->flags & window_flags::maximized ? SW_SHOWMAXIMIZED : SW_NORMAL;
        SetWindowPlacement(wd->hwnd, &placement);
        wd->flags &= ~window_flags::hidden;
    }

    void window::hide_window()
    {
        if (hidden()) return;
        auto *wd = (platform::win32_window_data *)_data;
        ShowWindow(wd->hwnd, SW_HIDE);
        wd->flags |= window_flags::hidden;
    }

    acul::string window::title() const
    {
        auto *wd = (platform::win32_window_data *)_data;
        return acul::utf16_to_utf8(wd->title);
    }

    void window::title(const acul::string &title)
    {
        auto *wd = (platform::win32_window_data *)_data;
        wd->title = acul::utf8_to_utf16(title);
        SetWindowTextW(wd->hwnd, (LPCWSTR)wd->title.c_str());
    }

    void window::enable_fullscreen()
    {
        auto *wd = (platform::win32_window_data *)_data;
        wd->flags |= window_flags::fullscreen;
        SetWindowLongPtr(wd->hwnd, GWL_STYLE, WS_VISIBLE | WS_POPUP);
        SetWindowPos(wd->hwnd, HWND_NOTOPMOST, 0, 0, platform::ctx.screen.x, platform::ctx.screen.y, SWP_SHOWWINDOW);
    }

    void window::disable_fullscreen()
    {
        auto *wd = (platform::win32_window_data *)_data;
        wd->flags &= ~window_flags::fullscreen;
        SetWindowLongPtr(wd->hwnd, GWL_STYLE, wd->style);
        SetWindowPos(wd->hwnd, HWND_NOTOPMOST, 0, 0, wd->dimenstions.x, wd->dimenstions.y, SWP_SHOWWINDOW);
    }

    acul::ipoint32 window::cursor_position() const
    {
        POINT pos;
        if (GetCursorPos(&pos))
        {
            auto *wd = (platform::win32_window_data *)_data;
            ScreenToClient(wd->hwnd, &pos);
            return {pos.x, pos.y};
        }
        return {};
    }

    void window::cursor_position(acul::ipoint32 position)
    {
        auto *wd = (platform::win32_window_data *)_data;
        POINT pos = {position.x, position.y};
        ClientToScreen(wd->hwnd, &pos);
        SetCursorPos(pos.x, pos.y);
    }

    void window::show_cursor()
    {
        auto *wd = (platform::win32_window_data *)_data;
        if (!(wd->state_flags & window_state_flags::cursor_hidden)) return;
        cursor_position(wd->saved_cursor_pos);
        ReleaseCapture();
        ShowCursor(TRUE);
        set_window_state_flag(wd->state_flags, window_state_flags::cursor_hidden, false);
    }

    void window::hide_cursor()
    {
        auto *wd = (platform::win32_window_data *)_data;
        if (wd->state_flags & window_state_flags::cursor_hidden) return;
        wd->saved_cursor_pos = cursor_position();
        SetCapture(wd->hwnd);
        ShowCursor(FALSE);
        ClipCursor(NULL);
        set_window_state_flag(wd->state_flags, window_state_flags::cursor_hidden, true);
    }

    acul::ipoint32 window::position() const
    {
        RECT rect;
        auto *wd = (platform::win32_window_data *)_data;
        if (GetWindowRect(wd->hwnd, &rect)) return {rect.left, rect.top};
        else return {0, 0};
    }

    void window::position(acul::ipoint32 position)
    {
        WINDOWPLACEMENT wp = {sizeof(WINDOWPLACEMENT)};
        auto *wd = (platform::win32_window_data *)_data;
        GetWindowPlacement(wd->hwnd, &wp);

        RECT rect{};
        acul::ipoint32 dimensions{};
        if (GetWindowRect(wd->hwnd, &rect)) dimensions = {rect.right - rect.left, rect.bottom - rect.top};
        else dimensions = wd->dimenstions;
        wp.rcNormalPosition.left = position.x;
        wp.rcNormalPosition.top = position.y;
        wp.rcNormalPosition.right = position.x + dimensions.x;
        wp.rcNormalPosition.bottom = position.y + dimensions.y;
        SetWindowPlacement(wd->hwnd, &wp);
    }

    void window::center_window()
    {
        RECT work_area = {};
        SystemParametersInfo(SPI_GETWORKAREA, 0, &work_area, 0);

        RECT window_rect;
        auto *wd = (platform::win32_window_data *)_data;
        GetWindowRect(wd->hwnd, &window_rect);
        acul::ipoint dimenstions{window_rect.right - window_rect.left, window_rect.bottom - window_rect.top};
        acul::ipoint screen{work_area.right - work_area.left, work_area.bottom - work_area.top};
        acul::ipoint center{work_area.left + (screen.x - dimenstions.x) / 2,
                            work_area.top + (screen.y - dimenstions.y) / 2};

        if (center.y < work_area.top) center.y = work_area.top;
        SetWindowPos(wd->hwnd, NULL, center.x, center.y, dimenstions.x, dimenstions.y, SWP_NOZORDER | SWP_NOACTIVATE);
    }

    void window::update_resize_limit() {}; // No need

    void window::minimize()
    {
        auto *wd = (platform::win32_window_data *)_data;
        ShowWindow(wd->hwnd, SW_MINIMIZE);
    }

    void window::maximize()
    {
        auto *wd = (platform::win32_window_data *)_data;
        ShowWindow(wd->hwnd, maximized() ? SW_RESTORE : SW_MAXIMIZE);
    }

    void set_timeout(f64 timeout) { platform::g_env->timeout = timeout; }

    void wait_events()
    {
        WaitMessage();
        poll_events();
    }

    void poll_events()
    {
        MSG msg = {};

        while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE))
        {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }

    void wait_events_timeout()
    {
        if (platform::g_env->timeout > AWIN_TIMEOUT_INF)
        {
            MsgWaitForMultipleObjects(0, NULL, FALSE, platform::g_env->timeout * 1e3, QS_ALLINPUT);
            platform::g_env->timeout = AWIN_TIMEOUT_INF;
        }
        else WaitMessage();
        poll_events();
    }

    void push_empty_event() { PostThreadMessageW(platform::ctx.thread_id, WM_NULL, 0, 0); }

    f32 get_dpi(const window &) { return static_cast<f32>(platform::ctx.dpi) / 96.0f; }

    acul::ipoint32 get_window_size(const window &window)
    {
        RECT area;
        GetClientRect(native_access::get_hwnd(window), &area);
        return {area.right, area.bottom};
    }

    acul::ipoint32 get_window_size_origin(const window &window)
    {
        auto *wd = reinterpret_cast<platform::win32_window_data *>(get_window_data(window));
        if (platform::is_borderless_resizable(wd))
        {
            RECT rect{};
            if (GetWindowRect(wd->hwnd, &rect)) return {rect.right - rect.left, rect.bottom - rect.top};
        }
        return get_window_size(window);
    }

    namespace
    {
        bool bind_format(mime_type type, UINT id)
        {
            if (!id) return false;
            auto &ctx = platform::g_env->transfer;
            auto existing = ctx.native_types.find(id);
            if (existing != ctx.native_types.end()) return existing->second == type;
            auto it = ctx.formats.find(mime_id(type));
            if (it == ctx.formats.end()) ctx.formats[mime_id(type)] = {type, id, {}};
            else
            {
                if (it->second.type != type) return false;
                it->second.aliases.push_back(id);
            }
            ctx.native_types[id] = type;
            return true;
        }

        const platform::transfer::context::format *find_format(mime_type type)
        {
            const auto &formats = platform::g_env->transfer.formats;
            auto it = formats.find(mime_id(type));
            return it != formats.end() && it->second.type == type ? &it->second : nullptr;
        }

        UINT native_format(mime_type type)
        {
            const auto *format = find_format(type);
            return format ? format->native : 0;
        }

        mime_type resolve_format(UINT id)
        {
            const auto &native_types = platform::g_env->transfer.native_types;
            auto it = native_types.find(id);
            return it != native_types.end() ? it->second : mime_types::binary;
        }

        struct clipboard_lock
        {
            bool opened = false;
            explicit clipboard_lock(const window &w)
            {
                for (int i = 0; i < 5 && !opened; ++i)
                {
                    if (i) Sleep(1);
                    opened = OpenClipboard(native_access::get_hwnd(w));
                }
            }
            ~clipboard_lock()
            {
                if (opened) CloseClipboard();
            }
        };

        bool decode(HGLOBAL h, mime_type type, acul::string &out)
        {
            if (!h) return false;
            out.clear();
            if (type == mime_types::files)
            {
                const auto count = DragQueryFileW((HDROP)h, UINT_MAX, nullptr, 0);
                for (UINT i = 0; i < count; ++i)
                {
                    auto n = DragQueryFileW((HDROP)h, i, nullptr, 0);
                    if (!n || n == UINT_MAX) return false;
                    acul::vector<wchar_t> path(n + 1);
                    if (DragQueryFileW((HDROP)h, i, path.data(), n + 1) != n) return false;
                    out += acul::utf16_to_utf8(reinterpret_cast<const char16_t *>(path.data()));
                    out.push_back(0);
                }
                return count != 0;
            }
            auto n = GlobalSize(h);
            auto *ptr = static_cast<const char *>(GlobalLock(h));
            if (!ptr) return false;
            struct unlock
            {
                HGLOBAL h;
                ~unlock() { GlobalUnlock(h); }
            } guard{h};
            if (type == mime_types::plain_text)
            {
                auto *w = reinterpret_cast<const wchar_t *>(ptr);
                if (!wmemchr(w, 0, n / sizeof(wchar_t))) return false;
                out = acul::utf16_to_utf8(reinterpret_cast<const char16_t *>(w));
            }
            else out = acul::string(ptr, n);
            return true;
        }

        HGLOBAL encode(data_payload item)
        {
            const auto type = item.type;
            const auto bytes = item.bytes;
            const bool wide = type == mime_types::plain_text || type == mime_types::files;
            if (bytes.empty() || bytes.size() > INT_MAX) return nullptr;
            int n =
                wide ? MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, bytes.data(), int(bytes.size()), nullptr, 0)
                     : 0;
            if (wide && !n) return nullptr;
            if (type == mime_types::files && bytes.back() != 0) return nullptr;
            size_t offset = type == mime_types::files ? sizeof(DROPFILES) : 0;
            size_t size = wide ? offset + (size_t(n) + 1) * sizeof(wchar_t) : bytes.size();
            auto h = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, size);
            auto *p = static_cast<char *>(GlobalLock(h));
            if (!p)
            {
                GlobalFree(h);
                return nullptr;
            }
            if (type == mime_types::files)
            {
                auto *header = reinterpret_cast<DROPFILES *>(p);
                header->pFiles = offset;
                header->fWide = TRUE;
            }
            if (wide)
                MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, bytes.data(), int(bytes.size()),
                                    reinterpret_cast<wchar_t *>(p + offset), n);
            else memcpy(p, bytes.data(), size);
            GlobalUnlock(h);
            return h;
        }
    } // namespace

    bool register_mime_type(mime_type type, const char *name)
    {
        if (!name || !*name || !mime_id(type)) return false;
        return bind_format(type, RegisterClipboardFormatA(name));
    }

    void init_mime_registry()
    {
        if (native_format(mime_types::plain_text)) return;
        bind_format(mime_types::plain_text, CF_UNICODETEXT);
        bind_format(mime_types::files, CF_HDROP);
        bind_format(mime_types::dib, CF_DIB);
        register_mime_type(mime_types::binary, "application/octet-stream");
        register_mime_type(mime_types::png, "PNG");
        register_mime_type(mime_types::png, "image/png");
        register_mime_type(mime_types::jpeg, "image/jpeg");
        register_mime_type(mime_types::html, "HTML Format");
        register_mime_type(mime_types::uri_list, "text/uri-list");
        register_mime_type(mime_types::webp, "image/webp");
        register_mime_type(mime_types::svg, "image/svg+xml");
        register_mime_type(mime_types::tiff, "image/tiff");
        register_mime_type(mime_types::json, "application/json");
        register_mime_type(mime_types::bmp, "image/bmp");
    }

    acul::vector<mime_type> clipboard_offer(const window &w)
    {
        acul::vector<mime_type> result;
        clipboard_lock lock(w);
        if (lock.opened)
        {
            acul::hashset<mime_type> seen;
            for (UINT id = 0; (id = EnumClipboardFormats(id));)
            {
                auto type = resolve_format(id);
                if (seen.insert(type).second) result.push_back(type);
            }
        }
        return result;
    }

    bool read_clipboard(const window &w, mime_type type, acul::string &out)
    {
        clipboard_lock lock(w);
        if (!lock.opened) return false;
        if (const auto *format = find_format(type))
        {
            auto read = [&](UINT id) {
                return IsClipboardFormatAvailable(id) && decode(GetClipboardData(id), type, out);
            };
            if (read(format->native)) return true;
            for (auto id : format->aliases)
                if (read(id)) return true;
        }
        if (type == mime_types::binary)
            for (UINT id = 0; (id = EnumClipboardFormats(id));)
                if (id >= 0xc000 && resolve_format(id) == mime_types::binary && decode(GetClipboardData(id), type, out))
                    return true;
        return false;
    }

    bool write_clipboard(const window &w, acul::span<const data_payload> items)
    {
        struct buffers
        {
            acul::vector<HGLOBAL> handles;
            ~buffers()
            {
                for (auto h : handles)
                    if (h) GlobalFree(h);
            }
        } pending;
        for (auto item : items)
        {
            if (!native_format(item.type)) return false;
            pending.handles.push_back(encode(item));
            if (!pending.handles.back()) return false;
        }
        clipboard_lock lock(w);
        if (!lock.opened || !EmptyClipboard()) return false;
        for (size_t i = 0; i < items.size(); ++i)
        {
            if (!SetClipboardData(native_format(items[i].type), pending.handles[i])) return false;
            pending.handles[i] = nullptr;
        }
        return true;
    }

    acul::string get_clipboard_string(const window &w)
    {
        acul::string out;
        read_clipboard(w, mime_types::plain_text, out);
        return out;
    }

    void set_clipboard_string(const window &w, const acul::string &text)
    {
        data_payload item{mime_types::plain_text, {text.data(), text.size()}};
        write_clipboard(w, {&item, 1});
    }

    namespace
    {
        class drop_target final : public IDropTarget
        {
            ULONG refs = 1;
            HWND hwnd;
            acul::vector<mime_type> types;
            acul::hashmap<mime_type, CLIPFORMAT> ids;

            HRESULT route(drag_phase phase, POINTL pos, DWORD *effect, IDataObject *source = nullptr)
            {
                POINT pt{pos.x, pos.y};
                ScreenToClient(hwnd, &pt);
                const bool copy = (*effect & DROPEFFECT_COPY) != 0;
                *effect = DROPEFFECT_NONE;
                auto *wd = static_cast<window_data *>(GetPropW(hwnd, L"AWIN"));
                if (!copy || !wd) return S_OK;
                const acul::span<const mime_type> offer{types.data(), types.size()};
                auto type = platform::input_drop(wd->owner, phase, {pt.x, pt.y}, offer);
                if (!type) return S_OK;
                auto it = ids.find(type);
                if (it == ids.end()) return S_OK;
                if (source)
                {
                    FORMATETC fmt{it->second, nullptr, DVASPECT_CONTENT, -1, TYMED_HGLOBAL};
                    STGMEDIUM medium{};
                    if (FAILED(source->GetData(&fmt, &medium))) return S_OK;
                    acul::string bytes;
                    bool ok = medium.tymed == TYMED_HGLOBAL && decode(medium.hGlobal, type, bytes);
                    ReleaseStgMedium(&medium);
                    if (!ok || platform::input_drop(wd->owner, drag_phase::drop, {pt.x, pt.y}, offer,
                                                    {type, {bytes.data(), bytes.size()}}) != type)
                        return S_OK;
                    if (GetForegroundWindow() != hwnd) SetForegroundWindow(hwnd);
                }
                *effect = DROPEFFECT_COPY;
                return S_OK;
            }

        public:
            explicit drop_target(HWND h) : hwnd(h) {}
            HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id, void **out) override
            {
                if (!out) return E_POINTER;
                *out = nullptr;
                if (id != IID_IUnknown && id != IID_IDropTarget) return E_NOINTERFACE;
                *out = static_cast<IDropTarget *>(this);
                AddRef();
                return S_OK;
            }
            ULONG STDMETHODCALLTYPE AddRef() override { return ++refs; }
            ULONG STDMETHODCALLTYPE Release() override
            {
                auto n = --refs;
                if (!n) delete this;
                return n;
            }
            HRESULT STDMETHODCALLTYPE DragEnter(IDataObject *data, DWORD, POINTL pos, DWORD *effect) override
            {
                types.clear();
                ids.clear();
                IEnumFORMATETC *list = nullptr;
                if (SUCCEEDED(data->EnumFormatEtc(DATADIR_GET, &list)))
                {
                    FORMATETC f{};
                    while (list->Next(1, &f, nullptr) == S_OK)
                    {
                        CoTaskMemFree(f.ptd);
                        if (!(f.tymed & TYMED_HGLOBAL) || f.dwAspect != DVASPECT_CONTENT || f.lindex != -1) continue;
                        auto type = resolve_format(f.cfFormat);
                        if (ids.count(type)) continue;
                        types.push_back(type);
                        ids[type] = f.cfFormat;
                    }
                    list->Release();
                }
                return route(drag_phase::enter, pos, effect);
            }
            HRESULT STDMETHODCALLTYPE DragOver(DWORD, POINTL pos, DWORD *effect) override
            {
                return route(drag_phase::over, pos, effect);
            }
            HRESULT STDMETHODCALLTYPE DragLeave() override
            {
                if (auto *wd = static_cast<window_data *>(GetPropW(hwnd, L"AWIN")))
                    platform::input_drop(wd->owner, drag_phase::leave, {}, {});
                types.clear();
                ids.clear();
                return S_OK;
            }
            HRESULT STDMETHODCALLTYPE Drop(IDataObject *data, DWORD, POINTL pos, DWORD *effect) override
            {
                auto hr = route(drag_phase::over, pos, effect, data);
                DragLeave();
                return hr;
            }
        };
    } // namespace

    static void register_drop_target(HWND hwnd)
    {
        auto *target = new drop_target(hwnd);
        auto hr = RegisterDragDrop(hwnd, target);
        target->Release();
        if (FAILED(hr)) AWIN_LOG_WARN("failed to register drop target: 0x%lx", static_cast<unsigned long>(hr));
    }

    cursor cursor::create(cursor::type type)
    {
        cursor::platform *pd;
        switch (type)
        {
            case cursor::type::arrow:
                pd = acul::alloc<cursor::platform>(LoadCursor(NULL, IDC_ARROW));
                break;
            case cursor::type::ibeam:
                pd = acul::alloc<cursor::platform>(LoadCursor(NULL, IDC_IBEAM));
                break;
            case cursor::type::crosshair:
                pd = acul::alloc<cursor::platform>(LoadCursor(NULL, IDC_CROSS));
                break;
            case cursor::type::hand:
                pd = acul::alloc<cursor::platform>(LoadCursor(NULL, IDC_HAND));
                break;
            case cursor::type::resize_ew:
                pd = acul::alloc<cursor::platform>(LoadCursor(NULL, IDC_SIZEWE));
                break;
            case cursor::type::resize_ns:
                pd = acul::alloc<cursor::platform>(LoadCursor(NULL, IDC_SIZENS));
                break;
            case cursor::type::resize_nesw:
                pd = acul::alloc<cursor::platform>(LoadCursor(NULL, IDC_SIZENESW));
                break;
            case cursor::type::resize_nwse:
                pd = acul::alloc<cursor::platform>(LoadCursor(NULL, IDC_SIZENWSE));
                break;
            case cursor::type::resize_all:
                pd = acul::alloc<cursor::platform>(LoadCursor(NULL, IDC_SIZEALL));
                break;
            case cursor::type::not_allowed:
                pd = acul::alloc<cursor::platform>(LoadCursor(NULL, IDC_NO));
                break;
            default:
                pd = NULL;
                break;
        }
        return cursor(pd);
    }

    void cursor::assign(window *window) { SetCursor(_pd->cursor); }

    HWND native_access::get_hwnd(const window &window)
    {
        auto *wd = (platform::win32_window_data *)get_window_data(window);
        return wd->hwnd;
    }

    window_flags get_window_flags(const window &window)
    {
        auto *wd = (platform::win32_window_data *)get_window_data(window);
        return wd->flags;
    }
} // namespace awin
