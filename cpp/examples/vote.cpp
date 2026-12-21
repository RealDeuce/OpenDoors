#include <opendoors.hpp>
#include "storage.hpp"
#include "vote_records.hpp"
#include <chrono>
#include <iostream>

namespace vote {

using namespace std::chrono_literals;

template<class Record>
class table {
    opendoors::reservation lock_;

public:
    std::vector<Record> rows;

    explicit table(opendoors::door& door)
        : lock_(door.reserve(Record::resource, 20s)),
          rows(storage::load<Record>(Record::path, Record::limit))
    {
        for (const auto& row : rows)
            row.validate();
    }

    void save()
    {
        if (rows.size() > Record::limit)
            throw std::runtime_error("Vote record limit exceeded");
        for (const auto& row : rows)
            row.validate();
        storage::replace(Record::path, std::as_bytes(std::span(rows)));
    }

    void close() { lock_.release(); }
};

class poll {
    opendoors::door& door_;
    const std::string caller_;
    const opendoors::encoding charset_;

    std::string input(std::size_t size)
    {
        return opendoors::from_utf8(door_.read_line(size), charset_);
    }

    std::vector<question> questions()
    {
        table<question> file(door_);
        file.close();
        return std::move(file.rows);
    }

    user_record& user(table<user_record>& file)
    {
        auto it = std::ranges::find(file.rows, caller_, [](const auto& u) { return u.name.get(); });
        if (it != file.rows.end())
            return *it;
        auto& record = file.rows.emplace_back();
        record.name.set(caller_);
        file.save();
        return record;
    }

    bool voted(unsigned index, std::optional<bool> change = {})
    {
        table<user_record> file(door_);
        auto& flag = user(file).voted.at(index);
        bool previous = flag != 0;
        if (change && previous != *change) {
            flag = *change;
            file.save();
        }
        file.close();
        return previous;
    }

    void add()
    {
        door_.print("Question (blank cancels) > ");
        auto title = input(70);
        if (title.empty())
            return;
        question q{};
        q.title.set(title);
        q.creator.set(caller_);
        q.open.set(1);
        while (q.count.get() < q.answers.size()) {
            door_.print("Answer " + std::to_string(q.count.get() + 1) + " (blank ends) > ");
            auto text = input(30);
            if (text.empty())
                break;
            q.append(text);
        }
        if (!q.count.get())
            return;
        door_.print("Let voters add answers? [Y/N] ");
        q.open.set(door_.answer("YN") == 'Y');
        door_.print("\r\nSave this question? [Y/N] ");
        if (door_.answer("YN") != 'Y')
            return;
        auto now = std::chrono::system_clock::now().time_since_epoch();
        auto seconds = std::chrono::duration_cast<std::chrono::seconds>(now).count();
        if (!std::in_range<std::uint32_t>(seconds))
            throw std::runtime_error("creation time out of range");
        q.created.set(static_cast<std::uint32_t>(seconds));

        table<question> file(door_);
        file.rows.push_back(q);
        file.save();
        file.close();
        door_.log("Question saved");
        door_.println("\r\nQuestion saved");
    }

    void show(const question& q, bool results)
    {
        door_.println(opendoors::to_utf8(q.title.get(), charset_));
        for (unsigned i = 0; i < q.count.get(); ++i) {
            auto line = std::to_string(i + 1) + ". " + opendoors::to_utf8(q.answers[i].get(), charset_);
            if (results)
                line += "   " + std::to_string(q.votes[i].get());
            door_.println(line);
        }
        if (results)
            door_.println("Total " + std::to_string(q.total.get()));
    }

    void cast(unsigned index, const question& original)
    {
        if (voted(index)) {
            door_.println("Already voted");
            return;
        }
        show(original, false);
        bool can_add = original.open.get() && original.count.get() < original.answers.size();
        door_.print(can_add ? "Answer number or [A]dd > " : "Answer number > ");
        auto response = door_.read_line(2);
        auto answer = choice(response, original.count.get());
        std::string extra;
        if (can_add && (response == "a" || response == "A")) {
            door_.print("New answer > ");
            extra = input(30);
        }
        if (!answer && extra.empty())
            return;

        // Two simultaneous sessions can both have seen the prompt.
        if (voted(index, true)) {
            door_.println("Already voted");
            return;
        }
        question updated{};
        bool committed = false;
        try {
            table<question> file(door_);
            auto& q = file.rows.at(index);
            if (q.title.get() != original.title.get() || q.created.get() != original.created.get()
                || (answer && q.answers[*answer].get() != original.answers[*answer].get()))
                throw std::runtime_error("question changed during voting");
            q.increment(answer ? *answer : q.append(extra));
            file.save();
            committed = true;
            updated = q;
            file.close();
        } catch (...) {
            // Only one V6 ticket may be held. After a failed question
            // update, reacquire the user file and undo just this flag.
            if (!committed) {
                auto failure = std::current_exception();
                try { voted(index, false); }
                catch (...) { throw opendoors::cleanup_error(failure, std::current_exception()); }
            }
            throw;
        }
        door_.log("Vote recorded");
        door_.println("Vote recorded");
        show(updated, true);
    }

public:
    explicit poll(opendoors::door& d)
        : door_(d), caller_(d.user().name_bytes), charset_(d.terminal().charset) {}

    void run()
    {
        questions(); // Validate both files before offering the menu.
        {
            table<user_record> file(door_);
            user(file);
            file.close();
        }
        for (;;) {
            auto action = door_.menu("VOTE", "AVRPE");
            if (!action) {
                door_.println("Vote   [A]dd  [V]ote  [R]esults  [P]age operator  [E]xit");
                action = door_.answer("AVRPE");
            }
            switch (*action) {
            case 'E': return;
            case 'P': door_.page_sysop(); continue;
            case 'A': add(); continue;
            }
            auto rows = questions();
            if (rows.empty()) {
                door_.println("No questions yet.");
                continue;
            }
            for (std::size_t i = 0; i < rows.size(); ++i)
                door_.println(std::to_string(i + 1) + ". " + opendoors::to_utf8(rows[i].title.get(), charset_));
            door_.print("Question number (blank cancels) > ");
            if (auto index = choice(door_.read_line(3), rows.size())) {
                if (*action == 'R')
                    show(rows[*index], true);
                else
                    cast(*index, rows[*index]);
            }
        }
    }
};

} // namespace vote

int main(int argc, char** argv)
try {
    auto door = opendoors::door::builder().program("Vote", "1.0")
        .registry("VOTE.SYN").log_file("vote.log")
        .parse_args(argc, argv).open();
    vote::poll(door).run();
    door.finish();
    return 0;
} catch (const opendoors::error& e) {
    if (e.code() == opendoors::errc::help_requested) {
        std::cout << "Usage: vote [--local | --drop PATH] [--silent] [--node NUMBER]\n";
        return 0;
    }
    std::cerr << e.what() << '\n';
    return 1;
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
