#include "check.hpp"
#include "../examples/slalom.hpp"

int main()
{
    using namespace ski;
    using opendoors::extended_key;
    course game(42);
    CHECK(game.player() == 20 && game.points() == 0);
    CHECK(game.steer(extended_key::left) && game.player() == 19);
    CHECK(game.steer(U'D') && game.player() == 20);
    CHECK(game.steer(U'x') && game.player() == 20);
    CHECK(!game.steer(U'Q') && !game.steer(U'\x1b'));
    for (int i = 1; i <= 2700; ++i) {
        auto middle = game.left() + game.width() / 2;
        while (game.player() < middle) game.steer(extended_key::right);
        while (game.player() > middle) game.steer(U'a');
        CHECK(game.advance());
        CHECK(game.left() >= 0 && game.left() + game.width() < 40);
        CHECK(game.width() == std::max(4, 30 - i / 100));
        CHECK(game.line().at(game.player()) == 'o');
    }
    for (int i = 0; i < 50; ++i) game.steer(U'd');
    CHECK(game.player() == 39 && !game.advance() && game.points() == 2700);
    for (int i = 0; i < 50; ++i) game.steer(U'A');
    CHECK(game.player() == 0 && !game.advance());
    auto board = parse("SKI1\n9\tRenée\n2\tAda\n");
    record(board, 9, "B\tob\xc2\x80\n");
    CHECK(serialize(board) == "SKI1\n9\tRenée\n9\tBob\n2\tAda\n");
    for (int n = 0; n < 20; ++n) record(board, n, "New");
    CHECK(board.size() == 15 && board.front().first == 19);
    for (auto bad : {"xxx", "SKI1\n1\tx", "SKI1\n1\t\t\n", "SKI1\n4294967296\tx\n",
                     "SKI1\n1\t\xff\n", "SKI1\n-1\tx\n", "SKI1\n2x\tx\n", "SKI1\n0\n"}) {
        try { parse(bad); CHECK(false); }
        catch (const std::runtime_error&) {}
    }
    try { parse(serialize(board) + "0\textra\n"); CHECK(false); }
    catch (const std::runtime_error&) {}
}
