#include "../core/Session.h"
#include "../core/Protocol.h"
#include <cstdlib>
#include <iostream>
#include <thread>
#include <chrono>
#include <utility>

using namespace gomoku;
constexpr Stone B = Stone::Black, W = Stone::White;
#define CHECK(expr) do { if (!(expr)) { std::cerr << "FAIL line " << __LINE__ << " " #expr << "\n"; std::exit(1); } } while (false)

static Game started() {
    Game g;
    CHECK(g.act(B, "start", 0).empty());
    return g;
}

static void play(Game& g, int x, int y) {
    CHECK(g.act(g.turn, "move " + std::to_string(x) + " " + std::to_string(y), 1).empty());
}

static void roundTrip(const Game& g, int now = 10) {
    Game copy;
    int version = 0;
    auto line = snapshot(g, 42, now);
    CHECK(readSnapshot(line, copy, version, now));
    CHECK(snapshot(copy, version, now) == line);
    CHECK(g.phase == copy.phase && g.turn == copy.turn);
    for (int y = 0; y < Size; ++y)
        for (int x = 0; x < Size; ++x) CHECK(copy.cell(x, y) == g.cell(x, y));
}

static void rules() {
    Game g;
    roundTrip(g);
    CHECK(!g.act(W, "start", 0).empty());
    CHECK(!g.act(B, "move 0 0", 0).empty());
    g = started();
    CHECK(!g.act(B, "start", 0).empty());
    CHECK(!g.act(W, "move 2 3", 0).empty());
    for (auto cmd : {"move -1 1", "move 15 3", "move 2 15", "move 1", "move 2+3", "move 2 3 extra", "undo"})
        CHECK(!g.act(B, cmd, 1).empty());
    CHECK(g.moves.empty() && g.turn == B);
    play(g, 0, 14);
    CHECK(!g.act(W, "move 0 14", 2).empty());
    CHECK(!g.act(W, "undo", 2).empty());
    CHECK(g.act(B, "undo", 2).empty());
    roundTrip(g);
    CHECK(!g.act(B, "yes", 2).empty());
    CHECK(!g.act(W, "draw", 2).empty());
    CHECK(g.act(W, "no", 3).empty() && g.moves.size() == 1);
    CHECK(g.act(B, "undo", 3).empty());
    CHECK(g.act(W, "yes", 4).empty() && g.moves.empty() && g.cell(0, 14) == Stone::Empty);
    play(g, 0, 14);
    play(g, 14, 0);
    CHECK(g.act(B, "undo", 4).empty() && g.act(W, "yes", 4).empty());
    CHECK(g.moves.empty() && g.turn == B && g.cell(14, 0) == Stone::Empty);
    CHECK(g.act(W, "draw", 5).empty());
    CHECK(g.act(B, "move 3 2", 6).empty() && g.pending == Request::None);
    CHECK(!g.act(B, "yes", 7).empty());
    CHECK(g.act(B, "draw", 8).empty() && g.act(W, "yes", 9).empty());
    CHECK(g.reason == Reason::Draw && g.winner == Stone::Empty);
    roundTrip(g);
    CHECK(g.act(B, "start", 10).empty() && g.round == 2 && g.moves.empty());
    CHECK(g.act(W, "resign", 11).empty() && g.winner == B);
    roundTrip(g, 12);
    g = started();
    CHECK(g.act(B, "draw", 59990).empty());
    CHECK(g.secondsLeft(59999) == 1 && !g.checkTimeout(59999));
    CHECK(!g.act(B, "move 7 7", 60000).empty());
    CHECK(g.reason == Reason::Timeout && g.winner == W && g.moves.empty());
    roundTrip(g, 60000);
    g = started();
    play(g, 7, 7);
    CHECK(g.checkTimeout(60001) && g.winner == B);
    g.disconnected();
    CHECK(g.reason == Reason::Timeout);
    std::cout << "PASS rules, undo, draw, resign, new round, timeout\n";
}

static void lines() {
    const int directions[][4] = {{0,0,1,0},{14,0,0,1},{0,0,1,1},{0,14,1,-1}};
    for (auto& d : directions) {
        Game g = started();
        for (int i : {0,1,3,4,2}) {
            play(g, d[0] + i*d[2], d[1] + i*d[3]);
            if (i != 2) {
                CHECK(g.phase == Phase::Playing);
                play(g, i, 7);
            }
        }
        CHECK(g.winner == B && g.reason == Reason::Five);
        CHECK(!g.act(W, "move 0 8", 2).empty());
        roundTrip(g);
    }
    Game g = started();
    for (int i : {0,1,2,4,5,3}) {
        play(g, i * 2, 1);
        play(g, i, 14);
    }
    CHECK(g.winner == W && g.reason == Reason::Five);
    roundTrip(g);
    std::cout << "PASS four directions, gap, border, overline, white win\n";
}

static void fullBoard() {
    // 相邻两行交替使用 XXOO 和 OOXX，四个方向都没有五连。
    std::vector<std::pair<int,int>> cells[2];
    for (int y = 0; y < Size; ++y)
        for (int x = 0; x < Size; ++x) cells[((x + 2*y) % 4) / 2].push_back({x,y});
    Game g = started();
    for (int i = 0; i < Size * Size; ++i) {
        auto [x,y] = cells[i % 2].at(i / 2);
        play(g, x, y);
    }
    CHECK(g.reason == Reason::Full && g.winner == Stone::Empty);
    roundTrip(g);
    std::cout << "PASS 225 moves and full-board draw\n";
}

static void protocol() {
    Game g = started();
    int version = 4;
    for (auto bad : {"STATE 3 1 20 0 0 0 0 -", "STATE 5 1 20 0 0 0 0 -zz",
                     "STATE 5 1 20 0 0 0 0 -aaaa", "STATE 5 1 20 0 0 0 0 -a",
                     "STATE 5 1 20 1 1 0 0 -", "STATE 5 1 20 0 0 1 2 -", "garbage"})
        CHECK(!readSnapshot(bad, g, version, 0));
    CHECK(g.moves.empty() && version == 4 && g.phase == Phase::Playing);
    std::cout << "PASS invalid and stale snapshots\n";
}

static void network() {
    Session black, white;
    CHECK(black.host(45679) && white.join("127.0.0.1", 45679));
    auto wait = [&](auto condition) {
        for (int i = 0; i < 400; ++i) {
            black.poll();
            white.poll();
            if (condition()) return;
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        CHECK(false);
    };
    wait([&] { return black.link() == Link::Connected && white.link() == Link::Connected; });
    CHECK(black.peer() == "127.0.0.1" && white.me() == W);
    black.send("start");
    wait([&] { return white.game().phase == Phase::Playing; });
    black.move(7, 7);
    wait([&] { return white.game().cell(7,7) == B; });
    white.move(3, 5);
    wait([&] { return white.game().cell(3,5) == W; });
    CHECK(black.game().cell(3,5) == W);
    white.send("undo");
    wait([&] { return white.game().pending == Request::Undo; });
    black.send("yes");
    wait([&] { return white.game().moves.size() == 1; });
    white.takeMessages();
    black.send("chat 你好 hello");
    wait([&] {
        for (auto& s : white.takeMessages()) if (s.find("你好 hello") != std::string::npos) return true;
        return false;
    });
    white.send("draw");
    wait([&] { return black.game().pending == Request::Draw; });
    black.send("yes");
    wait([&] { return white.game().reason == Reason::Draw; });
    black.send("start");
    wait([&] { return white.game().round == 2; });
    white.close();
    wait([&] { return black.link() == Link::Offline; });
    CHECK(black.game().reason == Reason::Disconnect);
    std::cout << "PASS real TCP session, move, undo, UTF-8, draw, restart, disconnect\n";
}

int main() {
    rules();
    lines();
    fullBoard();
    protocol();
    network();
}
