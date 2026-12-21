#ifndef OPENDOORS_TEXT_HPP
#define OPENDOORS_TEXT_HPP

#include "detail/text.hpp"

namespace opendoors {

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

} // namespace opendoors
#endif
