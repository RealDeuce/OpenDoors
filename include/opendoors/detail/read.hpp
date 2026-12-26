#ifndef OPENDOORS_DETAIL_READ_HPP
#define OPENDOORS_DETAIL_READ_HPP

namespace opendoors {

inline event door::read_event()
{
    auto next = input_.read(native_, std::nullopt);
    if (!next)
        throw error(errc::session_ended, "blocking input ended");
    return *next;
}

inline bool door::key_pending() const
{
    return native_.call([](auto&) { return od_key_pending() != 0; }) || input_.replay.has_value();
}

inline void door::clear_input()
{
    native_.checked("clear input", [] { od_clear_keybuffer(); });
    input_ = {};
    od_set_input_pending(FALSE);
}

inline void door::sleep(duration delay)
{
    using clock = std::chrono::steady_clock;
    auto end = clock::now() + std::chrono::milliseconds(detail::milliseconds(delay));
    do {
        auto left = std::max(end - clock::now(), clock::duration::zero());
        auto slice = std::min<tODMilliSec>(50, detail::milliseconds(left));
        native_.call([&](auto&) { od_sleep(slice); });
        poll();
    } while (clock::now() < end);
}

inline void door::reset_inactivity()
{
    native_.checked("reset inactivity", [] { return od_reset_inactivity(); });
}

inline tODReadOptions door::prepare_read(read_options options)
{
    require_idle();
    tODReadOptions o{};
    o.mask = options.mask;
    o.cancel = options.cancel;
    if (options.echo) o.flags |= OD_READ_ECHO;
    if (options.newline) o.flags |= OD_READ_NEWLINE;
    if (options.no_edit) o.flags |= OD_READ_NO_EDIT;
    if (options.deadline) {
        auto end = detail::absolute_wait(*options.deadline);
        o.flags |= OD_READ_DEADLINE;
        o.seconds = end.seconds;
        o.milliseconds = end.fraction;
    }
    if (input_.after_cr[0]) o.flags |= OD_READ_LOCAL_CR;
    if (input_.after_cr[1]) o.flags |= OD_READ_REMOTE_CR;
    return o;
}

inline bool door::completed_read(int status)
{
    if (status == OD_READ_ERROR)
        throw error(errc::invalid_argument, "prompt");
    input_.after_cr = {};
    if (status == OD_READ_TIMEOUT) throw error(errc::timeout, "prompt");
    if (status == OD_READ_INVALID) throw error(errc::invalid_input, "prompt");
    return status != OD_READ_CANCELLED;
}

inline char32_t door::pause(std::string_view message, bool enter_only, read_options options)
{
    return pause(message, enter_only, options, true);
}

inline char32_t door::pause(std::string_view message, bool enter_only, read_options options,
    bool newline, std::optional<unsigned char> attribute)
{
    auto o = prepare_read(options);
    if (!newline) o.flags |= OD_PAUSE_INLINE;
    if (attribute) {
        o.flags |= OD_PAUSE_ATTRIBUTE;
        o.mask = *attribute;
    }
    auto prompt = detail::encode(message, native_.policy);
    if (prompt.find('\0') != std::string::npos)
        throw error(errc::invalid_argument, "pause prompt");
    DWORD key{};
    completed_read(native_.call([&](auto& c) {
        od_set_input_utf8(c.od_cp437_to_utf8_out);
        auto rc = od_pause(&key, prompt.empty() ? nullptr : prompt.c_str(), enter_only, &o);
        od_set_input_utf8(false);
        return rc;
    }));
    return key;
}

inline std::optional<std::pair<std::uint32_t, bool>> door::select_page(
    std::span<const std::string_view> items, const choice_page& page, read_options options)
{
    if (items.empty() || items.size() > 9)
        throw error(errc::invalid_argument, "page count");
    auto o = prepare_read(options);
    auto encode = [&](std::string_view text) {
        auto bytes = detail::encode(text, native_.policy);
        if (bytes.find('\0') != std::string::npos)
            throw error(errc::invalid_argument, "page text");
        return bytes;
    };
    auto prev = encode(page.previous), next = encode(page.next), quit = encode(page.quit);
    tODChoicePage p{page.first, page.total, page.size, page.label_attribute,
        page.prompt_attribute, prev.c_str(), next.c_str(), quit.c_str()};
    std::string labels[9];
    const char* pointers[9];
    for (std::size_t i = 0; i < items.size(); ++i) {
        labels[i] = encode(items[i]);
        pointers[i] = labels[i].c_str();
    }
    DWORD index{};
    auto status = native_.call([&](auto& c) {
        od_set_input_utf8(c.od_cp437_to_utf8_out);
        auto rc = od_select_page(&index, pointers, static_cast<WORD>(items.size()), &p, &o);
        od_set_input_utf8(false);
        return rc;
    });
    if (!completed_read(status)) return {};
    return std::pair{std::uint32_t(index), status == OD_READ_OK};
}

inline std::optional<std::size_t> door::select(std::span<const std::string_view> items,
    std::size_t page_size, read_options options)
{
    auto o = prepare_read(options);
    if (items.empty() || items.size() > 65535 || page_size < 1 || page_size > 9)
        throw error(errc::invalid_argument, "selection size");
    std::vector<std::string> labels;
    labels.reserve(items.size());
    std::vector<const char*> pointers;
    for (auto item : items) {
        auto& label = labels.emplace_back(detail::encode(item, native_.policy));
        if (label.find('\0') != std::string::npos)
            throw error(errc::invalid_argument, "selection label");
        pointers.push_back(label.c_str());
    }
    WORD index{};
    auto status = native_.call([&](auto& c) {
        od_set_input_utf8(c.od_cp437_to_utf8_out);
        auto rc = od_select(&index, pointers.data(), static_cast<WORD>(items.size()),
                            static_cast<WORD>(page_size), &o);
        od_set_input_utf8(false);
        return rc;
    });
    if (!completed_read(status)) return {};
    return index;
}

inline std::optional<std::int32_t> door::read_int(std::int32_t minimum, std::int32_t maximum,
    std::optional<std::int32_t> fallback, std::optional<std::string_view> invalid, read_options options)
{
    return read_int_styled(minimum, maximum, fallback, invalid, -1, options);
}

inline std::optional<std::int32_t> door::read_int_styled(std::int32_t minimum, std::int32_t maximum,
    std::optional<std::int32_t> fallback, std::optional<std::string_view> invalid,
    int attribute, read_options options)
{
    auto o = prepare_read(options);
    if (fallback) {
        o.flags |= OD_READ_DEFAULT;
        o.default_value = *fallback;
    }
    auto message = invalid ? detail::encode(*invalid, native_.policy) : std::string{};
    if (message.find('\0') != std::string::npos)
        throw error(errc::invalid_argument, "retry message");
    INT32 value{};
    auto status = native_.call([&](auto& c) {
        od_set_input_utf8(c.od_cp437_to_utf8_out);
        auto text = invalid ? message.c_str() : nullptr;
        auto rc = attribute == -1 ? od_read_integer(&value, minimum, maximum, text, &o)
                                  : od_read_integer_styled(&value, minimum, maximum, text, &o, attribute);
        od_set_input_utf8(false);
        return rc;
    });
    if (!completed_read(status)) return {};
    return value;
}

inline std::optional<std::string> door::prompt(std::size_t capacity, const char* choices, bool utf8,
                                                std::optional<char> fallback, read_options options, WORD flags)
{
    auto o = prepare_read(options);
    o.flags |= flags;
    if (!capacity || capacity > 65534)
        throw error(errc::invalid_argument, "prompt capacity");
    if (utf8) o.flags |= OD_READ_UTF8;
    if (fallback) {
        o.flags |= OD_READ_DEFAULT;
        o.default_value = *fallback;
    }
    std::string result(capacity + 1, '\0');
    auto status = native_.call([&](auto& c) {
        od_set_input_utf8(c.od_cp437_to_utf8_out);
        auto rc = od_read_prompt(result.data(), static_cast<WORD>(result.size()), choices, &o);
        od_set_input_utf8(false);
        return rc;
    });
    if (!completed_read(status)) return {};
    result.resize(result.find('\0'));
    return result;
}

inline std::optional<std::string> door::read_line_with(std::size_t capacity, read_options options)
{
    return prompt(capacity, nullptr, true, {}, options);
}

inline std::optional<std::string> door::read_cp437(std::size_t capacity, read_options options)
{
    return prompt(capacity, nullptr, false, {}, options);
}

inline std::optional<char32_t> door::read_char(read_options options)
{
    return read_char(options, char_policy::printable);
}

inline std::optional<std::string> door::read_line_with(std::size_t capacity, read_options options, line_policy policy)
{
    return prompt(capacity, nullptr, true, {}, options, policy == line_policy::discard ? OD_READ_DISCARD : 0);
}

inline std::optional<std::string> door::read_cp437(std::size_t capacity, read_options options, line_policy policy)
{
    return prompt(capacity, nullptr, false, {}, options, policy == line_policy::discard ? OD_READ_DISCARD : 0);
}

inline std::optional<char32_t> door::read_char(read_options options, char_policy policy)
{
    WORD flags = 0;
    if (policy == char_policy::controls || policy == char_policy::cp437_controls)
        flags |= OD_READ_CONTROLS;
    if (policy == char_policy::cp437 || policy == char_policy::cp437_controls)
        flags |= OD_READ_CP437_ONLY;
    auto text = prompt(4, "", true, {}, options, flags);
    if (!text) return {};
    std::string_view view(*text);
    return detail::next_utf8(view, encoding_errors::strict);
}

inline std::optional<char> door::answer_with(std::string_view choices, std::optional<char> fallback,
                                             read_options options)
{
    if (choices.empty() || choices.find('\0') != std::string_view::npos)
        throw error(errc::invalid_argument, "choices");
    auto answer = prompt(1, std::string(choices).c_str(), false, fallback, options);
    if (!answer) return {};
    return answer->front();
}

inline std::string door::read_line(std::size_t capacity)
{
    if (!capacity || capacity > 65534)
        throw error(errc::invalid_argument, "line capacity");
    const bool utf8 = terminal().charset == encoding::utf8;
    std::string line;
    std::size_t used = 0;
    for (;;) {
        auto [k, source] = read_event();
        auto ch = std::get_if<char32_t>(&k);
        if (ch && (*ch == U'\r' || *ch == U'\n')) {
            if (*ch == U'\r')
                input_.after_cr[static_cast<unsigned>(source)] = 1;
            println();
            return line;
        }
        if ((ch && (*ch == U'\b' || *ch == 127)) || k == key(extended_key::del)) {
            if (!line.empty()) {
                auto start = line.size() - 1;
                while (start && (line[start] & 0xc0) == 0x80)
                    --start;
                used -= utf8 ? line.size() - start : 1;
                line.resize(start);
                print("\b \b");
            }
        } else if (ch && *ch >= 32 && (*ch < 127 || *ch >= 160)) {
            std::string text;
            detail::append_utf8(text, *ch);
            auto width = utf8 ? text.size() : 1;
            if (used + width <= capacity) {
                print(text);
                used += width;
                line += text;
            }
        }
    }
}

inline char door::answer(std::string_view choices)
{
    if (choices.empty() || !std::all_of(choices.begin(), choices.end(),
            [](unsigned char b) { return b >= 32 && b <= 126; }))
        throw error(errc::invalid_argument, "answer choices");
    auto fold = [](char32_t c) { return c >= U'A' && c <= U'Z' ? c + 32 : c; };
    for (;;) {
        auto k = read_key();
        if (auto ch = std::get_if<char32_t>(&k))
            for (char choice : choices)
                if (fold(choice) == fold(*ch))
                    return choice;
    }
}

} // namespace opendoors
#endif
