#include <X11/X.h>
#include <X11/Xlib.h>
#include <X11/Xmd.h>
#include <X11/cursorfont.h>
#include <awin/awin.hpp>
#include <awin/native_access.hpp>
#include "../env.hpp"
#include "platform.hpp"
#include "window.hpp"

// MWM_HINTS constants
#define MWM_HINTS_FUNCTIONS   (1L << 0)
#define MWM_HINTS_DECORATIONS (1L << 1)
#define MWM_FUNC_ALL          (1L << 0)
#define MWM_FUNC_RESIZE       (1L << 1)
#define MWM_FUNC_MOVE         (1L << 2)
#define MWM_FUNC_MINIMIZE     (1L << 3)
#define MWM_FUNC_MAXIMIZE     (1L << 4)
#define MWM_FUNC_CLOSE        (1L << 5)
#define MWM_DECOR_ALL         0xFFFFFFFF

#define _NET_WM_STATE_REMOVE 0
#define _NET_WM_STATE_ADD    1

namespace awin
{
    namespace platform::x11
    {
        static void update_normal_hints(x11_window_data *window_data, acul::ipoint32 dim,
                                        bool ignore_resize_limit = false);

        void input_context_destroy_callback(XIC ic, XPointer clientData, XPointer callData)
        {
            x11_window_data *window = (x11_window_data *)clientData;
            window->ic = NULL;
        }

        void create_input_context(x11_window_data *window_data)
        {
            XIMCallback callback;
            auto &xlib = g_ctx->xlib;
            callback.callback = (XIMProc)input_context_destroy_callback;
            callback.client_data = (XPointer)&window_data;

            window_data->ic = xlib.XCreateIC(g_ctx->im, XNInputStyle, XIMPreeditNothing | XIMStatusNothing,
                                             XNClientWindow, window_data->window, XNFocusWindow, window_data->window,
                                             XNDestroyCallback, &callback, NULL);

            if (window_data->ic)
            {
                XWindowAttributes attribs;
                xlib.XGetWindowAttributes(g_ctx->display, window_data->window, &attribs);

                unsigned long filter = 0;
                if (xlib.XGetICValues(window_data->ic, XNFilterEvents, &filter, NULL) == NULL)
                    xlib.XSelectInput(g_ctx->display, window_data->window, attribs.your_event_mask | filter);
            }
        }

        static void finish_active_resize()
        {
            auto *window = g_ctx->active_resize_window;
            if (!window) return;
            if (!window->resize_tracker.active)
            {
                window->resize_tracker.candidate = false;
                g_ctx->active_resize_window = nullptr;
                return;
            }

            window->resize_tracker.active = false;
            window->resize_tracker.candidate = false;
            set_window_state_flag(window->state_flags, window_state_flags::active_resizing, false);
            set_window_state_flag(window->state_flags, window_state_flags::accepts_surface_update, true);
            acul::events::dispatch_event_group<resize_event>(g_env->events.resize, window->owner,
                                                             window->resize_tracker.last_dimensions,
                                                             resize_flags::repeat | resize_flags::repeat_end);
            g_ctx->active_resize_window = nullptr;
        }

        static void untrack_active_resize_window(x11_window_data *window)
        {
            if (g_ctx->active_resize_window == window) g_ctx->active_resize_window = nullptr;
        }

        static bool has_active_resize_tracker()
        {
            return g_ctx->active_resize_window && (g_ctx->active_resize_window->resize_tracker.active ||
                                                   g_ctx->active_resize_window->resize_tracker.candidate);
        }

        static void refresh_window_monitors_in_tree(::Window parent_window)
        {
            XID root, parent;
            XID *children = nullptr;
            unsigned int nchildren = 0;
            auto &xlib = g_ctx->xlib;

            if (!xlib.XQueryTree(g_ctx->display, parent_window, &root, &parent, &children, &nchildren)) return;
            for (unsigned int i = 0; i < nchildren; ++i)
            {
                x11_window_data *window = nullptr;
                if (xlib.XFindContext(g_ctx->display, children[i], g_ctx->xcontext, (XPointer *)&window) == 0 && window)
                {
                    window->active_monitor = nullptr;
                    if (!(window->flags & (window_flags::maximized | window_flags::fullscreen)))
                        update_window_monitor_by_overlap(window);
                }
                refresh_window_monitors_in_tree(children[i]);
            }
            if (children) xlib.XFree(children);
        }

        static void refresh_all_window_monitors() { refresh_window_monitors_in_tree(g_ctx->root); }

        static void dispatch_tracked_resize(x11_window_data *window, acul::ipoint32 dimensions)
        {
            if (g_ctx->active_resize_window && g_ctx->active_resize_window != window) finish_active_resize();

            resize_flags flags = resize_flags::none;
            if (!window->resize_tracker.active && !window->resize_tracker.candidate)
            {
                window->resize_tracker.candidate = true;
                window->resize_tracker.last_time = get_time();
                window->resize_tracker.last_dimensions = dimensions;
                window->dimenstions = dimensions;
                g_ctx->active_resize_window = window;
                if (!(window->flags & (window_flags::maximized | window_flags::fullscreen)))
                    update_window_monitor_by_overlap(window);
                acul::events::dispatch_event_group<resize_event>(g_env->events.resize, window->owner, dimensions,
                                                                 flags);
                return;
            }

            flags = resize_flags::repeat;
            if (window->resize_tracker.candidate)
            {
                window->resize_tracker.active = true;
                window->resize_tracker.candidate = false;
                set_window_state_flag(window->state_flags, window_state_flags::active_resizing, true);
                set_window_state_flag(window->state_flags, window_state_flags::accepts_surface_update, false);
                flags |= resize_flags::repeat_begin;
                g_ctx->active_resize_window = window;
            }

            window->resize_tracker.last_time = get_time();
            window->resize_tracker.last_dimensions = dimensions;
            window->dimenstions = dimensions;
            if (!(window->flags & (window_flags::maximized | window_flags::fullscreen)))
                update_window_monitor_by_overlap(window);
            acul::events::dispatch_event_group<resize_event>(g_env->events.resize, window->owner, dimensions, flags);
        }

        static void tick_resize_trackers()
        {
            auto *window = g_ctx->active_resize_window;
            if (!window || (!window->resize_tracker.active && !window->resize_tracker.candidate)) return;
            if (get_time() - window->resize_tracker.last_time < AWIN_RESIZE_END_TIMEOUT) return;
            if (window->resize_tracker.candidate)
            {
                window->resize_tracker.candidate = false;
                g_ctx->active_resize_window = nullptr;
                return;
            }
            finish_active_resize();
        }

        // Returns whether the event is a selection event
        static Bool is_selection_event(Display *display, XEvent *event, XPointer pointer)
        {
            if (event->xany.window != g_ctx->helper_window) return False;
            return event->type == SelectionRequest || event->type == SelectionNotify || event->type == SelectionClear;
        }

        // Set the specified property to the selection converted to the requested target
        static Atom atom(const char *name) { return g_ctx->xlib.XInternAtom(g_ctx->display, name, False); }
        static bool handle_xdnd(const XClientMessageEvent &msg, window_data *wd)
        {
            auto &xdnd = g_ctx->xdnd;
            auto &xdnd_types = g_ctx->xdnd_types;
            auto &source_window = g_ctx->source_window;
            auto &x = g_ctx->xlib;
            auto kind = msg.message_type;
            if (msg.format != 32) return false;
            if (kind == atom("XdndEnter"))
            {
                xdnd.leave();
                source_window = msg.data.l[0];
                xdnd.owner = wd->owner;
                xdnd_types.clear();
                if (msg.data.l[1] & 1)
                {
                    Atom *list = nullptr;
                    auto count =
                        get_window_property(source_window, atom("XdndTypeList"), XA_ATOM, (unsigned char **)&list);
                    if (list)
                    {
                        xdnd_types.assign(list, list + count);
                        x.XFree(list);
                    }
                }
                else
                    for (int i = 2; i < 5; ++i)
                        if (msg.data.l[i]) xdnd_types.push_back(msg.data.l[i]);
                for (auto id : xdnd_types)
                {
                    char *name = x.XGetAtomName(g_ctx->display, id);
                    xdnd.types.push_back(name ? transfer::resolve(name) : mime_types::binary);
                    if (name) x.XFree(name);
                }
                for (size_t i = xdnd.types.size(); i > 0; --i)
                    if (xdnd.types[i - 1] == mime_types::uri_list)
                    {
                        xdnd.types.push_back(mime_types::files);
                        auto id = xdnd_types[i - 1];
                        xdnd_types.push_back(id);
                    }
                xdnd.send(drag_phase::enter);
                return true;
            }
            if (!source_window || source_window != Window(msg.data.l[0]) || wd->owner != xdnd.owner) return false;
            if (kind == atom("XdndLeave"))
            {
                xdnd.leave();
                source_window = None;
                return true;
            }
            bool drop = kind == atom("XdndDrop");
            if (!drop && kind != atom("XdndPosition")) return false;
            bool accepted = false;
            if (!drop)
            {
                Window child;
                int px = 0, py = 0;
                x.XTranslateCoordinates(g_ctx->display, g_ctx->root, msg.window, short(msg.data.l[2] >> 16),
                                        short(msg.data.l[2]), &px, &py, &child);
                xdnd.pos = {px, py};
                xdnd.selected = Atom(msg.data.l[4]) == atom("XdndActionCopy") ? xdnd.send(drag_phase::over) : 0;
                accepted = xdnd.selected != 0;
            }
            else if (xdnd.selected)
            {
                acul::string bytes;
                const auto type = xdnd_types[xdnd.indices[xdnd.selected]];
                bytes = read_selection(atom("XdndSelection"), type);
                accepted = !bytes.empty() && (xdnd.selected != mime_types::files || transfer::decode_paths(bytes)) &&
                           xdnd.send(drag_phase::drop, {xdnd.selected, {bytes.data(), bytes.size()}}) == xdnd.selected;
            }
            XEvent reply{};
            reply.xclient.type = ClientMessage;
            reply.xclient.window = source_window;
            reply.xclient.message_type = atom(drop ? "XdndFinished" : "XdndStatus");
            reply.xclient.format = 32;
            reply.xclient.data.l[0] = msg.window;
            reply.xclient.data.l[1] = (drop ? 0 : 2) | (accepted ? 1 : 0);
            reply.xclient.data.l[drop ? 2 : 4] = accepted ? atom("XdndActionCopy") : None;
            x.XSendEvent(g_ctx->display, source_window, False, NoEventMask, &reply);
            if (drop && accepted && g_ctx->wm.NET_ACTIVE_WINDOW)
            {
                XEvent activate{};
                activate.xclient.type = ClientMessage;
                activate.xclient.window = msg.window;
                activate.xclient.message_type = g_ctx->wm.NET_ACTIVE_WINDOW;
                activate.xclient.format = 32;
                activate.xclient.data.l[0] = 1; // Application request.
                activate.xclient.data.l[1] = msg.data.l[2]; // XdndDrop timestamp.
                x.XSendEvent(g_ctx->display, g_ctx->root, False, SubstructureRedirectMask | SubstructureNotifyMask,
                             &activate);
            }
            x.XFlush(g_ctx->display);
            if (drop)
            {
                xdnd.leave();
                source_window = None;
            }
            return true;
        }

        static Atom write_target_to_property(const XSelectionRequestEvent *request)
        {
            auto &xlib = g_ctx->xlib;
            char *selection_string = NULL;
            const Atom formats[] = {g_ctx->select_atoms.UTF8_STRING, XA_STRING};
            const int format_count = sizeof(formats) / sizeof(formats[0]);

            if (request->selection == g_ctx->select_atoms.PRIMARY)
                selection_string = (char *)g_ctx->primary_selection_string.c_str();
            else selection_string = (char *)platform::g_env->clipboard_data.c_str();

            if (request->property == None)
            {
                // The requester is a legacy client (ICCCM section 2.2)
                // We don't support legacy clients, so fail here
                return None;
            }

            if (request->selection == g_ctx->select_atoms.CLIPBOARD)
            {
                acul::vector<Atom> supported{g_ctx->select_atoms.TARGETS};
                for (auto &item : g_env->transfer.published)
                {
                    auto id = atom(transfer::name(item.type));
                    supported.push_back(id);
                    if (item.type == mime_types::plain_text) supported.push_back(g_ctx->select_atoms.UTF8_STRING);
                    if (request->target == id ||
                        (item.type == mime_types::plain_text && request->target == g_ctx->select_atoms.UTF8_STRING))
                    {
                        xlib.XChangeProperty(g_ctx->display, request->requestor, request->property, request->target, 8,
                                             PropModeReplace, (const unsigned char *)item.bytes.data(),
                                             item.bytes.size());
                        return request->property;
                    }
                }
                if (request->target != g_ctx->select_atoms.TARGETS) return None;
                xlib.XChangeProperty(g_ctx->display, request->requestor, request->property, XA_ATOM, 32,
                                     PropModeReplace, (unsigned char *)supported.data(), supported.size());
                return request->property;
            }
            if (request->target == g_ctx->select_atoms.TARGETS)
            {
                // The list of supported targets was requested

                const Atom targets[] = {g_ctx->select_atoms.TARGETS, g_ctx->select_atoms.MULTIPLE,
                                        g_ctx->select_atoms.UTF8_STRING, XA_STRING};

                xlib.XChangeProperty(g_ctx->display, request->requestor, request->property, XA_ATOM, 32,
                                     PropModeReplace, (unsigned char *)targets, sizeof(targets) / sizeof(targets[0]));

                return request->property;
            }

            if (request->target == g_ctx->select_atoms.MULTIPLE)
            {
                // Multiple conversions were requested
                Atom *targets;
                const unsigned long count = get_window_property(
                    request->requestor, request->property, g_ctx->select_atoms.ATOM_PAIR, (unsigned char **)&targets);

                for (unsigned long i = 0; i < count; i += 2)
                {
                    int j;
                    for (j = 0; j < format_count; j++)
                        if (targets[i] == formats[j]) break;

                    if (j < format_count)
                        xlib.XChangeProperty(g_ctx->display, request->requestor, targets[i + 1], targets[i], 8,
                                             PropModeReplace, (unsigned char *)selection_string,
                                             acul::null_terminated_length(selection_string));
                    else targets[i + 1] = None;
                }

                xlib.XChangeProperty(g_ctx->display, request->requestor, request->property,
                                     g_ctx->select_atoms.ATOM_PAIR, 32, PropModeReplace, (unsigned char *)targets,
                                     count);
                xlib.XFree(targets);

                return request->property;
            }

            if (request->target == g_ctx->select_atoms.SAVE_TARGETS)
            {
                // The request is a check whether we support SAVE_TARGETS
                // It should be handled as a no-op side effect target
                xlib.XChangeProperty(g_ctx->display, request->requestor, request->property, g_ctx->select_atoms.NULL_,
                                     32, PropModeReplace, NULL, 0);
                return request->property;
            }

            // Conversion to a data target was requested

            for (int i = 0; i < format_count; i++)
            {
                if (request->target == formats[i])
                {
                    // The requested target is one we support
                    xlib.XChangeProperty(g_ctx->display, request->requestor, request->property, request->target, 8,
                                         PropModeReplace, (unsigned char *)selection_string,
                                         acul::null_terminated_length(selection_string));

                    return request->property;
                }
            }

            // The requested target is not supported
            return None;
        }

        static void handle_selection_request(XEvent *event)
        {
            const XSelectionRequestEvent *request = &event->xselectionrequest;

            XEvent reply = {SelectionNotify};
            reply.xselection.property = write_target_to_property(request);
            reply.xselection.display = request->display;
            reply.xselection.requestor = request->requestor;
            reply.xselection.selection = request->selection;
            reply.xselection.target = request->target;
            reply.xselection.time = request->time;

            g_ctx->xlib.XSendEvent(g_ctx->display, request->requestor, False, 0, &reply);
        }

        void push_selection_to_manager_x11()
        {
            auto &xlib = g_ctx->xlib;
            xlib.XConvertSelection(g_ctx->display, g_ctx->select_atoms.CLIPBOARD_MANAGER,
                                   g_ctx->select_atoms.SAVE_TARGETS, None, g_ctx->helper_window, CurrentTime);

            for (;;)
            {
                XEvent event;

                while (xlib.XCheckIfEvent(g_ctx->display, &event, is_selection_event, NULL))
                {
                    switch (event.type)
                    {
                        case SelectionRequest:
                            handle_selection_request(&event);
                            break;

                        case SelectionNotify:
                        {
                            if (event.xselection.target == g_ctx->select_atoms.SAVE_TARGETS)
                            {
                                // This means one of two things; either the selection
                                // was not owned, which means there is no clipboard
                                // manager, or the transfer to the clipboard manager has
                                // completed
                                // In either case, it means we are done here
                                return;
                            }

                            break;
                        }
                    }
                }

                wait_for_x11_event(NULL);
            }
        }

        // Applies MWM hints: decorations and functions
        static void apply_motif_hints(Display *dpy, XID window, window_flags flags)
        {
            struct MotifWmHints
            {
                unsigned long flags;
                unsigned long functions;
                unsigned long decorations;
                long input_mode;
                unsigned long status;
            } hints = {0};

            hints.flags = MWM_HINTS_FUNCTIONS | MWM_HINTS_DECORATIONS;
            // functions
            hints.functions = MWM_FUNC_MOVE | MWM_FUNC_CLOSE;
            if (flags & window_flags::resizable) hints.functions |= MWM_FUNC_RESIZE;
            if (flags & window_flags::minimize_box) hints.functions |= MWM_FUNC_MINIMIZE;
            if (flags & window_flags::maximize_box) hints.functions |= MWM_FUNC_MAXIMIZE;
            // decorations
            hints.decorations = flags & window_flags::decorated ? MWM_DECOR_ALL : 0;
            g_ctx->xlib.XChangeProperty(dpy, window, g_ctx->wm.MOTIF_WM_HINTS, g_ctx->wm.MOTIF_WM_HINTS, 32,
                                        PropModeReplace, reinterpret_cast<unsigned char *>(&hints),
                                        sizeof(hints) / sizeof(long));
        }

        acul::string get_window_title(window_data *window_data)
        {
            auto *x11_data = (x11_window_data *)window_data;
            auto &xlib = g_ctx->xlib;
            Atom actual_type;
            int actual_format;
            unsigned long nitems, bytes_after;
            unsigned char *prop = nullptr;

            int status = xlib.XGetWindowProperty(g_ctx->display, x11_data->window, g_ctx->wm.NET_WM_NAME, 0, (~0L),
                                                 False, g_ctx->select_atoms.UTF8_STRING, &actual_type, &actual_format,
                                                 &nitems, &bytes_after, &prop);

            if (status == Success && prop && actual_type == g_ctx->select_atoms.UTF8_STRING)
            {
                acul::string result(reinterpret_cast<const char *>(prop), nitems);
                xlib.XFree(prop);
                return result;
            }
            return {};
        }

        void set_window_title(window_data *window_data, const acul::string &title)
        {
            auto *x11_data = (x11_window_data *)window_data;
            auto &xlib = g_ctx->xlib;
            const char *pTitle = title.c_str();
            if (g_ctx->utf8)
                xlib.Xutf8SetWMProperties(g_ctx->display, x11_data->window, pTitle, pTitle, NULL, 0, NULL, NULL, NULL);
            xlib.XChangeProperty(g_ctx->display, x11_data->window, g_ctx->wm.NET_WM_NAME,
                                 g_ctx->select_atoms.UTF8_STRING, 8, PropModeReplace, (unsigned char *)pTitle,
                                 title.length());
            xlib.XChangeProperty(g_ctx->display, x11_data->window, g_ctx->wm.NET_WM_ICON_NAME,
                                 g_ctx->select_atoms.UTF8_STRING, 8, PropModeReplace, (unsigned char *)pTitle,
                                 title.length());
            xlib.XFlush(g_ctx->display);
        }

        void enable_fullscreen(window_data *window_data)
        {
            auto *x11 = (x11_window_data *)window_data;
            if (!g_ctx->wm.NET_WM_STATE || !g_ctx->wm.NET_WM_STATE_FULLSCREEN) return;

            XEvent e = {};
            e.xclient.type = ClientMessage;
            e.xclient.window = x11->window;
            e.xclient.message_type = g_ctx->wm.NET_WM_STATE;
            e.xclient.format = 32;
            e.xclient.data.l[0] = 1;
            e.xclient.data.l[1] = g_ctx->wm.NET_WM_STATE_FULLSCREEN;
            e.xclient.data.l[2] = 0;
            e.xclient.data.l[3] = 1;
            e.xclient.data.l[4] = 0;

            g_ctx->xlib.XSendEvent(g_ctx->display, g_ctx->root, False,
                                   SubstructureNotifyMask | SubstructureRedirectMask, &e);
            g_ctx->xlib.XFlush(g_ctx->display);
        }

        void disable_fullscreen(window_data *window_data)
        {
            auto *x11 = (x11_window_data *)window_data;
            if (!g_ctx->wm.NET_WM_STATE || !g_ctx->wm.NET_WM_STATE_FULLSCREEN) return;

            XEvent e = {};
            e.xclient.type = ClientMessage;
            e.xclient.window = x11->window;
            e.xclient.message_type = g_ctx->wm.NET_WM_STATE;
            e.xclient.format = 32;
            e.xclient.data.l[0] = _NET_WM_STATE_REMOVE;
            e.xclient.data.l[1] = g_ctx->wm.NET_WM_STATE_FULLSCREEN;
            e.xclient.data.l[2] = 0;
            e.xclient.data.l[3] = 1;
            e.xclient.data.l[4] = 0;

            g_ctx->xlib.XSendEvent(g_ctx->display, g_ctx->root, False,
                                   SubstructureNotifyMask | SubstructureRedirectMask, &e);
            g_ctx->xlib.XFlush(g_ctx->display);
        }

        bool bind_wm_to_window(x11_window_data *window, const acul::string &title, i32 width, i32 height,
                               window_flags flags)
        {
            auto &xlib = g_ctx->xlib;
            if (g_ctx->wm.NET_WM_STATE)
            {
                Atom states[3];
                int count = 0;

                if (flags & window_flags::maximized && g_ctx->wm.NET_WM_STATE_MAXIMIZED_VERT &&
                    g_ctx->wm.NET_WM_STATE_MAXIMIZED_HORZ)
                {
                    states[count++] = g_ctx->wm.NET_WM_STATE_MAXIMIZED_VERT;
                    states[count++] = g_ctx->wm.NET_WM_STATE_MAXIMIZED_HORZ;
                }

                if (count)
                    xlib.XChangeProperty(g_ctx->display, window->window, g_ctx->wm.NET_WM_STATE, XA_ATOM, 32,
                                         PropModeReplace, (unsigned char *)states, count);
            }

            // Declare the WM protocols supported by Window System
            {
                Atom protocols[] = {g_ctx->wm.WM_DELETE_WINDOW, g_ctx->wm.NET_WM_PING};
                xlib.XSetWMProtocols(g_ctx->display, window->window, protocols, sizeof(protocols) / sizeof(Atom));
            }

            // Declare our PID
            {
                const long pid = getpid();
                xlib.XChangeProperty(g_ctx->display, window->window, g_ctx->wm.NET_WM_PID, XA_CARDINAL, 32,
                                     PropModeReplace, (unsigned char *)&pid, 1);
            }

            if (g_ctx->wm.NET_WM_WINDOW_TYPE && g_ctx->wm.NET_WM_WINDOW_TYPE_NORMAL)
            {
                Atom type = g_ctx->wm.NET_WM_WINDOW_TYPE_NORMAL;
                xlib.XChangeProperty(g_ctx->display, window->window, g_ctx->wm.NET_WM_WINDOW_TYPE, XA_ATOM, 32,
                                     PropModeReplace, (unsigned char *)&type, 1);
            }

            // Set ICCCM WM_HINTS property
            {
                XWMHints *hints = xlib.XAllocWMHints();
                if (!hints)
                {
                    AWIN_LOG_ERROR("failed to allocate WM hints");
                    return false;
                }

                hints->flags = StateHint;
                hints->initial_state = NormalState;

                xlib.XSetWMHints(g_ctx->display, window->window, hints);
                xlib.XFree(hints);
            }

            // Set ICCCM WM_NORMAL_HINTS property
            {
                XSizeHints *hints = xlib.XAllocSizeHints();
                if (!hints)
                {
                    AWIN_LOG_ERROR("failed to allocate size hints");
                    return false;
                }

                if (!(flags & window_flags::resizable))
                {
                    hints->flags |= (PMinSize | PMaxSize);
                    hints->min_width = hints->max_width = width;
                    hints->min_height = hints->max_height = height;
                }

                hints->flags |= PPosition;
                hints->x = 0;
                hints->y = 0;

                hints->flags |= PWinGravity;
                hints->win_gravity = StaticGravity;

                xlib.XSetWMNormalHints(g_ctx->display, window->window, hints);
                xlib.XFree(hints);
            }

            // Set ICCCM WM_CLASS property
            {
                XClassHint *hint = xlib.XAllocClassHint();

                const char *resource_name = getenv("RESOURCE_NAME");
                if (resource_name && strlen(resource_name)) hint->res_name = (char *)resource_name;
                else if (!title.empty()) hint->res_name = (char *)title.c_str();
                else hint->res_name = (char *)"window-application";

                if (!title.empty()) hint->res_class = (char *)title.c_str();
                else hint->res_class = (char *)"Window-Application";

                xlib.XSetClassHint(g_ctx->display, window->window, hint);
                xlib.XFree(hint);
            }
            return true;
        }

        bool wait_for_x11_event(f64 *timeout)
        {
            struct pollfd fd = {ConnectionNumber(g_ctx->display), POLLIN};
            while (!g_ctx->xlib.XPending(g_ctx->display))
                if (!poll_posix(&fd, 1, timeout)) return false;
            return true;
        }

        // Wait for event data to arrive on any event file descriptor
        // This avoids blocking other threads via the per-display Xlib lock that also
        // covers GLX functions
        //
        static bool wait_for_any_event(f64 *timeout)
        {
            struct pollfd fds[] = {
                {ConnectionNumber(g_ctx->display), POLLIN}, {g_ctx->empty_pipe[0], POLLIN}, {-1, POLLIN}};

            while (!g_ctx->xlib.XPending(g_ctx->display))
            {
                if (!poll_posix(fds, sizeof(fds) / sizeof(fds[0]), timeout)) return false;
                for (size_t i = 1; i < sizeof(fds) / sizeof(fds[0]); i++)
                    if (fds[i].revents & POLLIN) return true;
            }

            return true;
        }

        inline bool wait_for_visibility_notify(x11_window_data *window_data)
        {
            XEvent dummy;
            f64 timeout = 0.1;
            while (!g_ctx->xlib.XCheckTypedWindowEvent(g_ctx->display, window_data->window, VisibilityNotify, &dummy))
                if (!wait_for_x11_event(&timeout)) return false;
            return true;
        }

        void show_window(window_data *window_data)
        {
            auto *x11 = (x11_window_data *)window_data;
            g_ctx->xlib.XMapWindow(g_ctx->display, x11->window);
            wait_for_visibility_notify(x11);

            if (window_data->flags & window_flags::maximized)
            {
                XEvent ev{};
                ev.xclient.type = ClientMessage;
                ev.xclient.window = x11->window;
                ev.xclient.message_type = g_ctx->wm.NET_WM_STATE;
                ev.xclient.format = 32;
                ev.xclient.data.l[0] = _NET_WM_STATE_ADD;
                ev.xclient.data.l[1] = g_ctx->wm.NET_WM_STATE_MAXIMIZED_HORZ;
                ev.xclient.data.l[2] = g_ctx->wm.NET_WM_STATE_MAXIMIZED_VERT;
                ev.xclient.data.l[3] = 1; // source = application
                g_ctx->xlib.XSendEvent(g_ctx->display, g_ctx->root, False,
                                       SubstructureRedirectMask | SubstructureNotifyMask, &ev);
                g_ctx->xlib.XFlush(g_ctx->display);
            }
        }

        void hide_window(window_data *window_data)
        {
            auto *x11 = (x11_window_data *)window_data;
            g_ctx->xlib.XUnmapWindow(g_ctx->display, x11->window);
            g_ctx->xlib.XFlush(g_ctx->display);
        }

        // Drains available data from the empty event pipe
        static void drain_empty_events()
        {
            while (true)
            {
                char dummy[64];
                const ssize_t result = read(g_ctx->empty_pipe[0], dummy, sizeof(dummy));
                if (result == -1 && errno != EINTR) break;
            }
        }

        // Returns whether the window is iconified
        static int get_window_state(x11_window_data *window)
        {
            int result = WithdrawnState;
            struct
            {
                CARD32 state;
                ::Window icon;
            } *state = NULL;

            if (get_window_property(window->window, g_ctx->wm.WM_STATE, g_ctx->wm.WM_STATE, (unsigned char **)&state) >=
                2)
                result = state->state;

            if (state) g_ctx->xlib.XFree(state);

            return result;
        }

        // Sends an EWMH or ICCCM event to the window manager
        static void send_event_to_wm(x11_window_data *window_data, Atom type, long a, long b, long c, long d, long e)
        {
            XEvent event = {ClientMessage};
            event.xclient.window = window_data->window;
            event.xclient.format = 32;
            event.xclient.message_type = type;
            event.xclient.data.l[0] = a;
            event.xclient.data.l[1] = b;
            event.xclient.data.l[2] = c;
            event.xclient.data.l[3] = d;
            event.xclient.data.l[4] = e;
            auto &xlib = g_ctx->xlib;
            xlib.XSendEvent(g_ctx->display, g_ctx->root, False, SubstructureNotifyMask | SubstructureRedirectMask,
                            &event);
        }

        // Grabs the cursor and confines it to the window
        static void capture_cursor(x11_window_data *window_data)
        {
            g_ctx->xlib.XGrabPointer(g_ctx->display, window_data->window, True,
                                     ButtonPressMask | ButtonReleaseMask | PointerMotionMask, GrabModeAsync,
                                     GrabModeAsync, window_data->window, None, CurrentTime);
        }

        // Ungrabs the cursor
        static void release_cursor() { g_ctx->xlib.XUngrabPointer(g_ctx->display, CurrentTime); }

        acul::ipoint32 get_cursor_position(window_data *window_data)
        {
            auto *x11_data = (x11_window_data *)window_data;
            auto &xlib = g_ctx->xlib;
            XID root_return, child_return;
            int root_x, root_y, win_x, win_y;
            unsigned int mask_return;

            if (xlib.XQueryPointer(g_ctx->display, x11_data->window, &root_return, &child_return, &root_x, &root_y,
                                   &win_x, &win_y, &mask_return))
                return {win_x, win_y};
            return {};
        }

        void set_cursor_position(window_data *window_data, acul::ipoint32 position)
        {
            acul::ipoint abs_pos;
            auto &xlib = g_ctx->xlib;
            auto *xd = reinterpret_cast<x11_window_data *>(window_data);
            xlib.XTranslateCoordinates(g_ctx->display, xd->window, g_ctx->root, position.x, position.y, &abs_pos.x,
                                       &abs_pos.y, &g_ctx->helper_window);
            xlib.XWarpPointer(g_ctx->display, g_ctx->root, g_ctx->root, 0, 0, 0, 0, abs_pos.x, abs_pos.y);
            xlib.XFlush(g_ctx->display);
        }

        // From __os_linux_keys.cpp
        void on_key_press(XEvent *, unsigned int, Bool, x11_window_data *);
        void on_key_release(XEvent *, unsigned int, x11_window_data *);
        void on_btn_press(XEvent *, x11_window_data *);
        void on_btn_release(XEvent *, x11_window_data *);

        void on_client_msg(XEvent *event, window_data *window_data)
        {
            auto &xlib = g_ctx->xlib;
            if (event->xclient.message_type == g_ctx->wm.WM_PROTOCOLS)
            {
                const Atom protocol = event->xclient.data.l[0];
                if (protocol == None) return;
                if (protocol == g_ctx->wm.WM_DELETE_WINDOW)
                    set_window_state_flag(window_data->state_flags, window_state_flags::ready_to_close, true);
                else if (protocol == g_ctx->wm.NET_WM_PING)
                {
                    // The window manager is pinging the application to ensure
                    // it's still responding to events
                    XEvent reply = *event;
                    reply.xclient.window = g_ctx->root;
                    xlib.XSendEvent(g_ctx->display, g_ctx->root, False,
                                    SubstructureNotifyMask | SubstructureRedirectMask, &reply);
                }
            }
            // todo: make DnD here
        }

        bool is_window_maximized(x11_window_data *window_data)
        {
            Atom *states;
            bool maximized = false;

            if (!g_ctx->wm.NET_WM_STATE || !g_ctx->wm.NET_WM_STATE_MAXIMIZED_VERT ||
                !g_ctx->wm.NET_WM_STATE_MAXIMIZED_HORZ)
                return maximized;

            const unsigned long count =
                get_window_property(window_data->window, g_ctx->wm.NET_WM_STATE, XA_ATOM, (unsigned char **)&states);

            for (unsigned long i = 0; i < count; i++)
            {
                if (states[i] == g_ctx->wm.NET_WM_STATE_MAXIMIZED_VERT ||
                    states[i] == g_ctx->wm.NET_WM_STATE_MAXIMIZED_HORZ)
                {
                    maximized = true;
                    break;
                }
            }

            if (states) g_ctx->xlib.XFree(states);
            return maximized;
        }

        void toogle_rid(bool enable)
        {
            constexpr int mask_len = XIMaskLen(XI_LASTEVENT);
            unsigned char mask[mask_len];
            memset(mask, 0, sizeof(mask));

            if (enable)
            {
                XISetMask(mask, XI_RawMotion);
                XISetMask(mask, XI_ButtonPress);
                XISetMask(mask, XI_ButtonRelease);
            }

            XIEventMask em{};
            em.deviceid = XIAllDevices;
            em.mask_len = mask_len;
            em.mask = mask;

            g_ctx->xlib.xi.XISelectEvents(g_ctx->display, g_ctx->root, &em, 1);
            g_ctx->xlib.XFlush(g_ctx->display);
        }

        inline bool is_raw_event(XEvent *event)
        {
            auto &x11 = g_ctx->xlib;
            return x11.xi.init && event->xcookie.evtype == XI_RawMotion &&
                   event->xcookie.extension == x11.xi.major_op_code &&
                   x11.XGetEventData(g_ctx->display, &event->xcookie);
        }

        // Process the specified X event
        static void process_event(XEvent *event)
        {
            auto &xlib = g_ctx->xlib;
            unsigned int keycode = 0;
            Bool filtered = False;

            if (event->type == GenericEvent && is_raw_event(event))
            {
                XIRawEvent *raw = (XIRawEvent *)event->xcookie.data;
                acul::ipoint32 delta{0, 0};
                int idx = 0;
                if (XIMaskIsSet(raw->valuators.mask, 0)) delta.x = raw->raw_values[idx++];
                if (XIMaskIsSet(raw->valuators.mask, 1)) delta.y = raw->raw_values[idx++];
                if (g_ctx->focused_window)
                    acul::events::dispatch_event_group<pos_event>(g_env->events.mouse_move_delta,
                                                                  event_id::mouse_move_delta,
                                                                  g_ctx->focused_window->owner, delta);
                xlib.XFreeEventData(g_ctx->display, &event->xcookie);
                return;
            }

            // HACK: Save scancode as some IMs clear the field in XFilterEvent
            if (event->type == KeyPress || event->type == KeyRelease) keycode = event->xkey.keycode;
            filtered = xlib.XFilterEvent(event, None);

            auto &xkb = xlib.xkb;
            if (xkb.init)
            {
                if (event->type == xkb.event_base + XkbEventCode)
                {
                    if (((XkbEvent *)event)->any.xkb_type == XkbStateNotify &&
                        (((XkbEvent *)event)->state.changed & XkbGroupStateMask))
                        xkb.group = ((XkbEvent *)event)->state.group;
                    return;
                }
            }

            auto &randr = xlib.randr;
            if (randr.init &&
                (event->type == randr.event_base + RRScreenChangeNotify || event->type == randr.event_base + RRNotify))
            {
                if (randr.XRRUpdateConfiguration) randr.XRRUpdateConfiguration(event);
                poll_monitors(g_env->monitors);
                refresh_all_window_monitors();
                return;
            }

            // Clipboard requests target the helper window, which has no window_data.
            if (event->type == SelectionRequest)
            {
                handle_selection_request(event);
                return;
            }

            x11_window_data *window_data = nullptr;
            if (xlib.XFindContext(g_ctx->display, event->xany.window, g_ctx->xcontext, (XPointer *)&window_data) != 0)
                return;

            switch (event->type)
            {
                case ReparentNotify:
                    window_data->parent = event->xreparent.parent;
                    return;
                case KeyPress:
                    on_key_press(event, keycode, filtered, window_data);
                    return;
                case KeyRelease:
                    on_key_release(event, keycode, window_data);
                    return;
                case ButtonPress:
                    on_btn_press(event, window_data);
                    return;
                case ButtonRelease:
                    on_btn_release(event, window_data);
                    return;
                case EnterNotify:
                {
                    acul::events::dispatch_event_group<mouse_enter_event>(g_env->events.mouse_enter, window_data->owner,
                                                                          true);

                    if (!(window_data->state_flags & window_state_flags::cursor_hidden))
                    {
                        if (window_data->cursor && window_data->cursor->valid())
                            window_data->cursor->assign(window_data->owner);
                        else if (platform::g_env->default_cursor.valid())
                            platform::g_env->default_cursor.assign(window_data->owner);
                    }
                    acul::point dim{event->xcrossing.x, event->xcrossing.y};
                    acul::events::dispatch_event_group<pos_event>(g_env->events.mouse_move, event_id::mouse_move,
                                                                  window_data->owner, dim);
                    return;
                }
                case LeaveNotify:
                {
                    acul::events::dispatch_event_group<mouse_enter_event>(g_env->events.mouse_enter, window_data->owner,
                                                                          false);
                    return;
                }
                case MotionNotify:
                {
                    acul::point pos{event->xmotion.x, event->xmotion.y};
                    acul::events::dispatch_event_group<pos_event>(g_env->events.mouse_move, event_id::mouse_move,
                                                                  window_data->owner, pos);
                    return;
                }
                case ConfigureNotify:
                {
                    acul::ipoint32 dimenstions(event->xconfigure.width, event->xconfigure.height);
                    acul::ipoint32 pos(event->xconfigure.x, event->xconfigure.y);

                    // NOTE: ConfigureNotify events from the server are in local
                    //       coordinates, so if we are reparented we need to translate
                    //       the position into root (screen) coordinates
                    if (!event->xany.send_event && window_data->parent != g_ctx->root)
                    {
                        grab_error_handler();

                        XID dummy;
                        xlib.XTranslateCoordinates(g_ctx->display, window_data->parent, g_ctx->root, pos.x, pos.y,
                                                   &pos.x, &pos.y, &dummy);

                        release_error_handler();
                        if (g_ctx->error_code == BadWindow) return;
                    }

                    if (window_data->window_pos != pos)
                    {
                        window_data->window_pos = pos;
                        if (!(window_data->flags & (window_flags::maximized | window_flags::fullscreen)))
                            update_window_monitor_by_overlap(window_data);
                        acul::events::dispatch_event_group<pos_event>(g_env->events.move, event_id::move,
                                                                      window_data->owner, pos);
                    }
                    if (dimenstions != window_data->dimenstions) dispatch_tracked_resize(window_data, dimenstions);
                    return;
                }
                case ClientMessage:
                    if (!filtered && event->xclient.message_type != None && !handle_xdnd(event->xclient, window_data))
                        on_client_msg(event, window_data);
                    return;

                case FocusIn:
                {
                    if (event->xfocus.mode == NotifyGrab || event->xfocus.mode == NotifyUngrab)
                    {
                        // Ignore focus events from popup indicator windows, window menu
                        // key chords and window dragging
                        return;
                    }
                    if (window_data->state_flags & window_state_flags::cursor_hidden) capture_cursor(window_data);
                    if (window_data->ic) xlib.XSetICFocus(window_data->ic);

                    set_window_state_flag(window_data->state_flags, window_state_flags::focused, true);
                    acul::events::dispatch_event_group<focus_event>(g_env->events.focus, window_data->owner, true);
                    toogle_rid(true);
                    g_ctx->focused_window = window_data;
                    return;
                }
                case FocusOut:
                {
                    if (event->xfocus.mode == NotifyGrab || event->xfocus.mode == NotifyUngrab)
                    {
                        // Ignore focus events from popup indicator windows, window menu
                        // key chords and window dragging
                        return;
                    }
                    if (window_data->state_flags & window_state_flags::cursor_hidden) release_cursor();
                    if (window_data->ic) xlib.XUnsetICFocus(window_data->ic);

                    set_window_state_flag(window_data->state_flags, window_state_flags::focused, false);
                    acul::events::dispatch_event_group<focus_event>(g_env->events.focus, window_data->owner, false);
                    release_pressed_keys(window_data);
                    toogle_rid(false);
                    return;
                }
                case PropertyNotify:
                {
                    if (event->xproperty.state != PropertyNewValue) return;

                    if (event->xproperty.atom == g_ctx->wm.WM_STATE)
                    {
                        const int state = get_window_state(window_data);
                        if (state != IconicState && state != NormalState) return;

                        const bool iconified = (state == IconicState);
                        const bool already = (window_data->flags & window_flags::minimized);

                        if (iconified != already)
                        {
                            if (iconified) window_data->flags |= window_flags::minimized;
                            else window_data->flags &= ~window_flags::minimized;

                            acul::events::dispatch_event_group<state_event>(g_env->events.minimize, event_id::minimize,
                                                                            window_data->owner, iconified);
                        }
                    }
                    else if (event->xproperty.atom == g_ctx->wm.NET_WM_STATE)
                    {
                        // A WM may clear maximization while withdrawing an unmapped window.
                        // Preserve the requested state for show_window() and session restoration.
                        if (window_data->flags & window_flags::hidden) return;
                        const bool maximized = is_window_maximized(window_data);
                        const bool already = (window_data->flags & window_flags::maximized);

                        if (maximized != already)
                        {
                            if (maximized) window_data->flags |= window_flags::maximized;
                            else window_data->flags &= ~window_flags::maximized;

                            update_normal_hints(window_data, window_data->dimenstions);

                            acul::events::dispatch_event_group<state_event>(g_env->events.maximize, event_id::maximize,
                                                                            window_data->owner, maximized);
                        }
                    }

                    return;
                }
                default:
                    return;
            }
        }

        bool prepare_window_wm_hints(x11_window_data *x11_data, window_flags flags, acul::ipoint32 dim,
                                     const acul::string &title)
        {
            auto &xlib = g_ctx->xlib;

            // ICCCM WM_HINTS: initial state (Normal or Iconic)
            {
                XWMHints *hints = xlib.XAllocWMHints();
                hints->flags = StateHint;
                hints->initial_state = (flags & window_flags::minimized) ? IconicState : NormalState;
                xlib.XSetWMHints(g_ctx->display, x11_data->window, hints);
                xlib.XFree(hints);
            }

            // Declare the WM protocols supported by Awin
            {
                Atom protocols[] = {g_ctx->wm.WM_DELETE_WINDOW, g_ctx->wm.NET_WM_PING};
                xlib.XSetWMProtocols(g_ctx->display, x11_data->window, protocols, sizeof(protocols) / sizeof(Atom));
            }

            // Declare our PID
            {
                const long pid = getpid();
                xlib.XChangeProperty(g_ctx->display, x11_data->window, g_ctx->wm.NET_WM_PID, XA_CARDINAL, 32,
                                     PropModeReplace, (unsigned char *)&pid, 1);
            }

            if (g_ctx->wm.NET_WM_WINDOW_TYPE && g_ctx->wm.NET_WM_WINDOW_TYPE_NORMAL)
            {
                Atom type = g_ctx->wm.NET_WM_WINDOW_TYPE_NORMAL;
                xlib.XChangeProperty(g_ctx->display, x11_data->window, g_ctx->wm.NET_WM_WINDOW_TYPE, XA_ATOM, 32,
                                     PropModeReplace, (unsigned char *)&type, 1);
            }

            // Set ICCCM WM_HINTS property
            {
                XWMHints *hints = xlib.XAllocWMHints();
                if (!hints)
                {
                    AWIN_LOG_ERROR("failed to allocate WM hints");
                    return false;
                }

                hints->flags = StateHint;
                hints->initial_state = NormalState;

                xlib.XSetWMHints(g_ctx->display, x11_data->window, hints);
                xlib.XFree(hints);
            }

            // Set ICCCM WM_NORMAL_HINTS property
            {
                XSizeHints *hints = xlib.XAllocSizeHints();
                if (!hints)
                {
                    AWIN_LOG_ERROR("failed to allocate size hints");
                    return false;
                }

                if (!(flags & window_flags::resizable))
                {
                    hints->flags |= (PMinSize | PMaxSize);
                    hints->min_width = hints->max_width = dim.x;
                    hints->min_height = hints->max_height = dim.y;
                }

                hints->flags |= PWinGravity;
                hints->win_gravity = StaticGravity;

                xlib.XSetWMNormalHints(g_ctx->display, x11_data->window, hints);
                xlib.XFree(hints);
            }

            // Set ICCCM WM_CLASS property
            {
                XClassHint *hint = xlib.XAllocClassHint();
                const char *resource_name = getenv("RESOURCE_NAME");
                bool is_title_valid = !title.empty();
                if (resource_name && acul::null_terminated_length(resource_name))
                    hint->res_name = (char *)resource_name;
                else hint->res_name = is_title_valid ? (char *)title.c_str() : (char *)"awin-application";
                hint->res_class = is_title_valid ? (char *)title.c_str() : (char *)"awin-Application";
                xlib.XSetClassHint(g_ctx->display, x11_data->window, hint);
                xlib.XFree(hint);
            }
            return true;
        }

        inline void get_window_pos(const x11_window_data *window_data, acul::ipoint32 &pos)
        {
            XID dummy;
            g_ctx->xlib.XTranslateCoordinates(g_ctx->display, window_data->window, g_ctx->root, 0, 0, &pos.x, &pos.y,
                                              &dummy);
        }

        acul::ipoint32 get_window_size(::Window window)
        {
            XWindowAttributes attribs;
            g_ctx->xlib.XGetWindowAttributes(g_ctx->display, window, &attribs);
            return {attribs.width, attribs.height};
        }

        acul::ipoint32 get_window_size(const window &window)
        {
            return get_window_size(native_access::get_x11_window_handle(window));
        }

        bool create_window(window_data *window_data, const acul::string &title, i32 width, i32 height,
                           window_flags flags)
        {
            auto &xlib = g_ctx->xlib;
            Visual *visual = DefaultVisual(g_ctx->display, g_ctx->screen);
            int depth = DefaultDepth(g_ctx->display, g_ctx->screen);
            // Create a colormap based on the visual used by the current context
            auto *x11_data = (x11_window_data *)window_data;
            x11_data->colormap = xlib.XCreateColormap(g_ctx->display, g_ctx->root, visual, AllocNone);

            XSetWindowAttributes wa = {0};
            wa.colormap = x11_data->colormap;
            // Preserve the last presented pixels while an asynchronous resize is being rendered.
            // ForgetGravity clears the entire window to background_pixel on every size change.
            wa.bit_gravity = NorthWestGravity;
            wa.event_mask = StructureNotifyMask | KeyPressMask | KeyReleaseMask | PointerMotionMask | ButtonPressMask |
                            ButtonReleaseMask | ExposureMask | FocusChangeMask | VisibilityChangeMask |
                            EnterWindowMask | LeaveWindowMask | PropertyChangeMask;
            unsigned long attribute_mask = CWBorderPixel | CWColormap | CWEventMask | CWBitGravity;
            if (g_env->has_active_window_hints && g_env->active_window_background_hint.enabled)
            {
                wa.background_pixel = (static_cast<unsigned long>(g_env->active_window_background_hint.r) << 16) |
                                      (static_cast<unsigned long>(g_env->active_window_background_hint.g) << 8) |
                                      static_cast<unsigned long>(g_env->active_window_background_hint.b);
                attribute_mask |= CWBackPixel;
            }
            grab_error_handler();
            x11_data->parent = g_ctx->root;
            x11_data->window = xlib.XCreateWindow(g_ctx->display, g_ctx->root, 0, 0, width, height,
                                                  0,     // Border width
                                                  depth, // Color depth
                                                  InputOutput, visual, attribute_mask, &wa);
            release_error_handler();
            if (!x11_data->window)
            {
                AWIN_LOG_ERROR("failed to create window");
                return false;
            }
            unsigned long xdnd_version = 5;
            xlib.XChangeProperty(g_ctx->display, x11_data->window, atom("XdndAware"), XA_ATOM, 32, PropModeReplace,
                                 (unsigned char *)&xdnd_version, 1);
            AWIN_LOG_INFO("created X11 window: %lu", x11_data->window);
            xlib.XSaveContext(g_ctx->display, x11_data->window, g_ctx->xcontext, (XPointer)x11_data);
            window_data->flags = flags;
            apply_motif_hints(g_ctx->display, x11_data->window, flags);

            // EWMH: fullscreen or maximized
            if (g_ctx->wm.NET_WM_STATE)
            {
                acul::vector<Atom> wm_states;
                if ((flags & window_flags::fullscreen))
                {
                    if (g_ctx->wm.NET_WM_STATE_FULLSCREEN) wm_states.push_back(g_ctx->wm.NET_WM_STATE_FULLSCREEN);
                    if (g_ctx->wm.NET_WM_BYPASS_COMPOSITOR)
                    {
                        unsigned long one = 1;
                        xlib.XChangeProperty(g_ctx->display, x11_data->window, g_ctx->wm.NET_WM_BYPASS_COMPOSITOR,
                                             XA_CARDINAL, 32, PropModeReplace, reinterpret_cast<unsigned char *>(&one),
                                             1);
                    }
                }
                if ((flags & window_flags::maximized) && g_ctx->wm.NET_WM_STATE_MAXIMIZED_VERT &&
                    g_ctx->wm.NET_WM_STATE_MAXIMIZED_HORZ)
                {
                    wm_states.push_back(g_ctx->wm.NET_WM_STATE_MAXIMIZED_VERT);
                    wm_states.push_back(g_ctx->wm.NET_WM_STATE_MAXIMIZED_HORZ);
                }
                if (!wm_states.empty())
                    xlib.XChangeProperty(g_ctx->display, x11_data->window, g_ctx->wm.NET_WM_STATE, XA_ATOM, 32,
                                         PropModeReplace, reinterpret_cast<unsigned char *>(wm_states.data()),
                                         static_cast<int>(wm_states.size()));
            }

            if (!prepare_window_wm_hints(x11_data, flags, {width, height}, title)) return false;
            if (g_ctx->im) create_input_context(x11_data);

            set_window_title(x11_data, title);
            get_window_pos(x11_data, x11_data->window_pos);
            window_data->dimenstions = get_window_size(x11_data->window);

            if (!(flags & window_flags::hidden)) show_window(window_data);

            window_data->cursor = &platform::g_env->default_cursor;
            return true;
        }

        void destroy(window_data *window_data)
        {
            if (g_ctx->xdnd.owner == window_data->owner)
            {
                g_ctx->xdnd = {};
                g_ctx->xdnd_types.clear();
                g_ctx->source_window = None;
            }
            auto *x11_data = (x11_window_data *)window_data;
            auto &xlib = g_ctx->xlib;
            untrack_active_resize_window(x11_data);

            if (x11_data->ic)
            {
                xlib.XDestroyIC(x11_data->ic);
                x11_data->ic = NULL;
            }

            if (x11_data->window)
            {
                AWIN_LOG_INFO("destroying Window: %lu", x11_data->window);
                xlib.XDeleteContext(g_ctx->display, x11_data->window, g_ctx->xcontext);
                xlib.XUnmapWindow(g_ctx->display, x11_data->window);
                xlib.XDestroyWindow(g_ctx->display, x11_data->window);
                x11_data->window = (XID)0;
            }

            if (x11_data->colormap)
            {
                xlib.XFreeColormap(g_ctx->display, x11_data->colormap);
                x11_data->colormap = (Colormap)0;
            }

            xlib.XFlush(g_ctx->display);
            acul::release(x11_data);
        }

        acul::ipoint32 get_window_position(window_data *window)
        {
            auto *x11_data = (x11_window_data *)window;
            ::Window dummy;
            acul::ipoint32 r;
            g_ctx->xlib.XTranslateCoordinates(g_ctx->display, x11_data->window, g_ctx->root, 0, 0, &r.x, &r.y, &dummy);
            return r;
        }

        void set_window_position(window_data *window, acul::ipoint32 position)
        {
            auto *x11_data = (x11_window_data *)window;
            auto &xlib = g_ctx->xlib;
            if (window->flags & window_flags::hidden)
            {
                long supplied;
                XSizeHints *hints = xlib.XAllocSizeHints();

                if (xlib.XGetWMNormalHints(g_ctx->display, x11_data->window, hints, &supplied))
                {
                    hints->flags |= PPosition;
                    hints->x = hints->y = 0;

                    xlib.XSetWMNormalHints(g_ctx->display, x11_data->window, hints);
                }

                xlib.XFree(hints);
            }
            xlib.XMoveWindow(g_ctx->display, x11_data->window, position.x, position.y);
            xlib.XFlush(g_ctx->display);
        }

        static acul::point<long> get_primary_work_dimensions()
        {
            auto &xlib = g_ctx->xlib;
            acul::point<long> work_dimensions = {DisplayWidth(g_ctx->display, g_ctx->screen),
                                                 DisplayHeight(g_ctx->display, g_ctx->screen)};

            Atom type;
            int format;
            unsigned long nitems, bytes_after;
            unsigned char *data = nullptr;

            if (g_ctx->wm.NET_WORKAREA &&
                xlib.XGetWindowProperty(g_ctx->display, g_ctx->root, g_ctx->wm.NET_WORKAREA, 0, 4, False, XA_CARDINAL,
                                        &type, &format, &nitems, &bytes_after, &data) == Success &&
                data && nitems >= 4)
            {
                long *workarea = reinterpret_cast<long *>(data);
                work_dimensions.x = workarea[2];
                work_dimensions.y = workarea[3];
                xlib.XFree(data);
            }
            return work_dimensions;
        }

        void center_window(window_data *window)
        {
            auto &xlib = g_ctx->xlib;
            const auto work = get_primary_work_dimensions();
            acul::point<long> center = {(work.x - window->dimenstions.x) / 2, (work.y - window->dimenstions.y) / 2};
            if (center.y < 0) center.y = 0;
            auto *x11_data = (x11_window_data *)window;
            xlib.XMoveResizeWindow(g_ctx->display, x11_data->window, center.x, center.y, window->dimenstions.x,
                                   window->dimenstions.y);
            xlib.XFlush(g_ctx->display);
        }

        static void update_normal_hints(x11_window_data *window_data, acul::ipoint32 dim, bool ignore_resize_limit)
        {
            auto &xlib = g_ctx->xlib;
            XSizeHints *hints = xlib.XAllocSizeHints();
            if (!hints) return;

            long supplied;
            xlib.XGetWMNormalHints(g_ctx->display, window_data->window, hints, &supplied);

            hints->flags &= ~(PMinSize | PMaxSize | PAspect);

            if (window_data->flags & window_flags::resizable)
            {
                // The configured minimum applies to normal windows, not the WM's maximized work area.
                if (!ignore_resize_limit && !(window_data->flags & window_flags::maximized) &&
                    window_data->resize_limit.x != AWIN_DONT_CARE && window_data->resize_limit.y != AWIN_DONT_CARE)
                {
                    hints->flags |= PMinSize;
                    hints->min_width = window_data->resize_limit.x;
                    hints->min_height = window_data->resize_limit.y;
                }
            }
            else
            {
                hints->flags |= (PMinSize | PMaxSize);
                hints->min_width = hints->max_width = dim.x;
                hints->min_height = hints->max_height = dim.y;
            }

            xlib.XSetWMNormalHints(g_ctx->display, window_data->window, hints);
            xlib.XFree(hints);
        }

        void update_resize_limit(window_data *window)
        {
            update_normal_hints((x11_window_data *)window, window->dimenstions);
            g_ctx->xlib.XFlush(g_ctx->display);
        }

        void minimize_window(window_data *window)
        {
            auto *x11_data = (x11_window_data *)window;
            auto &xlib = g_ctx->xlib;
            xlib.XIconifyWindow(g_ctx->display, x11_data->window, g_ctx->screen);
            xlib.XFlush(g_ctx->display);
        }

        void maximize_window(window_data *window)
        {
            if (!g_ctx->wm.NET_WM_STATE || !g_ctx->wm.NET_WM_STATE_MAXIMIZED_VERT ||
                !g_ctx->wm.NET_WM_STATE_MAXIMIZED_HORZ)
                return;
            auto &xlib = g_ctx->xlib;
            auto *x11_data = (x11_window_data *)window;
            update_normal_hints(x11_data, window->dimenstions, true);
            if (window->flags & window_flags::hidden)
            {
                Atom *states = NULL;
                unsigned long count =
                    get_window_property(x11_data->window, g_ctx->wm.NET_WM_STATE, XA_ATOM, (unsigned char **)&states);
                Atom missing[2] = {g_ctx->wm.NET_WM_STATE_MAXIMIZED_VERT, g_ctx->wm.NET_WM_STATE_MAXIMIZED_HORZ};
                unsigned long missing_count = 2;

                for (unsigned long i = 0; i < count; i++)
                {
                    for (unsigned long j = 0; j < missing_count; j++)
                    {
                        if (states[i] == missing[j])
                        {
                            missing[j] = missing[missing_count - 1];
                            --missing_count;
                        }
                    }
                }

                if (states) xlib.XFree(states);

                if (!missing_count) return;

                xlib.XChangeProperty(g_ctx->display, x11_data->window, g_ctx->wm.NET_WM_STATE, XA_ATOM, 32,
                                     PropModeAppend, (unsigned char *)missing, missing_count);
            }
            else
                send_event_to_wm(x11_data, g_ctx->wm.NET_WM_STATE, _NET_WM_STATE_ADD,
                                 g_ctx->wm.NET_WM_STATE_MAXIMIZED_VERT, g_ctx->wm.NET_WM_STATE_MAXIMIZED_HORZ, 1, 0);
            xlib.XFlush(g_ctx->display);
        }

        void poll_events()
        {
            drain_empty_events();
            auto &xlib = g_ctx->xlib;

            xlib.XPending(g_ctx->display);

            while (QLength(g_ctx->display))
            {
                XEvent event;
                xlib.XNextEvent(g_ctx->display, &event);
                process_event(&event);
            }

            xlib.XFlush(g_ctx->display);
            tick_resize_trackers();
        }

        void wait_events()
        {
            f64 resize_timeout = AWIN_RESIZE_POLL_TICK;
            wait_for_any_event(has_active_resize_tracker() ? &resize_timeout : NULL);
            poll_events();
        }

        void wait_events_timeout()
        {
            f64 resize_timeout = AWIN_RESIZE_POLL_TICK;
            f64 requested = g_env->timeout;
            g_env->timeout = AWIN_TIMEOUT_INF;
            f64 *timeout = requested > AWIN_TIMEOUT_INF ? &requested : NULL;
            if (has_active_resize_tracker())
            {
                if (!timeout || *timeout > AWIN_RESIZE_POLL_TICK) timeout = &resize_timeout;
            }
            wait_for_any_event(timeout);
            poll_events();
        }

        void push_empty_event()
        {
            for (;;)
            {
                const char byte = 0;
                const ssize_t result = write(g_ctx->empty_pipe[1], &byte, 1);
                if (result == 1 || (result == -1 && errno != EINTR)) break;
            }
        }

        f32 get_dpi(window_data *) { return g_ctx->dpi.x; }

        void set_window_icon(window_data *w, const acul::vector<image> &images)
        {
            size_t total = 0;
            for (const auto &img : images) total += 2 + size_t(img.dimenstions.x) * size_t(img.dimenstions.y);

            acul::vector<unsigned long> buf;
            buf.reserve(total);

            for (const auto &img : images)
            {
                buf.push_back(static_cast<unsigned long>(img.dimenstions.x));
                buf.push_back(static_cast<unsigned long>(img.dimenstions.y));

                // RGBA8 to ARGB32 (CARDINAL)
                const uint8_t *p = reinterpret_cast<const uint8_t *>(img.pixels);
                int pixels_count = img.dimenstions.x * img.dimenstions.y;
                for (int i = 0; i < pixels_count; ++i)
                {
                    u32 r = p[i * 4 + 0];
                    u32 g = p[i * 4 + 1];
                    u32 b = p[i * 4 + 2];
                    u32 a = p[i * 4 + 3];
                    unsigned long argb = (static_cast<unsigned long>(a) << 24) | (static_cast<unsigned long>(r) << 16) |
                                         (static_cast<unsigned long>(g) << 8) | (static_cast<unsigned long>(b) << 0);
                    buf.push_back(argb);
                }
            }

            auto &xlib = g_ctx->xlib;
            auto *window = reinterpret_cast<x11_window_data *>(w);
            xlib.XChangeProperty(g_ctx->display, window->window, g_ctx->wm.NET_WM_ICON, XA_CARDINAL, 32,
                                 PropModeReplace, reinterpret_cast<const unsigned char *>(buf.data()),
                                 static_cast<int>(buf.size()));
            xlib.XFlush(g_ctx->display);
        }

        ::Cursor load_system_cursor(Display *display, const char *name, unsigned int fallback_shape)
        {
            if (g_ctx->xlib.xcursor.XcursorLibraryLoadCursor)
            {
                if (auto cur = g_ctx->xlib.xcursor.XcursorLibraryLoadCursor(display, name)) return cur;
            }

            return g_ctx->xlib.XCreateFontCursor(display, fallback_shape);
        }

        cursor::platform *create_cursor(cursor::type type)
        {
            struct Shape
            {
                const char *name;
                unsigned int fallback;
            };

            static constexpr Shape cursor_map[] = {
                {"left_ptr", XC_left_ptr},                       // arrow
                {"xterm", XC_xterm},                             // ibeam
                {"crosshair", XC_crosshair},                     // crosshair
                {"hand2", XC_hand2},                             // hand
                {"sb_h_double_arrow", XC_sb_h_double_arrow},     // resize_ew
                {"sb_v_double_arrow", XC_sb_v_double_arrow},     // resize_ns
                {"bottom_right_corner", XC_bottom_right_corner}, // resize_nwse
                {"bottom_left_corner", XC_bottom_left_corner},   // resize_nesw
                {"fleur", XC_fleur},                             // resize_all
                {"not-allowed", XC_pirate},                      // not_allowed
            };
            const auto index = static_cast<size_t>(type);
            if (index >= sizeof(cursor_map) / sizeof(cursor_map[0])) return nullptr;
            const auto &entry = cursor_map[index];
            auto *cursor = acul::alloc<x11_cursor>();
            cursor->handle = load_system_cursor(g_ctx->display, entry.name, entry.fallback);
            return cursor;
        }

        void assign_cursor(window *window, cursor::platform *cursor)
        {
            auto *x11_cursor = (struct x11_cursor *)cursor;
            auto &xlib = g_ctx->xlib;
            auto *x11_data = (x11_window_data *)get_window_data(*window);
            if (x11_cursor->handle) xlib.XDefineCursor(g_ctx->display, x11_data->window, x11_cursor->handle);
            else xlib.XUndefineCursor(g_ctx->display, x11_data->window);
            xlib.XFlush(g_ctx->display);
        }

        void destroy_cursor(cursor::platform *cursor)
        {
            auto *x11_cursor = (struct x11_cursor *)cursor;
            if (x11_cursor->handle) g_ctx->xlib.XFreeCursor(g_ctx->display, x11_cursor->handle);
            acul::release(x11_cursor);
        }

        bool is_cursor_valid(const cursor::platform *cursor)
        {
            auto *x11_cursor = (struct x11_cursor *)cursor;
            return x11_cursor->handle != 0;
        }

        void hide_cursor(window_data *window_data)
        {
            auto *x11_data = (x11_window_data *)window_data;
            if (window_data->state_flags & window_state_flags::cursor_hidden) return;
            g_ctx->xlib.XDefineCursor(g_ctx->display, x11_data->window, g_ctx->hidden_cursor.handle);
            g_ctx->xlib.XFlush(g_ctx->display);
            set_window_state_flag(window_data->state_flags, window_state_flags::cursor_hidden, true);
        }

        void show_cursor(window *window, window_data *window_data)
        {
            if (!(window_data->state_flags & window_state_flags::cursor_hidden)) return;
            if (window_data->cursor && window_data->cursor->valid()) window_data->cursor->assign(window);
            else if (platform::g_env->default_cursor.valid()) platform::g_env->default_cursor.assign(window);
            set_window_state_flag(window_data->state_flags, window_state_flags::cursor_hidden, false);
        }

    } // namespace platform::x11

    ::Window native_access::get_x11_window_handle(const window &window)
    {
        return static_cast<platform::x11::x11_window_data *>(get_window_data(window))->window;
    }
} // namespace awin
