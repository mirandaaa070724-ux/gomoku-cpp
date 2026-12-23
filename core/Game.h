#pragma once
#include <list>
#include <string>

namespace gomoku {
constexpr int Size = 15;
constexpr int TurnSeconds = 60;
using Millis = long long; // 单调时钟的毫秒数

enum class Stone { Empty, Black, White };
enum class Phase { Waiting, Playing, Over };
enum class Reason { None, Five, Full, Draw, Resign, Timeout, Disconnect };
enum class Request { None, Undo, Draw };

struct Move {
    int x, y; // 从左上角 (0,0) 开始，x 向右，y 向下
    Stone color;
};

struct Game {
    Stone board[Size][Size]{}; // 注意顺序是 board[y][x]
    std::list<Move> moves;     // 当前局有效棋谱，悔棋会同步删除末尾节点
    Phase phase = Phase::Waiting;
    Stone turn = Stone::Black; // 仅对局中有效
    Stone winner = Stone::Empty;
    Reason reason = Reason::None;
    Request pending = Request::None;
    Stone requester = Stone::Empty;
    int round = 0;
    Millis deadline = 0;

    // 仅服务端裁决。成功返回空串，失败返回中文原因。
    std::string act(Stone player, const std::string& command, Millis now);
    bool checkTimeout(Millis now);
    void disconnected();
    int secondsLeft(Millis now) const;
    Stone cell(int x, int y) const;

private:
    void finish(Stone side, Reason why);
    void clearRequest();
    bool hasFive(int x, int y) const;
};
}
