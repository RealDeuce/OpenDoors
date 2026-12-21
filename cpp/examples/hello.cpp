#include <opendoors.hpp>
#include <iostream>

int main(int argc, char** argv)
try {
    auto door = opendoors::door::builder()
        .program("Hello", "1.0")
        .parse_args(argc, argv)
        .open();

    auto user = door.user();
    door.println("Hello, " + user.name + "!");
    door.println("Press any key to return to the BBS.");
    door.read_key();
    door.finish();
    return 0;
} catch (const opendoors::error& e) {
    if (e.code() == opendoors::errc::help_requested) {
        std::cout << "Usage: hello [--local | --drop PATH] [--silent] [--node NUMBER]\n"
                     "             [--time MINUTES] [--telnet-binary none|rx|tx|both]\n";
        return 0;
    }
    std::cerr << e.what() << '\n';
    return 1;
}
