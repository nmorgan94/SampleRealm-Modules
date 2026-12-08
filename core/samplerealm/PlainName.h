#pragma once

#include <algorithm>
#include <string_view>

// Whether a name can be a file's or a folder's on any system
constexpr bool isPlainName (std::string_view name)
{
    constexpr std::string_view notInFileNames { "\"\\/:*?<>|" };

    return ! name.empty() && std::ranges::none_of (name, [notInFileNames] (char character)
    {
        return character < ' ' || character > '~' || notInFileNames.find (character) != std::string_view::npos;
    });
}
