#ifndef OPENDOORS_DETAIL_DISPLAY_HPP
#define OPENDOORS_DETAIL_DISPLAY_HPP

#include <limits>

namespace opendoors::detail {

inline INT byte_count(std::size_t size)
{
    if (size > static_cast<std::size_t>(std::numeric_limits<INT>::max()))
        throw error(errc::invalid_argument, "buffer length");
    return static_cast<INT>(size);
}

inline INT coordinate(int index)
{
    if (index < 0 || index >= 65535)
        throw error(errc::invalid_argument, "screen coordinate");
    return index + 1;
}

inline DWORD snapshot_size(const session& native)
{
    DWORD size{};
    native.checked("screen size", [&] {
        size = od_save_screen_size();
        return size != 0;
    });
    return size;
}

} // namespace opendoors::detail

namespace opendoors {

inline bool door::supports_color() const
{
    return native_.call([](auto&) { return od_supports_color() != 0; });
}

inline bool door::supports_cursor() const
{
    return native_.call([](auto&) { return od_supports_cursor() != 0; });
}

inline void door::print_batch(std::span<const literal_run> runs)
{
    native_.check_active();
    auto count = detail::byte_count(runs.size());
    std::vector<std::string> bytes;
    std::vector<tODLiteralRun> batch;
    bytes.reserve(runs.size());
    batch.reserve(runs.size());
    for (auto run : runs) {
        auto& data = bytes.emplace_back(detail::encode(run.text, native_.policy));
        batch.push_back({data.data(), detail::byte_count(data.size()), run.attribute});
    }
    native_.checked("literal batch", [&] { return od_print_batch(batch.data(), count); });
}

inline void door::print_literal(std::string_view text, color foreground, color background)
{
    native_.check_active();
    if (int(foreground) > 15 || int(background) > 15)
        throw error(errc::invalid_argument, "color");
    auto bytes = detail::encode(text, native_.policy);
    auto size = detail::byte_count(bytes.size());
    native_.call([&](auto&) {
        od_write_literal(bytes.data(), size, int(foreground) | (int(background) << 4));
    });
}

inline void door::print(std::string_view text)
{
    native_.check_active();
    write_encoded(detail::encode(text, native_.policy));
}

inline void door::println(std::string_view text)
{
    native_.check_active();
    auto bytes = detail::encode(text, native_.policy);
    bytes += "\r\n";
    write_encoded(bytes);
}

inline void door::finish_page(pager& page)
{
    tODPager p{page.rows, page.lines, static_cast<BYTE>(page.after_cr)};
    if (!native_.call([&](auto&) { return od_finish_page(&p); }))
        throw error(errc::session_ended, "pager");
    page.after_cr = false;
}

inline std::size_t door::page_chunk(pager& page, std::string_view bytes)
{
    tODPager p{page.rows, page.lines, static_cast<BYTE>(page.after_cr)};
    auto size = detail::byte_count(bytes.size());
    auto n = native_.call([&](auto&) { return od_page_chunk(&p, bytes.data(), size); });
    if (n < 0)
        throw error(errc::session_ended, "pager");
    page.lines = p.lines;
    page.after_cr = p.after_cr != 0;
    return static_cast<std::size_t>(n);
}

inline void door::write_encoded(std::string_view bytes, destination to)
{
    native_.check_active();
    if (to == destination::local || (to == destination::remote && detail::local(native_)))
        throw error(errc::unsupported, "counted display destination");
    auto size = detail::byte_count(bytes.size());
    if (size)
        native_.call([&](auto&) { od_disp(bytes.data(), size, to == destination::both); });
}

inline void door::write_emulated(std::string_view bytes, destination to)
{
    native_.check_active();
    if (to == destination::remote)
        throw error(errc::unsupported, "emulated display destination");
    detail::byte_count(bytes.size());
    if (bytes.find('\0') != bytes.npos)
        throw error(errc::invalid_argument, "embedded NUL in emulation stream");
    std::string stream(bytes);
    native_.call([&](auto&) { od_disp_emu(stream.c_str(), to == destination::both); });
}

inline void door::send_file(std::string_view path)
{
    detail::check_path(path);
    std::string name(path);
    native_.checked("display file", [&] { return od_send_file(name.c_str()); });
}

inline void door::set_color(color foreground, color background)
{
    native_.checked("color", [&] { od_set_color(int(foreground), int(background)); });
}

inline void door::set_attribute(unsigned char attribute)
{
    native_.checked("attribute", [&] { od_set_attrib(attribute); });
}

inline void door::clear_screen()
{
    native_.checked("clear screen", [] { od_clr_scr(); });
}

inline void door::clear_line()
{
    native_.checked("clear line", [] { od_clr_line(); });
}

inline void door::set_cursor(int row, int column)
{
    auto y = detail::coordinate(row);
    auto x = detail::coordinate(column);
    native_.checked("set cursor", [&] { od_set_cursor(y, x); });
}

inline bool door::try_set_cursor(int row, int column)
{
    auto y = detail::coordinate(row);
    auto x = detail::coordinate(column);
    bool placed{};
    native_.checked("try set cursor", [&] { placed = od_try_set_cursor(y, x) != 0; });
    return placed;
}

inline position door::cursor() const
{
    INT row{}, column{};
    native_.checked("get cursor", [&] { od_get_cursor(&row, &column); });
    if (row < 1 || column < 1)
        throw error(errc::invalid_argument, "native cursor position");
    return {row - 1, column - 1};
}

inline screen_cell door::cell(int row, int column) const
{
    auto y = detail::coordinate(row);
    auto x = detail::coordinate(column);
    unsigned char bytes[2]{};
    native_.checked("screen cell", [&] { return od_gettext(x, y, x, y, bytes); });
    return {detail::character(bytes[0]), bytes[1]};
}

inline void door::draw_box(rect area)
{
    auto [left, top, right, bottom] = area;
    if (left < 0 || top < 0 || left >= right || top >= bottom || right >= 80 || bottom >= 25)
        throw error(errc::invalid_argument, "box");
    // The V6 box limits can exceed the current window.
    cell(bottom, right);
    native_.checked("box", [&] {
        return od_draw_box(BYTE(left + 1), BYTE(top + 1), BYTE(right + 1), BYTE(bottom + 1));
    });
}

inline void door::scroll(rect area, int distance)
{
    scroll(area, distance, scroll_mode::clear);
}

inline void door::scroll(rect area, int distance, scroll_mode mode)
{
    auto [left, top, right, bottom] = area;
    if (left > right || top > bottom)
        throw error(errc::invalid_argument, "scroll rectangle");
    auto x1 = detail::coordinate(left), x2 = detail::coordinate(right);
    auto y1 = detail::coordinate(top), y2 = detail::coordinate(bottom);
    int height = bottom - top + 1;
    native_.checked("scroll", [&] {
        return od_scroll(x1, y1, x2, y2, std::clamp(distance, -height, height),
                         mode == scroll_mode::preserve ? SCROLL_NO_CLEAR : SCROLL_NORMAL);
    });
}

inline screen_snapshot door::save_screen() const
{
    auto size = detail::snapshot_size(native_);
    screen_snapshot saved(this, terminal(), size);
    native_.checked("save screen", [&] { return od_save_screen_ex(saved.bytes_.data(), size); });
    return saved;
}

inline void door::restore_screen(const screen_snapshot& saved)
{
    auto t = terminal();
    if (saved.owner_ != this || saved.columns_ != t.columns || saved.rows_ != t.rows ||
        saved.bytes_.size() != detail::snapshot_size(native_))
        throw error(errc::invalid_argument, "incompatible screen snapshot");
    native_.checked("restore screen", [&] {
        return od_restore_screen_ex(saved.bytes_.data(), static_cast<DWORD>(saved.bytes_.size()));
    });
}

} // namespace opendoors
#endif
