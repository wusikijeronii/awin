#pragma once

#include <acul/algorithm.hpp>
#include <acul/hash/hashmap.hpp>
#include <acul/hash/hashset.hpp>
#include <acul/string/string_view.hpp>
#include <awin/mime_types.hpp>
#include "env.hpp"

namespace awin::platform::transfer
{
    inline bool encode_paths(acul::span<const char> paths, acul::string &out)
    {
        constexpr char hex[] = "0123456789ABCDEF";
        bool start = true;
        for (unsigned char c : paths)
        {
            if (start)
            {
                if (c != '/') return false;
                out += "file://";
                start = false;
            }
            if (!c)
            {
                out += "\r\n";
                start = true;
            }
            else if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || strchr("/-._~", c))
                out += char(c);
            else
            {
                out += '%';
                out += hex[c >> 4];
                out += hex[c & 15];
            }
        }
        return start && !out.empty();
    }
    inline bool decode_paths(acul::string &bytes)
    {
        auto digit = [](char c) -> int {
            if (c >= '0' && c <= '9') return c - '0';
            if (c >= 'a' && c <= 'f') return c - 'a' + 10;
            if (c >= 'A' && c <= 'F') return c - 'A' + 10;
            return -1;
        };
        constexpr acul::string_view local_uri = "file://localhost/";
        constexpr acul::string_view file_uri = "file:///";
        acul::string_view input(bytes.data(), bytes.size());
        acul::string paths;
        while (!input.empty())
        {
            auto end = input.find('\n');
            auto line = input.substr(0, end);
            input = end == input.npos ? acul::string_view{} : input.substr(end + 1);
            if (!line.empty() && line[line.size() - 1] == '\r') line = line.substr(0, line.size() - 1);
            if (line.empty() || line[0] == '#') continue;
            if (line.substr(0, local_uri.size()) == local_uri) line = line.substr(local_uri.size() - 1);
            else if (line.substr(0, file_uri.size()) == file_uri) line = line.substr(file_uri.size() - 1);
            else continue;
            for (size_t i = 0; i < line.size(); ++i)
            {
                char c = line[i];
                if (c == '%')
                {
                    if (i + 2 >= line.size()) return false;
                    int a = digit(line[i + 1]), b = digit(line[i + 2]);
                    if (a < 0 || b < 0) return false;
                    c = char(a * 16 + b);
                    i += 2;
                }
                if (!c) return false;
                paths.push_back(c);
            }
            paths.push_back(0);
        }
        bytes = acul::move(paths);
        return !bytes.empty();
    }

    inline const char *name(mime_type type)
    {
        if (type == mime_types::files) type = mime_types::uri_list;
        const auto &registry = g_env->transfer.registry;
        auto it = registry.find(mime_id(type));
        return it != registry.end() && it->second.type == type ? it->second.name.c_str() : nullptr;
    }
    inline mime_type resolve(const char *s)
    {
        const auto &by_name = g_env->transfer.by_name;
        auto it = by_name.find(s);
        return it == by_name.end() ? mime_types::binary : it->second;
    }
    template <class T> inline acul::vector<mime_type> offered(const acul::vector<T> &formats)
    {
        acul::vector<mime_type> types;
        acul::hashset<mime_type> seen;
        for (auto &f : formats)
        {
            if (!seen.insert(f.type).second) continue;
            types.push_back(f.type);
            if (f.type == mime_types::uri_list) types.push_back(mime_types::files);
        }
        return types;
    }
    inline bool local(mime_type type, acul::string &out)
    {
        for (auto &f : g_env->transfer.published)
            if (f.type == type || (type == mime_types::files && f.type == mime_types::uri_list))
            {
                out = f.bytes;
                return type != mime_types::files || decode_paths(out);
            }
        return false;
    }
    struct drag
    {
        window *owner = nullptr;
        acul::vector<mime_type> types;
        acul::hashmap<mime_type, size_t> indices;
        acul::ipoint32 pos{};
        mime_type selected = 0;
        mime_type send(drag_phase phase, data_payload data = {})
        {
            if (!owner) return 0;
            if (phase == drag_phase::enter)
            {
                // Keep the original native index even when several formats map to one MIME type.
                size_t count = 0;
                for (size_t i = 0; i < types.size(); ++i)
                {
                    if (indices.count(types[i])) continue;
                    indices[types[i]] = i;
                    types[count++] = types[i];
                }
                types.resize(count);
            }
            auto type = input_drop(owner, phase, pos, {types.data(), types.size()}, data);
            return indices.count(type) ? type : 0;
        }
        void leave()
        {
            send(drag_phase::leave);
            owner = nullptr;
            types.clear();
            indices.clear();
            selected = 0;
        }
    };
} // namespace awin::platform::transfer
namespace awin::platform::wayland
{
    acul::vector<mime_type> clipboard_types();
    bool read_type(mime_type, acul::string &);
} // namespace awin::platform::wayland
namespace awin::platform::x11
{
    acul::vector<mime_type> clipboard_types();
    bool read_type(mime_type, acul::string &);
    acul::string read_selection(unsigned long selection, unsigned long target);
} // namespace awin::platform::x11
