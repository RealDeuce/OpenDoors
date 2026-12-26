#ifndef OPENDOORS_DETAIL_SERVICES_HPP
#define OPENDOORS_DETAIL_SERVICES_HPP

#include <filesystem>

namespace opendoors {

inline bool is_stream_socket(std::uintptr_t handle)
{
    return od_is_stream_socket(handle) != 0;
}

class canvas {
    friend class local_terminal;
    friend class door;
    std::unique_ptr<tODCanvas, decltype(&od_canvas_free)> handle_{nullptr,od_canvas_free};

    canvas_capabilities capabilities(tODTerminal* terminal, WORD mode)
    {
        auto result = od_canvas_capabilities(handle_.get(), terminal, mode);
        if (!(result & OD_CANVAS_AVAILABLE))
            throw error(errc::unsupported, "canvas destination");
        return {(result & (OD_CANVAS_UTF8 | OD_CANVAS_BMP_ONLY)) != 0,
                (result & OD_CANVAS_INDEXED) != 0, (result & OD_CANVAS_WIDE) != 0,
                (result & OD_CANVAS_BMP_ONLY) != 0};
    }

    BOOL paint(tODTerminal* terminal, WORD mode, std::pair<unsigned, unsigned> origin)
    {
        if (origin.first > 65535 || origin.second > 65535)
            throw error(errc::invalid_argument, "canvas origin");
        if (origin.first == 0 && origin.second == 0)
            return od_canvas_present(handle_.get(), terminal, mode);
        return od_canvas_present_at(handle_.get(), terminal, mode,
            static_cast<WORD>(origin.first), static_cast<WORD>(origin.second));
    }

    static WORD flags(destination target, canvas_mode mode)
    {
        if ((target != destination::remote && target != destination::local) ||
            (mode.wide && !mode.utf8))
            throw error(errc::invalid_argument, "canvas mode");
        return (target == destination::remote ? OD_CANVAS_REMOTE : 0) |
            (mode.utf8 ? OD_CANVAS_UTF8 : 0) | (mode.indexed ? OD_CANVAS_INDEXED : 0) |
            (mode.wide ? OD_CANVAS_WIDE : 0);
    }

public:
    canvas(unsigned columns, unsigned rows)
    {
        if (!columns || !rows || columns > 65535 || rows > 65535 ||
            columns > 1048576u / rows)
            throw error(errc::invalid_argument, "canvas size");
        handle_.reset(od_canvas_create(static_cast<WORD>(columns), static_cast<WORD>(rows)));
        if (!handle_) throw error(errc::native, "allocate canvas");
    }
    void put(unsigned column, unsigned row, glyph cell)
    {
        tODGlyph value{static_cast<DWORD>(cell.character), cell.width, cell.attribute,
                       cell.foreground, cell.background};
        if (column > 65535 || row > 65535 || !od_canvas_put(handle_.get(),
            static_cast<WORD>(column), static_cast<WORD>(row), &value))
            throw error(errc::invalid_argument, "canvas glyph");
    }
    void invalidate(destination target)
    {
        if (target != destination::local && target != destination::remote)
            throw error(errc::invalid_argument, "canvas destination");
        od_canvas_invalidate(handle_.get(), target == destination::remote);
    }
};

inline canvas_capabilities door::capabilities(canvas& frame, destination target, canvas_mode mode)
{
    auto flags = canvas::flags(target, mode);
    return native_.call([&](auto&) { return frame.capabilities(nullptr, flags); });
}

inline void door::present(canvas& frame, destination target, canvas_mode mode)
{
    present(frame, target, mode, {0, 0});
}

inline void door::present(canvas& frame, destination target, canvas_mode mode,
                          std::pair<unsigned, unsigned> origin)
{
    auto flags = canvas::flags(target, mode);
    native_.checked("present canvas", [&] {
        return frame.paint(nullptr, flags, origin);
    });
}

class local_terminal {
    tODTerminal* handle_{};
public:
    local_terminal()
    {
        if (detail::claimed.exchange(true))
            throw error(errc::already_initialized, "terminal in use");
        handle_ = od_terminal_open();
        if (!handle_) {
            detail::claimed.store(false);
            throw error(errc::unsupported, "open terminal");
        }
    }
    local_terminal(const local_terminal&) = delete;
    local_terminal& operator=(const local_terminal&) = delete;
    ~local_terminal()
    {
        if (handle_) {
            od_terminal_close(handle_);
            detail::claimed.store(false);
        }
    }
    void close()
    {
        if (!handle_) return;
        bool restored = od_terminal_close(std::exchange(handle_, nullptr)) != 0;
        detail::claimed.store(false);
        if (!restored) throw error(errc::native, "restore terminal");
    }
    canvas_capabilities capabilities(canvas& frame, canvas_mode mode = {})
    {
        if (!handle_) throw error(errc::native, "closed terminal");
        return frame.capabilities(handle_, canvas::flags(destination::local, mode));
    }
    void present(canvas& frame, canvas_mode mode = {})
    {
        present(frame, mode, {0, 0});
    }
    void present(canvas& frame, canvas_mode mode, std::pair<unsigned, unsigned> origin)
    {
        if (!handle_ || !frame.paint(handle_, canvas::flags(destination::local, mode), origin))
            throw error(errc::native, "present editor canvas");
    }
    std::pair<unsigned,unsigned> size() const
    {
        WORD w{}, h{};
        if (!od_terminal_size(handle_, &w, &h)) throw error(errc::native, "terminal size");
        return {w,h};
    }
    std::optional<key> poll()
    {
        DWORD code{};
        BOOL extended{};
        auto result = od_terminal_poll(handle_, &code, &extended);
        if (result < 0) throw error(errc::native, "terminal input");
        if (!result) return {};
        if (extended) return key(static_cast<extended_key>(code));
        return key(static_cast<char32_t>(code));
    }
};

enum class lock_strategy { portable, native };
enum class lock_mode { exclusive, shared };

class file_lock {
    tODFileLock* ticket_{};
    file_lock() = default;
    bool acquire(const std::filesystem::path& path, lock_mode mode,
                 std::optional<duration> timeout, lock_strategy strategy)
    {
        if (path.empty() || path.native().find(std::filesystem::path::value_type{}) != path.native().npos ||
            (mode != lock_mode::exclusive && mode != lock_mode::shared) ||
            (strategy != lock_strategy::portable && strategy != lock_strategy::native))
            throw error(errc::invalid_argument, "file lock");
        auto ms = timeout ? detail::milliseconds(*timeout) : tODMilliSec(OD_NO_TIMEOUT);
        tODLockError reason{};
        auto rc = od_lock_file_ex(path.c_str(), mode == lock_mode::shared, ms,
            strategy == lock_strategy::native ? OD_LOCK_NATIVE : OD_LOCK_PORTABLE, &ticket_, &reason);
        if (rc == OD_RESERVE_PENDING) return false;
        if (reason.code)
            throw std::filesystem::filesystem_error(reason.operation, path,
                std::error_code(static_cast<int>(reason.code), std::system_category()));
        if (rc != OD_RESERVE_ACQUIRED) throw error(errc::native, "file lock");
        return true;
    }

public:
    explicit file_lock(std::string_view path, lock_mode mode = lock_mode::exclusive,
                       std::optional<duration> timeout = {})
    {
        detail::check_path(path);
        if (mode != lock_mode::exclusive && mode != lock_mode::shared)
            throw error(errc::invalid_argument, "lock mode");
        auto ms = timeout ? detail::milliseconds(*timeout) : tODMilliSec(OD_NO_TIMEOUT);
        auto rc = od_lock_file(std::string(path).c_str(), mode == lock_mode::shared, ms, &ticket_);
        if (rc == OD_RESERVE_PENDING) throw error(errc::timeout, "file lock");
        if (rc != OD_RESERVE_ACQUIRED) throw error(errc::native, "file lock");
    }
    file_lock(const std::filesystem::path& path, lock_mode mode,
              std::optional<duration> timeout, lock_strategy strategy)
    {
        if (!acquire(path, mode, timeout, strategy)) throw error(errc::timeout, "file lock");
    }

    [[nodiscard]] static std::optional<file_lock> try_lock(
        const std::filesystem::path& path, lock_mode mode = lock_mode::exclusive,
        lock_strategy strategy = lock_strategy::portable)
    {
        file_lock result;
        if (!result.acquire(path, mode, duration::zero(), strategy)) return std::nullopt;
        return result;
    }

    file_lock(const file_lock&) = delete;
    file_lock& operator=(const file_lock&) = delete;
    file_lock(file_lock&& other) noexcept : ticket_(std::exchange(other.ticket_, nullptr)) {}
    file_lock& operator=(file_lock&& other) noexcept
    {
        if (this != &other) {
            if (ticket_) od_unlock_file(ticket_);
            ticket_ = std::exchange(other.ticket_, nullptr);
        }
        return *this;
    }
    ~file_lock() { if (ticket_) od_unlock_file(ticket_); }

    void release()
    {
        if (ticket_ && !od_unlock_file(std::exchange(ticket_, nullptr)))
            throw error(errc::native, "release file lock");
    }
};


inline void door::log(std::string_view message)
{
    native_.check_active();
    if (!native_.logging)
        throw error(errc::unsupported, "log file not configured");
    auto remaining = message;
    while (auto ch = detail::next_utf8(remaining, native_.policy))
        if (*ch < 32 || (*ch >= 127 && *ch <= 159))
            throw error(errc::invalid_argument, "control character in log entry");
    auto bytes = detail::encode(message, native_.policy);
    native_.checked("write log", [&] { return od_log_write(bytes.c_str()); });
}

inline bool door::can_page() const
{
    return native_.call([](auto&) { return od_can_page() != 0; });
}

inline void door::page_sysop()
{
    native_.check_active();
    if (!input_.idle())
        throw error(errc::unsupported, "pending decoded input");
    native_.call([](auto&) { od_page(); });
}

inline std::optional<char> door::menu(std::string_view path, std::string_view choices)
{
    native_.check_active();
    if (!input_.idle())
        throw error(errc::unsupported, "pending decoded input");
    detail::check_path(path);
    if (choices.empty() || !std::all_of(choices.begin(), choices.end(),
            [](unsigned char b) { return b >= 32 && b <= 126; }))
        throw error(errc::invalid_argument, "menu choices");
    return menu_bytes(path, choices);
}

inline std::optional<char> door::menu_bytes(std::string_view path, std::string_view choices, bool wait)
{
    require_idle();
    detail::check_path(path);
    if (choices.empty() || choices.find('\0') != choices.npos)
        throw error(errc::invalid_argument, "menu choices");
    std::string file(path), keys(choices);
    auto [chosen, code] = native_.call([&](auto& c) {
        c.od_error = 0;
        auto result = od_hotkey_menu(file.data(), keys.data(), wait);
        return std::pair{result, int(c.od_error)};
    });
    if (chosen)
        return chosen;
    if (code == ERR_FILEOPEN || (!wait && !code))
        return {};
    throw detail::failure("hotkey menu", code);
}

class reservation {
    friend class door;
    const detail::session* owner_;

    reservation(const detail::session& native, std::string_view name,
                std::optional<duration> timeout, bool queue_only = false) : owner_(&native)
    {
        if (name.empty() || name.size() > 31 || !std::all_of(name.begin(), name.end(),
                [](unsigned char b) { return b >= 32 && b <= 126; }))
            throw error(errc::invalid_argument, "reservation name");
        auto limit = detail::deadline(native, timeout);
        std::string resource(name);
        native.checked("request reservation", [&] { return od_reserve_request(resource.c_str()); });
        if (queue_only) return;
        try {
            if (!wait(limit))
                throw error(errc::timeout, "reservation timed out");
        } catch (...) {
            release(std::current_exception());
            throw;
        }
    }

    bool wait(detail::wait limit)
    {
        if (!owner_) throw error(errc::invalid_argument, "released reservation");
        if (detail::ended.load()) throw error(errc::session_ended, "session ended");
        auto [status, code] = owner_->call([&](auto& c) {
            c.od_error = 0;
            auto result = limit.absolute
                ? od_reserve_wait_until(limit.seconds, limit.fraction)
                : od_reserve_wait(limit.relative);
            return std::pair{result, int(c.od_error)};
        });
        if (status == OD_RESERVE_PENDING) return false;
        if (status != OD_RESERVE_ACQUIRED) {
            owner_ = nullptr; // An I/O error detaches the registry.
            throw detail::failure("wait for reservation", code);
        }
        return true;
    }

public:
    bool wait_for(duration timeout) { return wait({0, 0, detail::milliseconds(timeout), false}); }
    bool wait_until(std::chrono::milliseconds deadline) { return wait(detail::absolute_wait(deadline)); }
    void wait() { (void)wait({0, 0, tODMilliSec(OD_NO_TIMEOUT), false}); }

    reservation(const reservation&) = delete;
    reservation& operator=(const reservation&) = delete;

    void release(std::exception_ptr primary = {})
    {
        if (!owner_ || detail::ended.load())
            return;
        owner_->check_active();
        auto native = std::exchange(owner_, nullptr);
        try {
            native->checked("release reservation", [] { return od_reserve_end(); });
        } catch (...) {
            if (primary)
                throw cleanup_error(primary, std::current_exception());
            throw;
        }
    }

    ~reservation() noexcept
    {
        try { release(); }
        catch (...) { /* Explicit release reports failures. */ }
    }
};

inline reservation door::reserve(std::string_view name, std::optional<duration> timeout)
{
    return reservation(native_, name, timeout);
}

} // namespace opendoors
#endif
