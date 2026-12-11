#pragma once

#include <string>

namespace ProjectLight
{
    template <typename CharT> void FoldAsciiInPlace(std::basic_string<CharT>& text) {
        for (CharT& character : text) {
            if (character >= static_cast<CharT>('A') && character <= static_cast<CharT>('Z')) {
                character = static_cast<CharT>(character - static_cast<CharT>('A') +
                                               static_cast<CharT>('a'));
            }
        }
    }
}
