#ifndef OPENDOORS_DOOR_HPP
#define OPENDOORS_DOOR_HPP

#include "detail/input.hpp"
#include <exception>
#include <system_error>
#include <memory>
#include <functional>
#include <initializer_list>
#include <type_traits>
#include <utility>
#include <span>
#include <version>
#if defined(__cpp_lib_format) && __cpp_lib_format >= 202106L
#include <format>
#endif

namespace opendoors {

// Available before session startup, including during launcher inspection.
inline std::optional<std::pair<unsigned short, unsigned short>> physical_size()
{
    WORD w{}, h{};
    if (!od_physical_size(&w, &h)) return {};
    return std::pair{w, h};
}

// Embed in application help without starting or configuring a session.
inline constexpr std::string_view launcher_usage =
    "[-l|--local] [-d|--drop PATH] [-n|--node NUMBER] [-t|--time MINUTES] [--silent] "
    "[--username NAME] [--time-left MINUTES] [--security LEVEL] [--location CITY] "
    "[--columns COUNT] [--rows COUNT] [--graphics off|ansi|avatar|rip] [--bbs-name NAME] "
    "[--handle ID | --socket ID] [--cp437-utf8] [--telnet-binary none|rx|tx|both] [-h|--help]";

enum class time_source {
    unlimited = OD_TIME_UNLIMITED, bbs = OD_TIME_BBS, startup = OD_TIME_STARTUP,
    host = OD_TIME_HOST, door = OD_TIME_DOOR
};
struct launch_info {
    drop_format format;
    bool local;
    std::string source_id, source_number;
    bool has_source_key;
};

struct time_budget {
    std::chrono::seconds remaining;
    time_source source;
};

struct pager {
    std::uint16_t rows{}, lines{};
    bool after_cr{};
};

class cleanup_error : public error {
    std::exception_ptr application_, cleanup_;

public:
    cleanup_error(std::exception_ptr application, std::exception_ptr cleanup)
        : error(errc::cleanup, "operation and cleanup both failed"),
          application_(application), cleanup_(cleanup) {}

    std::exception_ptr application() const noexcept { return application_; }
    std::exception_ptr cleanup() const noexcept { return cleanup_; }
};

namespace detail {

template<class F, class Cleanup>
auto scoped(F&& work, Cleanup cleanup)
{
    bool cleaning = false;
    try {
        if constexpr (std::is_void_v<std::invoke_result_t<F>>) {
            std::invoke(std::forward<F>(work));
            cleaning = true;
            cleanup();
        } else {
            auto result = std::invoke(std::forward<F>(work));
            cleaning = true;
            cleanup();
            return result;
        }
    } catch (...) {
        if (cleaning)
            throw;
        auto primary = std::current_exception();
        try { cleanup(); }
        catch (...) { throw cleanup_error(primary, std::current_exception()); }
        throw;
    }
}

} // namespace detail

class window;
class bitmap;
class output_guard;
class reservation;
class door_builder;

class door {
    friend class door_builder;
    detail::session native_;
    detail::decoder input_;
    friend class output_guard;
    std::size_t suppression_depth_{};
    bool previous_output_{};

    void require_idle();
    tODReadOptions prepare_read(read_options options);
    bool completed_read(int status);
    std::optional<std::string> prompt(std::size_t capacity, const char* choices, bool utf8,
                                      std::optional<char> fallback, read_options options, WORD flags = 0);
    std::optional<byte_event> byte_input(detail::wait limit, input_mode mode);

    explicit door(const detail::setup& cfg, const tODCaller* record = nullptr) : native_(cfg, record)
    {
        if (cfg.inactivity)
            set_inactivity(*cfg.inactivity);
        for (const auto& apply : cfg.live)
            native_.call(apply);
        if (native_.logging)
            native_.checked("open log", [] { return od_log_open(); });
    }

public:
    static door_builder builder();
    door(const door&) = delete;
    door& operator=(const door&) = delete;
    door(door&&) = delete;
    door& operator=(door&&) = delete;
    ~door() noexcept = default;

    user_info user() const { return detail::user(native_); }
    system_info system() const { return detail::system(native_); }
    std::optional<std::pair<unsigned short, unsigned short>> physical_size() const
    {
        native_.check_active();
        return opendoors::physical_size();
    }
    std::pair<std::uint32_t, std::uint32_t> screen_generation() const
    {
        return native_.call([](auto&) {
            return std::pair{od_screen_generation(false), od_screen_generation(true)};
        });
    }
    terminal_geometry geometry() const { return detail::geometry(native_); }
    terminal_info terminal() const { return detail::terminal(native_); }
#ifdef ODPLAT_NIX
    static void notify_hangup() noexcept { od_notify_hangup(); }
#endif
    opendoors::connection connection() const { return detail::carrier(native_); }
    time_balance time_remaining() const { return detail::remaining(native_); }
    void set_time_remaining(std::chrono::minutes value) { detail::remaining(native_, value); }
    inactivity_policy inactivity() const { return detail::inactivity(native_); }
    void set_inactivity(inactivity_policy value) { detail::inactivity(native_, value); }

    template<class Tag>
    auto get(Tag) const
    {
        return native_.call([&](const auto& c) {
            if constexpr (std::is_same_v<Tag, std::remove_const_t<decltype(fields::info_path)>>) {
                auto size = od_get_dropfile_path(nullptr, 0);
                std::string path(size, '\0');
                if (!size || od_get_dropfile_path(path.data(), size) != size)
                    throw error(errc::native, "drop file", int(c.od_error));
                path.pop_back();
                return path;
            } else
                return detail::read_setting<Tag>(c, native_.policy);
        });
    }

    template<class Tag, class V>
        requires (Tag::permissions == detail::access::both || Tag::permissions == detail::access::live)
    void set(Tag tag, const V& value)
    {
        native_.call([&](auto& c) {
            detail::store_field<Tag>(c, detail::replacement(tag, value,
                detail::setting_encoding<Tag>(c), native_.policy));
        });
    }

    bool local_display_is_tty() const;
    bool eight_bit() const;
    void set_eight_bit(bool enabled);
    void set_dtr(bool raised);
    terminal_info autodetect();
    bool set_unsolicited_output(bool enabled);

    void print_markup(std::string_view text);
    unsigned char parse_color(std::string_view description) const;
    void repeat(char32_t character, std::size_t count);
    void put_byte(char byte);
    void emulate_byte(char byte);
    void send_file_section(std::string_view path, std::string_view section);
    void list_files(std::string_view path = {});
    std::vector<screen_cell> read_cells(rect area) const;
    void write_cells(rect area, std::span<const screen_cell> cells);
    void scroll(rect area, int distance, scroll_mode mode);
    std::size_t screen_snapshot_size() const;
    local_screen save_local_screen() const;
    void restore_local_screen(const local_screen& saved);
    [[nodiscard]] window open_window(rect area, std::string_view title = {}, window_style style = {});
    [[nodiscard]] bitmap open_bitmap(bitmap_mode mode);
    popup_result popup_menu(position at, std::string_view title, std::string_view items,
                            popup_options options = {});
    void dismiss_popup(int level = 0);

    std::chrono::milliseconds elapsed() const;
    std::optional<event> read_event_until(std::chrono::milliseconds deadline)
    {
        return input_.read(native_, detail::absolute_wait(deadline));
    }
    std::optional<byte_event> read_byte_event(std::optional<duration> timeout = {},
                                              input_mode mode = input_mode::translated);
    std::optional<byte_event> read_byte_event_until(std::chrono::milliseconds deadline,
                                                    input_mode mode = input_mode::translated);
    char key_byte(bool wait = true);
    char answer_byte(std::string_view choices);
    std::string input_bytes(std::size_t capacity, unsigned char low = 32, unsigned char high = 255);
    edit_result edit_field(position at, std::string_view format, std::string_view initial = {},
                           field_options options = {});
    std::string edit_multiline(std::string_view initial = {}, multiline_options options = {});

    void chat();
    void open_log(std::string_view path);
    std::optional<char> menu_bytes(std::string_view path, std::string_view choices, bool wait = true);
    [[nodiscard]] reservation request_reservation(std::string_view name);
    void run_command(std::string_view command);
    int spawn(std::string_view path, const std::vector<std::string>& args,
              std::optional<std::vector<std::string>> environment = {},
              child_mode mode = child_mode::wait);
    void set_personality(std::string_view name);
    void set_status_line(status_line line);

    bool supports_color() const;
    bool supports_cursor() const;
    canvas_capabilities capabilities(canvas& frame, destination target, canvas_mode mode = {});
    void present(canvas& frame, destination target, canvas_mode mode = {});
    void present(canvas& frame, destination target, canvas_mode mode,
                 canvas_origin origin);
    void print_batch(std::span<const literal_run> runs);
    void print_literal(std::string_view text, color foreground, color background = color::black);
    void print(std::string_view text);
    void println(std::string_view text = {});
#if defined(__cpp_lib_format) && __cpp_lib_format >= 202106L
    // One argument always means literal text, including any braces.
    template<class... Args> requires (sizeof...(Args) > 0)
    void print(std::format_string<Args...> fmt, Args&&... args)
    {
        print(std::format(fmt, std::forward<Args>(args)...));
    }

    template<class... Args> requires (sizeof...(Args) > 0)
    void println(std::format_string<Args...> fmt, Args&&... args)
    {
        println(std::format(fmt, std::forward<Args>(args)...));
    }
#endif
    void finish_page(pager& page);
    std::size_t page_chunk(pager& page, std::string_view bytes);
    void write_encoded(std::string_view bytes, destination to = destination::both);
    void write_emulated(std::string_view bytes, destination to = destination::both);
    void send_file(std::string_view path);
    void set_color(color foreground, color background);
    void set_attribute(unsigned char attribute);
    void clear_screen();
    void clear_line();
    void set_cursor(int row, int column);
    bool try_set_cursor(int row, int column);
    position cursor() const;
    screen_cell cell(int row, int column) const;
    void draw_box(rect area);
    void scroll(rect area, int distance);
    screen_snapshot save_screen() const;
    void restore_screen(const screen_snapshot& saved);

    event read_event();
    key read_key() { return read_event().value; }
    std::optional<event> read_event_for(duration timeout) { return input_.read(native_, timeout); }
    std::optional<timed_input> poll_input()
    {
        detail::wait limit{};
        std::chrono::milliseconds arrival{};
        limit.arrival = &arrival;
        auto e = input_.read(native_, limit);
        if (!e) return {};
        return timed_input{*e, arrival};
    }
    std::optional<event> poll_event() { return read_event_for(duration::zero()); }
    bool key_pending() const;
    void clear_input();
    void sleep(duration delay);
    void reset_inactivity();
    std::string read_line(std::size_t capacity);
    std::optional<std::string> read_line_with(std::size_t capacity, read_options options = {});
    std::optional<std::string> read_cp437(std::size_t capacity, read_options options = {});
    char32_t pause(std::string_view message, bool enter_only, read_options options,
        bool newline, std::optional<unsigned char> attribute = {});
    char32_t pause(std::string_view message = {}, bool enter_only = false, read_options options = {});
    std::optional<std::pair<std::uint32_t, bool>> select_page(
        std::span<const std::string_view> items, const choice_page& page, read_options options = {});
    std::optional<std::size_t> select(std::span<const std::string_view> items,
        std::size_t page_size = 9, read_options options = {});
    std::optional<std::int32_t> read_int(std::int32_t minimum, std::int32_t maximum,
        std::optional<std::int32_t> fallback = {}, std::optional<std::string_view> invalid = {},
        read_options options = {});
    std::optional<std::int32_t> read_int_styled(std::int32_t minimum, std::int32_t maximum,
        std::optional<std::int32_t> fallback, std::optional<std::string_view> invalid,
        int attribute, read_options options = {});
    std::optional<char32_t> read_char(read_options options = {});
    std::optional<std::string> read_line_with(std::size_t capacity, read_options options, line_policy policy);
    std::optional<std::string> read_cp437(std::size_t capacity, read_options options, line_policy policy);
    std::optional<char32_t> read_char(read_options options, char_policy policy);
    std::optional<char> answer_with(std::string_view choices, std::optional<char> fallback = {},
                                    read_options options = {});
    char answer(std::string_view choices);

    std::size_t read_raw(std::span<std::byte> data, std::optional<duration> timeout = {});
    std::size_t write_raw(std::span<const std::byte> data, std::optional<duration> timeout = {});
    std::optional<telnet_info> telnet_status() const;
    [[nodiscard]] output_guard suppress_unsolicited_output();

    std::vector<notification> drain_notifications() { return native_.drain(); }
    void log(std::string_view message);
    bool can_page() const;
    void page_sysop();
    std::optional<char> menu(std::string_view path, std::string_view choices);
    [[nodiscard]] reservation reserve(std::string_view name, std::optional<duration> timeout = {});

    void finish() { native_.finish(); }
    void hangup() { native_.hangup(); }
    void finish(int status) { native_.finish(status); }
    void hangup(int status) { native_.hangup(status); }
    // The process-wide copy remains available after finish() or session_ended.
    static std::optional<opendoors::exit_info> exit_info() noexcept
    {
        if (!detail::exit_ready.load())
            return std::nullopt;
        return detail::saved_exit;
    }
    static std::optional<opendoors::writeback_info> writeback_info()
    {
        const char* path{};
        INT issue{}, reason{};
        const auto code = od_get_writeback_info(&path, &issue, &reason);
        if (code < 0) return std::nullopt;
        return opendoors::writeback_info{code, static_cast<writeback_issue>(issue),
                                         path ? path : "", reason};
    }
    static std::optional<int> writeback_error() noexcept
    {
        const int code = od_get_writeback_error();
        if (code < 0) return std::nullopt;
        return code;
    }
    void set_door_time_limit(std::chrono::seconds limit, std::chrono::seconds warning = {})
    {
        if (limit.count() < 0 || limit.count() > std::numeric_limits<DWORD>::max()
            || warning.count() < 0 || warning.count() > std::numeric_limits<DWORD>::max())
            throw error(errc::invalid_argument, "door time limit");
        native_.checked("door time limit", [limit, warning] {
            return od_set_door_time_limit(static_cast<DWORD>(limit.count()),
                                          static_cast<DWORD>(warning.count()));
        });
    }
    void set_door_deadline(std::chrono::milliseconds deadline, std::chrono::seconds warning = {})
    {
        const auto end = detail::absolute_wait(deadline);
        if (warning.count() < 0 || warning.count() > std::numeric_limits<DWORD>::max())
            throw error(errc::invalid_argument, "door warning");
        native_.checked("door deadline", [end, warning] {
            return od_set_door_deadline(end.seconds, end.fraction, static_cast<DWORD>(warning.count()));
        });
    }
    void clear_door_deadline()
    {
        native_.checked("clear deadline", [] { return od_clear_door_deadline(); });
    }
    void set_door_messages(std::optional<std::string_view> warning = {},
                           std::optional<std::string_view> expiry = {})
    {
        auto encode = [](std::optional<std::string_view> value) {
            auto text = detail::encode(value.value_or(""), encoding_errors::strict);
            if (text.size() > 255 || text.find('\0') != std::string::npos)
                throw error(errc::invalid_argument, "door message");
            return text;
        };
        auto w = encode(warning), e = encode(expiry);
        native_.checked("door messages", [&] {
            return od_set_door_messages(warning ? w.c_str() : nullptr, expiry ? e.c_str() : nullptr);
        });
    }
    opendoors::launch_info launch_info() const
    {
        BOOL local{}, keyed{};
        const char *id{}, *number{};
        INT format{};
        native_.checked("launch info", [&] {
            format = od_get_launch_info_ex(&local, &id, &number, &keyed);
            return format >= 0;
        });
        return {static_cast<drop_format>(format), local != 0, id, number, keyed != 0};
    }
    std::pair<time_budget, duration> sample_time() const
    {
        DWORD seconds{}, now{};
        WORD ms{};
        INT source{};
        native_.checked("sample time", [&] {
            source = od_sample_time(&seconds, &now, &ms);
            return source != OD_TIME_ERROR;
        });
        return {{std::chrono::seconds(seconds), static_cast<time_source>(source)},
                std::chrono::seconds(now) + duration(ms)};
    }
    time_budget effective_time() const
    {
        DWORD seconds{};
        INT source{};
        native_.checked("effective time", [&] {
            source = od_effective_time(&seconds);
            return source != OD_TIME_ERROR;
        });
        return {std::chrono::seconds(seconds), static_cast<time_source>(source)};
    }
    void set_silent(bool silent)
    {
        native_.checked("silent mode", [silent] { return od_set_silent(silent); });
    }
    void poll() { native_.call([](auto&) { od_kernel(); }); }
};

// Unspecified fields inherit lower-priority settings. A supplied connection
// replaces the entire transport selection, including any Telnet mode.
struct launch_overrides {
    std::optional<std::string> username, location, bbs_name, drop;
    std::optional<int> node, security;
    std::optional<std::chrono::minutes> time_left, max_time;
    std::optional<graphics_mode> graphics;
    std::optional<bool> silent;
    std::optional<encoding> charset;
    std::optional<telnet_binary> fallback;
    std::optional<DWORD_PTR> handle, socket;
    bool local{};
    std::optional<int> columns, rows;
};

enum class drop_issue {
    missing = OD_DROP_MISSING, ambiguous = OD_DROP_AMBIGUOUS,
    mismatch = OD_DROP_MISMATCH, invalid = OD_DROP_INVALID, io = OD_DROP_IO
};

class drop_error : public error {
    drop_issue issue_;
    std::string path_;
    std::error_code system_;
public:
    drop_error(drop_issue issue, std::string_view detail, std::string path = {}, int reason = 0)
        : error(issue == drop_issue::io || issue == drop_issue::missing
                    ? errc::native : errc::invalid_argument, detail),
          issue_(issue), path_(std::move(path)), system_(reason, std::generic_category()) {}
    drop_issue kind() const noexcept { return issue_; }
    const std::string& path() const noexcept { return path_; }
    std::error_code system_error() const noexcept { return system_; }
};

// Optional fields retain zero and empty strings separately from absence.
struct drop_options {
    bool allow_blank_account = false;
};

enum class drop_transport {
    unknown = OD_TRANSPORT_UNKNOWN,
    local = OD_TRANSPORT_LOCAL,
    stdio = OD_TRANSPORT_STDIO,
    serial = OD_TRANSPORT_SERIAL,
    winserial = OD_TRANSPORT_WINSERIAL,
    socket = OD_TRANSPORT_SOCKET,
    telnet = OD_TRANSPORT_TELNET,
    handle = OD_TRANSPORT_HANDLE,
    uart = OD_TRANSPORT_UART,
    fossil = OD_TRANSPORT_FOSSIL
};

struct drop_source {
    const drop_format format;
    const encoding charset;
    const std::string path, name, alias, id, number, node, connection, endpoint;
    const std::optional<std::string> minutes, seconds, deadline, baud, locked_baud,
        port, security, columns, rows, bbs_name, location;
    const std::optional<bool> ansi, avatar, rip, local_display;
};

// Independent of session ownership. Decoded strings are UTF-8. The
// original bytes and launch settings stay alive across copies.
class drop_record {
    friend class door_builder;
    struct snapshot {
        std::shared_ptr<const tODCaller> native;
        const drop_format format;
        const encoding charset;
        const std::string path, name, alias, id, number, node, connection, endpoint;
        const std::string name_bytes, alias_bytes;
        explicit snapshot(std::shared_ptr<const tODCaller> raw)
            : native(raw), format(static_cast<drop_format>(raw->format)),
              charset(raw->utf8 ? encoding::utf8 : encoding::cp437), path(raw->path),
              name(detail::decode(raw->name, charset, encoding_errors::strict)),
              alias(detail::decode(raw->alias, charset, encoding_errors::strict)),
              id(raw->id), number(raw->number), node(raw->node), connection(raw->connection),
              endpoint(detail::decode(raw->endpoint, charset, encoding_errors::strict)),
              name_bytes(raw->name), alias_bytes(raw->alias) {}
    };
    std::shared_ptr<const snapshot> record_;

    const snapshot& saved() const
    {
        if (!record_) throw error(errc::invalid_argument, "empty drop record");
        return *record_;
    }

    tODTransport original_transport() const
    {
        tODTransport info{};
        if (!od_get_dropfile_transport(saved().native.get(), &info))
            throw error(errc::invalid_argument, "saved caller");
        return info;
    }

public:
    drop_format format() const { return saved().format; }
    encoding charset() const { return saved().charset; }
    const std::string& path() const & { return saved().path; }
    std::string path() const && { return saved().path; }
    const std::string& name() const & { return saved().name; }
    std::string name() const && { return saved().name; }
    const std::string& alias() const & { return saved().alias; }
    std::string alias() const && { return saved().alias; }
    const std::string& id() const & { return saved().id; }
    std::string id() const && { return saved().id; }
    const std::string& number() const & { return saved().number; }
    std::string number() const && { return saved().number; }
    const std::string& node() const & { return saved().node; }
    std::string node() const && { return saved().node; }
    const std::string& connection() const & { return saved().connection; }
    std::string connection() const && { return saved().connection; }
    const std::string& endpoint() const & { return saved().endpoint; }
    std::string endpoint() const && { return saved().endpoint; }
    const std::string& name_bytes() const & { return saved().name_bytes; }
    std::string name_bytes() const && { return saved().name_bytes; }
    const std::string& alias_bytes() const & { return saved().alias_bytes; }
    std::string alias_bytes() const && { return saved().alias_bytes; }

    explicit drop_record(std::string_view filename, drop_format expected = drop_format::none)
        : drop_record(filename, OD_DROP_DETECT, std::span(&expected, 1), {}) {}

    static drop_record detect(std::string_view path, drop_format expected = drop_format::none)
    {
        return detect(path, expected, {});
    }

    static drop_record detect(std::string_view path, drop_format expected, drop_options options)
    {
        return drop_record(path, OD_DROP_DETECT, std::span(&expected, 1), options);
    }

    static drop_record read(std::string_view path, drop_format format)
    {
        return read(path, format, {});
    }

    static drop_record read(std::string_view path, drop_format format, drop_options options)
    {
        return drop_record(path, OD_DROP_READ, std::span(&format, 1), options);
    }

    static drop_record find(std::string_view directory, std::span<const drop_format> order)
    {
        return find(directory, order, {});
    }

    static drop_record find(std::string_view directory, std::span<const drop_format> order, drop_options options)
    {
        return drop_record(directory, OD_DROP_SEARCH, order, options);
    }

    static drop_record find(std::string_view directory, std::initializer_list<drop_format> order)
    {
        return find(directory, order, {});
    }

    static drop_record find(std::string_view directory, std::initializer_list<drop_format> order, drop_options options)
    {
        return find(directory, std::span(order), options);
    }

    drop_transport transport() const
    {
        return static_cast<drop_transport>(original_transport().method);
    }
    std::optional<std::uintptr_t> handle() const
    {
        auto t = original_transport();
        if (!t.has_handle) return {};
        return t.handle;
    }
    std::optional<std::uint32_t> baud_rate() const
    {
        auto t = original_transport();
        if (!t.has_baud) return {};
        return t.baud;
    }

    drop_source source() const
    {
        tODDropSource s{};
        const auto& r = *saved().native;
        if (!od_get_dropfile_source(&r, &s))
            throw error(errc::invalid_argument, "missing caller");
        auto enc = r.utf8 ? encoding::utf8 : encoding::cp437;
        auto decode = [enc](const char* text) { return detail::decode(text, enc, encoding_errors::strict); };
        auto field = [&](const char* text) -> std::optional<std::string> {
            if (!text) return {};
            return decode(text);
        };
        auto flag = [](INT value) -> std::optional<bool> {
            if (value < 0) return {};
            return value != 0;
        };
        return {static_cast<drop_format>(r.format), enc, r.path, decode(r.name), decode(r.alias),
                r.id, r.number, r.node, r.connection, decode(r.endpoint), field(s.minutes), field(s.seconds),
                field(s.deadline), field(s.baud), field(s.locked_baud), field(s.port), field(s.security),
                field(s.columns), field(s.rows), field(s.bbs_name), field(s.location),
                flag(s.ansi), flag(s.avatar), flag(s.rip), flag(s.local_display)};
    }

private:
    drop_record(std::string_view filename, INT mode, std::span<const drop_format> order,
                drop_options options)
        : drop_record(inspect(filename, mode, order, options)) {}

    static std::shared_ptr<const tODCaller> inspect(std::string_view filename, INT mode,
            std::span<const drop_format> order, drop_options options)
    {
        std::string path(filename);
        try { detail::check_path(path); }
        catch (const error&) { throw drop_error(drop_issue::invalid, "path", path); }
        if (order.empty() || order.size() > 65535)
            throw drop_error(drop_issue::invalid, "format count", path);
        std::vector<INT> formats;
        for (auto item : order) formats.push_back(static_cast<INT>(item));
        std::vector<char> failed(path.size()+16);
        const tODCaller* raw{};
        INT code{}, reason{};
        if (options.allow_blank_account) mode |= OD_DROP_ALLOW_BLANK_ACCOUNT;
        if (auto why = od_inspect_dropfile_detailed(path.c_str(), mode, formats.data(),
                static_cast<WORD>(formats.size()), &raw, &code, failed.data(), failed.size(), &reason))
            throw drop_error(static_cast<drop_issue>(code), why, failed[0] ? failed.data() : path, reason);
        return std::shared_ptr<const tODCaller>(raw, od_free_dropfile);
    }

    explicit drop_record(std::shared_ptr<const tODCaller> raw)
        : record_(std::make_shared<const snapshot>(std::move(raw))) {}
};

class door_builder {
    launch_overrides cli_, explicit_;
    bool local_stdio_{}, skip_companions_{};

    void check_companions(const tODCaller* record, const std::string& path, bool explicit_path) const
    {
        if (skip_companions_ || (!record && path.empty())) return;
        std::vector<char> failed(path.size() + 16);
        INT reason{};
        const auto code = od_check_wildcat(record, path.c_str(), explicit_path,
                                           failed.data(), failed.size(), &reason);
        if (code != OD_DROP_OK)
            throw drop_error(static_cast<drop_issue>(code), "Wildcat companion",
                             failed[0] ? failed.data() : path, reason);
    }

    static void validate_source(const launch_overrides& v)
    {
        if ((v.columns && (*v.columns < 1 || *v.columns > 65535)) ||
            (v.rows && (*v.rows < 1 || *v.rows > 65535)))
            throw error(errc::invalid_argument, "terminal dimensions");
        if (v.graphics && (*v.graphics < graphics_mode::off || *v.graphics > graphics_mode::rip))
            throw error(errc::invalid_argument, "graphics");
        if ((v.local && (v.socket || v.handle || v.drop)) ||
            (v.socket && v.handle))
            throw error(errc::invalid_argument, "conflicting connections");
        if (v.socket || v.handle) {
            auto id = v.socket ? *v.socket : *v.handle;
            if (!id || id == std::numeric_limits<DWORD_PTR>::max())
                throw error(errc::invalid_argument, "communications handle");
#ifdef ODPLAT_NIX
            if (id > std::numeric_limits<int>::max() || (v.handle && id >= 1024))
                throw error(errc::invalid_argument, "Unix descriptor");
#endif
        }
    }

    launch_overrides resolved() const
    {
        validate_source(explicit_);
        auto v = cli_;
        const auto& o = explicit_;
        if (o.local) {
            v.drop.reset();
            v.socket.reset();
            v.handle.reset();
            v.local = true;
        } else if (o.socket || o.handle) {
            v.local = false;
            v.socket = o.socket;
            v.handle = o.handle;
        }
        if (o.username) v.username = o.username;
        if (o.location) v.location = o.location;
        if (o.bbs_name) v.bbs_name = o.bbs_name;
        if (o.security) v.security = o.security;
        if (o.columns) v.columns = o.columns;
        if (o.rows) v.rows = o.rows;
        if (o.time_left) v.time_left = o.time_left;
        if (o.graphics) v.graphics = o.graphics;
        if (o.node) v.node = o.node;
        if (v.node == 0 && (v.socket || v.handle)) v.node = 1;
        if (o.max_time) v.max_time = o.max_time;
        if (o.silent) v.silent = o.silent;
        if (o.charset) v.charset = o.charset;
        if (o.fallback) v.fallback = o.fallback;
        if (o.drop) { v.drop = o.drop; v.local = false; }
        if (local_stdio_ && v.socket) throw error(errc::invalid_argument, "local stdio with socket");
        return v;
    }

    std::optional<std::string> name_;
    std::string version_;
    std::optional<std::string> drop_;
    detail::setup options_;

    detail::setup prepare(bool saved = false) const
    {
        auto cfg = options_;
        auto v = resolved();
        auto drop = v.drop ? v.drop : drop_;
        if (v.local || v.node == 0) {
            cfg.local = true;
            drop = v.drop;
        } else if (v.drop || v.socket || v.handle) {
            cfg.local = false;
            if (cfg.node == 0) cfg.node.reset();
        }
        if (v.node) cfg.node = v.node;
        if (cfg.node == 0) {
            // An explicit file may resolve node zero to a remote caller.
            cfg.local = !drop;
            v.node = 0;
            v.drop = drop;
        }
        if (saved) cfg.local = false;
        if (local_stdio_ && !saved && (!cfg.local || drop) && !v.handle &&
            !od_local_stdio_compatible(drop ? drop->c_str() : nullptr, v.drop.has_value()))
            throw error(errc::invalid_argument, "local stdio with socket transport");
        if (v.max_time) cfg.maximum = *v.max_time;
        if (v.charset) cfg.charset = v.charset;
        if (v.silent) cfg.silent = *v.silent;
        if ((v.security && (*v.security < 0 || *v.security > 65535)) ||
            (v.time_left && (v.time_left->count() < 0 || v.time_left->count() > 32767)))
            throw error(errc::invalid_argument, "caller overrides");
        if (name_) {
            if (name_->empty())
                throw error(errc::invalid_argument, "empty program name");
            cfg.name = detail::fixed<40>(detail::encode(*name_, cfg.policy), "program name");
            cfg.version = detail::fixed<40>(detail::encode(version_, cfg.policy), "program version");
        }
        if (drop) {
            detail::check_path(*drop);
            cfg.path = *drop;
            if (!saved) check_companions(nullptr, *drop, v.drop.has_value());
        }
        if (cfg.node && (*cfg.node < 0 || *cfg.node > 65535))
            throw error(errc::invalid_argument, "node");
        if (cfg.maximum.count() < 0 || cfg.maximum.count() > 1440)
            throw error(errc::invalid_argument, "maximum session time");
        if (cfg.inactivity)
            detail::validate(*cfg.inactivity);
        WORD mask = 0;
        std::vector<detail::setup::action> actions;
        auto capture = [&]<class Tag>(WORD bit, Tag tag, const auto& value) {
            auto prepared = detail::replacement(tag, value, encoding::cp437, cfg.policy);
            actions.emplace_back([prepared = std::move(prepared)](tODControl& c) {
                detail::store_field<Tag>(c, prepared);
            });
            mask |= bit;
        };
        if (v.username) capture(OD_OVERRIDE_USERNAME, fields::user_name, *v.username);
        if (v.location) capture(OD_OVERRIDE_LOCATION, fields::user_location, *v.location);
        if (v.bbs_name) capture(OD_OVERRIDE_BBSNAME, fields::system_name, *v.bbs_name);
        if (v.columns) capture(OD_OVERRIDE_COLUMNS, fields::user_screenwidth, *v.columns);
        if (v.rows) capture(OD_OVERRIDE_ROWS, fields::user_screen_length, *v.rows);
        if (v.security) capture(OD_OVERRIDE_SECURITY, fields::user_security, *v.security);
        if (v.graphics) {
            mask |= OD_OVERRIDE_GRAPHICS;
            actions.emplace_back([mode = *v.graphics](tODControl& c) {
                c.user_ansi = mode != graphics_mode::off;
                c.user_avatar = mode == graphics_mode::avatar;
                c.user_rip = mode == graphics_mode::rip;
            });
        }
        if (v.time_left) capture(OD_OVERRIDE_TIMELEFT, fields::user_timelimit, v.time_left->count());
        if (v.node) capture(OD_OVERRIDE_NODE, fields::node, *v.node);
        if (v.max_time) capture(OD_OVERRIDE_TIME, fields::maxtime, v.max_time->count());
        if (v.silent) capture(OD_OVERRIDE_SILENT, fields::silent_mode, *v.silent);
        if (v.charset) capture(OD_OVERRIDE_ENCODING, fields::cp437_to_utf8_out, *v.charset == encoding::utf8);
        if (v.local) mask |= OD_OVERRIDE_LOCAL;
        if (v.drop) {
            mask |= OD_OVERRIDE_DROP;
            actions.emplace_back([path = cfg.path](tODControl& c) {
                if (!od_set_dropfile_path(path.c_str()))
                    throw error(errc::initialization, "drop file", int(c.od_error));
            });
        }
        if (v.handle || v.socket) {
            mask |= OD_OVERRIDE_CONNECTION;
            actions.emplace_back([id = v.socket ? *v.socket : *v.handle,
                                  socket = bool(v.socket)](tODControl& c) {
                c.od_open_handle = id;
                c.od_use_socket = socket;
            });
        }
        if (mask || v.fallback) {
            cfg.parse = [parse = std::move(cfg.parse), mask, actions = std::move(actions),
                         fallback = v.fallback](tODControl& c) {
                if (parse) parse(c);
                if (mask & OD_OVERRIDE_CONNECTION) {
                    c.user_ansi = true;
                    c.user_timelimit = 60;
                }
                for (const auto& apply : actions) apply(c);
                if (fallback && !od_set_telnet_binary_fallback(
                    *fallback == telnet_binary::receive || *fallback == telnet_binary::both,
                    *fallback == telnet_binary::transmit || *fallback == telnet_binary::both))
                    throw detail::failure("Telnet fallback", c.od_error);
                if (mask && !od_set_overrides(mask))
                    throw detail::failure("launcher overrides", c.od_error);
            };
        }
        return cfg;
    }

public:
    door_builder& overrides(launch_overrides values)
    {
        explicit_ = std::move(values);
        return *this;
    }

    template<class Tag, class V> requires (Tag::permissions != detail::access::read)
    door_builder& set(Tag tag, const V& value)
    {
        if constexpr (std::is_same_v<Tag, std::remove_const_t<decltype(fields::info_path)>>) {
            std::string path(value);
            if (path.empty()) drop_.reset();
            else {
                detail::check_path(path);
                return drop_file(path);
            }
            return *this;
        }
        auto prepared = detail::replacement(tag, value, encoding::cp437, options_.policy);
        if constexpr (std::is_same_v<Tag, std::remove_const_t<decltype(fields::disable)>>)
        {
            local_stdio_ = (prepared & DIS_REMOTE_STDIO) != 0;
            skip_companions_ = (prepared & (DIS_WILDCAT | DIS_INFOFILE)) != 0;
        }
        // V6 initializes both timeout fields unconditionally. Merge explicit
        // assignments into the policy so the pair is validated before open.
        if constexpr (std::is_same_v<Tag, std::remove_const_t<decltype(fields::inactivity)>> ||
                      std::is_same_v<Tag, std::remove_const_t<decltype(fields::inactive_warning)>>) {
            auto policy = options_.inactivity.value_or(inactivity_policy{std::chrono::seconds(200), {}});
            if constexpr (std::is_same_v<Tag, std::remove_const_t<decltype(fields::inactivity)>>)
                policy.timeout = std::chrono::seconds(prepared);
            else
                policy.warning = std::chrono::seconds(prepared);
            return inactivity(policy);
        }
        auto& actions = Tag::permissions == detail::access::live ? options_.live : options_.startup;
        actions.emplace_back([prepared = std::move(prepared)](tODControl& c) {
            detail::store_field<Tag>(c, prepared);
        });
        return *this;
    }

    door_builder& callbacks(hooks value)
    {
        options_.callbacks = std::move(value);
        return *this;
    }

    door_builder& hotkey(std::int16_t key, std::function<void()> callback);
    door_builder& native_command_line(std::string_view line);
    door_builder& native_args(std::vector<std::string> args);
    door_builder& configuration(std::string_view path = "door.cfg");
    door_builder& enable_logging();
    door_builder& port(int index);
    door_builder& eight_bit(bool enabled);
    door_builder& enable_personalities(personality initial = personality::standard);
    door_builder& add_personality(std::string_view name, int top, int bottom,
                                  personality_handler callback);

    door_builder& program(std::string_view name, std::string_view version)
    {
        name_ = name;
        version_ = version;
        return *this;
    }

    door_builder& local()
    {
        drop_.reset();
        options_.local = true;
        return *this;
    }

    door_builder& silent(bool enabled = true)
    {
        options_.silent = enabled;
        return *this;
    }

    door_builder& drop_file(std::string_view path)
    {
        drop_ = path;
        options_.local = false;
        return *this;
    }

    door_builder& node(int value)
    {
        options_.node = value;
        return *this;
    }

    door_builder& max_time(std::chrono::minutes value)
    {
        options_.maximum = value;
        return *this;
    }

    door_builder& inactivity(inactivity_policy value)
    {
        options_.inactivity = value;
        return *this;
    }

    door_builder& errors(encoding_errors policy)
    {
        options_.policy = policy;
        return *this;
    }

    door_builder& text_encoding(encoding value)
    {
        options_.charset = value;
        return *this;
    }

    door_builder& telnet_binary_fallback(telnet_binary mode)
    {
        options_.fallback = mode;
        return *this;
    }

    door_builder& log_file(std::string_view path)
    {
        detail::check_path(path);
        options_.log_path = detail::fixed<80>(path, "log file");
        return *this;
    }

    door_builder& registry(std::string_view path)
    {
        detail::check_path(path);
        options_.registry = path;
        return *this;
    }

    door_builder& notifications(bool enabled = true)
    {
        options_.notify = enabled;
        return *this;
    }

    door_builder& parse_args(int argc, const char* const* argv)
    {
        if (argc < 0 || (argc && !argv))
            throw error(errc::invalid_argument, "argument list");
        for (int i = 1; i < argc; ++i) {
            auto value = [&]() -> std::string_view {
                if (++i >= argc || !argv[i] || !*argv[i])
                    throw error(errc::invalid_argument, "missing option value");
                return argv[i];
            };
            std::string_view option = argv[i] ? argv[i] : "";
            if (option == "--help" || option == "-h")
                throw error(errc::help_requested, "help requested");
            else if (option == "--local" || option == "-l") {
                cli_.local = true;
                cli_.drop.reset();
            } else if (option == "--silent")
                cli_.silent = true;
            else if (option == "--username")
                cli_.username = value();
            else if (option == "--location")
                cli_.location = value();
            else if (option == "--bbs-name")
                cli_.bbs_name = value();
            else if (option == "--security")
                cli_.security = detail::number(value(), 0, 65535);
            else if (option == "--time-left")
                cli_.time_left = std::chrono::minutes(detail::number(value(), 0, 32767));
            else if (option == "--columns")
                cli_.columns = detail::number(value(), 1, 65535);
            else if (option == "--rows")
                cli_.rows = detail::number(value(), 1, 65535);
            else if (option == "--graphics") {
                auto mode = value();
                if (mode == "off") cli_.graphics = graphics_mode::off;
                else if (mode == "ansi") cli_.graphics = graphics_mode::ansi;
                else if (mode == "avatar") cli_.graphics = graphics_mode::avatar;
                else if (mode == "rip") cli_.graphics = graphics_mode::rip;
                else throw error(errc::invalid_argument, "graphics");
            } else if (option == "--cp437-utf8")
                cli_.charset = encoding::utf8;
            else if (option == "--handle" || option == "--socket") {
                DWORD_PTR handle{};
                auto id = value();
                auto end = id.data() + id.size();
                auto parsed = std::from_chars(id.data(), end, handle);
                if (parsed.ec != std::errc{} || parsed.ptr != end || !handle)
                    throw error(errc::invalid_argument, "communications handle");
                (option == "--socket" ? cli_.socket : cli_.handle) = handle;
            } else if (option == "--drop" || option == "-d") {
                cli_.drop = value();
                cli_.local = false;
            } else if (option == "--node" || option == "-n")
                cli_.node = detail::number(value(), 0, 65535);
            else if (option == "--time" || option == "-t")
                cli_.max_time = std::chrono::minutes(detail::number(value(), 0, 1440));
            else if (option == "--telnet-binary")
                cli_.fallback = detail::parse_binary(std::string(value()));
            else
                throw error(errc::invalid_argument, "unknown command-line option");
        }
        validate_source(cli_);
        return *this;
    }

    door open() const { return door(prepare()); }

    door open_from(const drop_record& caller) const
    {
        auto record = caller.saved().native;
        auto v = resolved();
        if (v.local) throw error(errc::invalid_argument, "conflicting drop record");
        if (local_stdio_ && !v.handle &&
            (caller.transport() == drop_transport::telnet || caller.transport() == drop_transport::socket))
            throw error(errc::invalid_argument, "local stdio with socket transport");
        check_companions(record.get(), record->path, true);
        return door(prepare(true), record.get());
    }

    template<class F>
    auto run_from(const drop_record& caller, F&& work) const
    {
        auto d = open_from(caller);
        return detail::scoped([&] { return std::invoke(std::forward<F>(work), d); },
                              [&] { d.finish(); });
    }

    template<class F>
    auto run(F&& work) const
    {
        auto d = open();
        return detail::scoped([&] { return std::invoke(std::forward<F>(work), d); },
                              [&] { d.finish(); });
    }
};

inline door_builder door::builder() { return {}; }

} // namespace opendoors

#include "detail/display.hpp"
#include "detail/read.hpp"
#include "detail/transport.hpp"
#include "detail/services.hpp"
#include "detail/setup.hpp"
#include "detail/graphics.hpp"
#include "detail/console.hpp"
#include "detail/edit.hpp"
#include "detail/operations.hpp"
#endif
