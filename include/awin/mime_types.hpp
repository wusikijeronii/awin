#pragma once

#include <acul/scalars.hpp>
#include <acul/span.hpp>
#include <acul/string/string.hpp>
#include <acul/vector.hpp>
#include <awin/symbol_export.h>

namespace awin
{
    class window;

    struct mime_group
    {
        enum enum_type : u32
        {
            binary = 0x01,
            text = 0x02,
            image = 0x04,
            files = 0x08,
            uri = 0x10,
            audio = 0x20,
            video = 0x40
        };

        static constexpr u32 end_awin_bit = 7;
    };

    using mime_type = u64;
    constexpr mime_type make_mime_type(u32 id, u32 flags) { return (u64(flags) << 32) | id; }
    constexpr u32 mime_id(mime_type type) { return u32(type); }
    constexpr u32 mime_flags(mime_type type) { return u32(type >> 32); }

    struct mime_types
    {
        enum enum_type : mime_type
        {
            binary = make_mime_type(0x01, mime_group::binary),
            plain_text = make_mime_type(0x02, mime_group::text),
            files = make_mime_type(0x03, mime_group::files),
            png = make_mime_type(0x04, mime_group::image),
            jpeg = make_mime_type(0x05, mime_group::image),
            dib = make_mime_type(0x06, mime_group::image),
            html = make_mime_type(0x07, mime_group::text),
            uri_list = make_mime_type(0x08, mime_group::uri),
            webp = make_mime_type(0x09, mime_group::image),
            svg = make_mime_type(0x0A, mime_group::image),
            tiff = make_mime_type(0x0B, mime_group::image),
            json = make_mime_type(0x0C, mime_group::text),
            bmp = make_mime_type(0x0D, mime_group::image)
        };
    };

    struct data_payload
    {
        mime_type type;
        acul::span<const char> bytes;
    };

    AWIN_EXPORT void init_mime_registry();
    // The first name is primary for writing. Additional names must use the same payload encoding.
    AWIN_EXPORT bool register_mime_type(mime_type type, const char *name);
    AWIN_EXPORT acul::vector<mime_type> clipboard_offer(const window &);
    AWIN_EXPORT bool read_clipboard(const window &, mime_type type, acul::string &bytes);
    AWIN_EXPORT bool write_clipboard(const window &, acul::span<const data_payload> items);

    enum class drag_phase
    {
        enter,
        over,
        leave,
        drop
    };
} // namespace awin
