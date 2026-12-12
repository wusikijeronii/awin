#ifndef APP_AWIN_POPUP_H
#define APP_AWIN_POPUP_H

#include <acul/string/string.hpp>
#include <acul/utility.hpp>
#include <acul/vector.hpp>
#include "awin.hpp"

namespace awin
{
    namespace popup
    {
        // specifies the visual theme of popup windows to reflect the nature of the message.
        enum class style
        {
            info,
            warning,
            error,
            question
        };

        // defines the set of buttons to be displayed in a popup window.
        enum class buttons
        {
            ok,
            yes,
            no,
            cancel,
            error
        };

        // displays a popup window with a message, title, and configurable style and buttons.
        AWIN_EXPORT buttons message_box(const char *message, const char *title, style style = style::info,
                                        acul::initializer_list<popup::buttons> buttons = {buttons::ok},
                                        class window *parent = nullptr);

        // displays a popup with "yes" and "no" options, returning true if "yes" is selected.
        inline bool confirm_message_box(const char *message, const char *title, class window *parent = nullptr)
        {
            return message_box(message, title, style::question, {buttons::yes, buttons::no}, parent) == buttons::yes;
        }

        struct file_pattern
        {
            acul::string description;
            acul::vector<acul::string> extensions;
        };

        AWIN_EXPORT acul::string open_file_dialog(const char *title, const acul::vector<file_pattern> &pattern,
                                                  const char *default_path = "");

        AWIN_EXPORT acul::vector<acul::string> open_file_dialog_multiple(const char *title,
                                                                         const acul::vector<file_pattern> &pattern,
                                                                         const char *default_path = "");

        AWIN_EXPORT acul::string open_folder_dialog(const char *title, const char *defaultPath = "");

        AWIN_EXPORT acul::string save_file_dialog(const char *title, const acul::vector<file_pattern> &pattern,
                                                  const char *default_path = "");
    } // namespace popup
} // namespace awin

#endif