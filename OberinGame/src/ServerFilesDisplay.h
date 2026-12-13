#pragma once

#include <string>
#include <vector>

namespace oberin_server_files
{
inline std::string normalized_path(std::string path, bool windows)
{
    if (windows)
        for (char& c : path)
            if (c == '\\') c = '/';
    while (path.size() > 1 && path.back() == '/' &&
           !(windows && path.size() == 3 && path[1] == ':'))
        path.pop_back();
    return path;
}

inline std::string display_path(const std::string& fullPath, const char* home, bool windows)
{
    const std::string path = normalized_path(fullPath, windows);
    const std::string homePath = home ? normalized_path(home, windows) : std::string();
    if (!homePath.empty() && homePath != "/" &&
        (path == homePath || (path.size() > homePath.size() &&
         path.compare(0, homePath.size(), homePath) == 0 && path[homePath.size()] == '/')))
        return "~" + path.substr(homePath.size());
    return path;
}

inline std::string file_url(const std::string& fullPath, bool windows)
{
    const std::string path = normalized_path(fullPath, windows);
    const bool drive = windows && path.size() >= 3 && path[1] == ':' && path[2] == '/' &&
        ((path[0] >= 'A' && path[0] <= 'Z') || (path[0] >= 'a' && path[0] <= 'z'));
    const bool network = windows && path.size() > 2 && path[0] == '/' && path[1] == '/';
    if ((windows && !drive && !network) ||
        (!windows && (path.empty() || path[0] != '/')))
        return {};
    std::string url = network ? "file:" : drive ? "file:///" : "file://";
    constexpr char hex[] = "0123456789ABCDEF";
    for (size_t i = 0; i < path.size(); ++i)
    {
        const unsigned char c = static_cast<unsigned char>(path[i]);
        if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
            (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.' || c == '~' ||
            c == '/' || (drive && i == 1 && c == ':'))
            url += static_cast<char>(c);
        else
        {
            url += '%';
            url += hex[c >> 4];
            url += hex[c & 15];
        }
    }
    return url;
}

inline size_t next_character(const std::string& text, size_t offset)
{
    ++offset;
    while (offset < text.size() && (static_cast<unsigned char>(text[offset]) & 0xC0) == 0x80)
        ++offset;
    return offset;
}

// Measurement uses the actual UI font. Prefer directory boundaries, then split
// a long component without cutting a UTF-8 character. A clipped final line
// retains the directory's tail, while file_url always uses the full path.
template<typename Measure>
std::vector<std::string> path_lines(const std::string& path, int width, int limit, Measure measure)
{
    // The legacy font API treats strings of 255 bytes or more as empty.
    auto fits = [&](const std::string& text) { return text.size() < 255 && measure(text) <= width; };
    std::vector<std::string> lines;
    size_t offset = 0;
    while (offset < path.size() && static_cast<int>(lines.size()) < limit)
    {
        if (static_cast<int>(lines.size()) == limit - 1 && !fits(path.substr(offset)))
        {
            size_t tail = path.size() - offset > 251 ? path.size() - 251 : offset;
            if ((static_cast<unsigned char>(path[tail]) & 0xC0) == 0x80)
                tail = next_character(path, tail);
            while (tail < path.size() && !fits("..." + path.substr(tail)))
                tail = next_character(path, tail);
            if (measure("...") <= width)
                lines.push_back("..." + path.substr(tail));
            break;
        }
        size_t end = offset;
        size_t boundary = offset;
        while (end < path.size())
        {
            const size_t next = next_character(path, end);
            if (!fits(path.substr(offset, next - offset))) break;
            if (path[end] == '/') boundary = next;
            end = next;
        }
        if (end == offset) break;
        if (end < path.size() && boundary > offset) end = boundary;
        lines.push_back(path.substr(offset, end - offset));
        offset = end;
    }
    return lines;
}
}
