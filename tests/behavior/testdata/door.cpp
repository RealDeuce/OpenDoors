#include <opendoors.hpp>
#include <cassert>
#include <cstdlib>
#include <iostream>

int main(int argc, char** argv)
try {
    using namespace opendoors;
    using namespace std::chrono_literals;
    std::string scenario = std::getenv("CASE");
    launch_overrides overrides;
    if (scenario == "lost")
        overrides.security = 18;
    auto builder = door::builder();
    if (scenario == "reject") {
        try {
            builder.parse_args(argc, argv);
        } catch (const error& e) {
            if (e.code() == errc::invalid_argument) return 2;
            throw;
        }
        return 0;
    }
    if (scenario == "registry") builder.registry("nodes.syn");
    auto d = builder.parse_args(argc, argv).overrides(overrides).open();
    assert(!d.exit_info() && d.get(fields::silent_mode));
    assert(!!d.get(fields::use_socket) == (scenario != "stdio" && scenario != "handle"));
    d.set_silent(false);
    assert(!d.get(fields::silent_mode));
    d.set_silent(true);
    assert(d.get(fields::silent_mode));
    auto u = d.user();
    auto s = d.system();
    auto t = d.terminal();
    std::cerr << "@open " << u.name << '|' << u.location << '|' << s.name << '|'
              << u.security << '|' << s.node << '|' << t.columns << '|' << t.rows << '|'
              << t.ansi << !!d.get(fields::user_avatar) << t.rip << '|'
              << std::get<std::chrono::minutes>(d.time_remaining()).count() << '\n';
    if (scenario == "registry") {
        try {
            auto ticket = d.reserve("Players", 0ms);
            return 3;
        } catch (const error& e) {
            if (e.code() != errc::timeout) throw;
        }
    }
    if (scenario == "lines") assert(!d.read_event_until(d.elapsed()));
    if (scenario == "identity") {
        std::cerr << "@identity " << u.id.value() << '|' << u.name_bytes << '|' << u.alias << '\n';
        assert(d.get(fields::info_type) == drop_format::door32);
        d.set(fields::key_moretime, 0);
        d.set(fields::key_lesstime, 0);
        assert(!d.get(fields::key_moretime) && !d.get(fields::key_lesstime));
    }
    if (scenario == "bbsdev") {
        std::cerr << "@key " << u.id.value() << '\n';
        std::string_view frame = "雪";
        assert(d.write_raw(std::as_bytes(std::span(frame)), 1s) == frame.size());
    }
    if (scenario == "plain") {
        try {
            d.set_color(color::yellow, color::black);
            return 4;
        } catch (const error& e) {
            if (e.code() != errc::unsupported) throw;
        }
    }
    if (scenario == "gap") d.set_color(color::yellow, color::black);
    d.print("Renée `%> ");
    if (scenario == "lost") {
        try {
            for (;;) d.poll();
        } catch (const error& e) {
            if (e.code() != errc::session_ended) throw;
        }
        try {
            d.set_silent(false);
            return 2;
        } catch (const error& e) {
            if (e.code() != errc::session_ended) throw;
        }
    } else {
        if (scenario == "lines")
            std::cerr << "@lines " << d.read_line(3) << '|' << d.read_line(3) << '|'
                      << d.read_line(3) << '\n';
        if (scenario == "lf") std::cerr << "@lf " << d.read_line(3) << '\n';
        std::cerr << "@answer " << d.answer("PQ") << '\n';
        if (scenario == "registry") d.reserve("Players", 0ms).release();
        if (scenario == "gap") d.set_time_remaining(15min);
    }
    d.finish();
    auto x = door::exit_info().value();
    std::cerr << "@exit " << int(x.reason) << '|' << x.errorlevel << '|' << x.hangup
              << '|' << x.minutes_remaining << '|' << x.ansi << x.rip << '\n';
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
