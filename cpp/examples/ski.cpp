#include "slalom.hpp"
#include "storage.hpp"
#include <iostream>

namespace ski {
using namespace std::chrono_literals;
constexpr auto file = "ski-rust.tsv";

scores load()
{
    auto data = storage::load<char>(file, 8192);
    return data.empty() ? scores{} : parse({data.data(), data.size()});
}

void play(opendoors::door& door)
{
    using clock = std::chrono::steady_clock;
    scores board;
    {
        auto lock = door.reserve("SkiScores", 10s);
        board = load();
        lock.release();
    }

    bool ansi = door.terminal().ansi;
    if (ansi) door.clear_screen();
    door.println("Ski   High scores");
    for (const auto& row : board)
        door.println(std::to_string(row.points) + "   " + row.name);
    door.println("Steer with arrows or A/D. Press Q to quit.");
    if (ansi) door.set_color(opendoors::color::light_cyan, opendoors::color::black);

    course game(static_cast<unsigned>(clock::now().time_since_epoch().count()));
    bool playing = true;
    while (playing) {
        auto deadline = clock::now() + 100ms;
        door.println(game.line());
        for (auto now = clock::now(); now < deadline; now = clock::now()) {
            auto event = door.read_event_for(deadline - now);
            if (!event) break;
            playing = game.steer(event->value);
            if (!playing) break;
        }
        if (playing && !game.advance()) {
            door.println("Off the course!");
            break;
        }
    }
    if (ansi) door.set_attribute(7);
    {
        // Other nodes may have finished a run while we were playing.
        auto lock = door.reserve("SkiScores", 10s);
        board = load();
        auto now = std::chrono::system_clock::now().time_since_epoch();
        auto played = std::chrono::duration_cast<std::chrono::seconds>(now).count();
        if (played < 0 || played > UINT32_MAX) throw std::runtime_error("invalid Ski play date");
        record(board, game.points(), door.user().name, static_cast<std::uint32_t>(played));
        auto data = serialize(board);
        storage::replace(file, std::as_bytes(std::span(data)));
        lock.release();
    }
    door.println("Final score " + std::to_string(game.points()));
}
} // namespace ski

int main(int argc, char** argv)
try {
    auto door = opendoors::door::builder().program("Ski", "1.0")
        .registry("ski-rust.syn").errors(opendoors::encoding_errors::replace)
        .parse_args(argc, argv).open();
    ski::play(door);
    door.finish();
    return 0;
} catch (const opendoors::error& e) {
    if (e.code() == opendoors::errc::help_requested) {
        std::cout << "Usage: ski [--local | --drop PATH] [--silent] [--node NUMBER]\n";
        return 0;
    }
    std::cerr << e.what() << '\n';
    return 1;
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
