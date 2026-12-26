#ifndef OPENDOORS_TEXT_HPP
#define OPENDOORS_TEXT_HPP

#include "detail/text.hpp"
#include <OpenDoor.h>
#include <algorithm>
#include <optional>

namespace opendoors {

inline char32_t cp437_to_unicode(unsigned char byte)
{
    return od_cp437_to_unicode(byte);
}

inline std::optional<unsigned char> unicode_to_cp437(char32_t scalar)
{
    int byte = od_unicode_to_cp437(scalar);
    if (byte < 0) return std::nullopt;
    return static_cast<unsigned char>(byte);
}

// Validate before appending so invalid input leaves the frame intact.
inline void append_utf8(std::string& text, char32_t scalar)
{
    if (scalar > 0x10ffff || (scalar >= 0xd800 && scalar <= 0xdfff))
        throw error(errc::encoding, "Unicode scalar");
    detail::append_utf8(text, scalar);
}

// Convert counted text for legacy files without changing the display state.
inline std::string to_utf8(std::string_view bytes, encoding source,
                           encoding_errors policy = encoding_errors::strict)
{
    return detail::decode(bytes, source, policy);
}

inline std::string from_utf8(std::string_view text, encoding target,
                             encoding_errors policy = encoding_errors::strict)
{
    if (target == encoding::cp437)
        return detail::encode(text, policy);
    return detail::decode(text, encoding::utf8, policy);
}

// Replace each unmapped character or malformed UTF-8 subpart, or omit it
// with std::nullopt. Counted strings can contain a literal zero byte.
inline std::string encode_cp437(std::string_view text, std::optional<unsigned char> replacement)
{
    std::string result;
    result.reserve(text.size());
    while (auto scalar = detail::next_utf8(text, encoding_errors::replace)) {
        auto byte = detail::cp437_byte(*scalar);
        if (!byte)
            byte = replacement;
        if (byte)
            result.push_back(static_cast<char>(*byte));
    }
    return result;
}

inline std::string fit_text(std::string_view text, std::size_t cells, unsigned char replacement)
{
    std::string bytes(text);
    if (std::all_of(bytes.begin(), bytes.end(), [](unsigned char ch) { return ch < 128; }))
        bytes.resize(od_fit_text(bytes.data(), bytes.size(), cells));
    else
        bytes.resize(od_fit_utf8(bytes.data(), bytes.size(), cells, replacement));
    return to_utf8(bytes, encoding::cp437);
}

inline std::string fit_text(std::string_view text, std::size_t cells)
{
    return fit_text(text, cells, 0);
}

} // namespace opendoors
#endif
