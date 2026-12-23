#include "Game.h"
#include <sstream>

namespace gomoku {
static Stone other(Stone side) {
    return side == Stone::Black ? Stone::White : Stone::Black;
}

static bool inside(int x, int y) {
    return x >= 0 && x < Size && y >= 0 && y < Size;
}

Stone Game::cell(int x, int y) const {
    return inside(x, y) ? board[y][x] : Stone::Empty;
}

// 只有经过最后一子的连线可能是新出现的。从中心向两端数，中心只算一次。
bool Game::hasFive(int x, int y) const {
    const int directions[][2] = {{1,0}, {0,1}, {1,1}, {1,-1}};
    for (const auto& d : directions) {
        int count = 1;
        for (int sign : {-1, 1}) {
            int dx = d[0] * sign, dy = d[1] * sign;
            int i = x + dx, j = y + dy;
            while (cell(i, j) == board[y][x]) {
                ++count;
                i += dx;
                j += dy;
            }
        }
        if (count >= 5) return true;
    }
    return false;
}

void Game::clearRequest() {
    pending = Request::None;
    requester = Stone::Empty;
}

void Game::finish(Stone side, Reason why) {
    phase = Phase::Over;
    winner = side;
    reason = why;
    clearRequest();
}

void Game::disconnected() {
    if (phase == Phase::Playing) finish(Stone::Empty, Reason::Disconnect);
}

bool Game::checkTimeout(Millis now) {
    if (phase != Phase::Playing || now < deadline) return false;
    finish(other(turn), Reason::Timeout);
    return true;
}

int Game::secondsLeft(Millis now) const {
    if (phase != Phase::Playing || now >= deadline) return 0;
    return static_cast<int>((deadline - now + 999) / 1000);
}

std::string Game::act(Stone player, const std::string& command, Millis now) {
    if (player != Stone::Black && player != Stone::White) return "玩家身份无效";
    if (checkTimeout(now)) return "本手已超时";
    if (command == "start") {
        if (player != Stone::Black) return "请由黑方开始";
        if (phase == Phase::Playing) return "本局尚未结束";
        int nextRound = round + 1;
        *this = Game{};
        round = nextRound;
        phase = Phase::Playing;
        deadline = now + TurnSeconds * 1000;
        return {};
    }
    if (phase != Phase::Playing) return "当前没有进行中的对局";
    if (command == "resign") {
        finish(other(player), Reason::Resign);
        return {};
    }
    if (command == "undo" || command == "draw") {
        if (pending != Request::None) return "已有待处理的请求";
        if (command == "undo" && (moves.empty() || (moves.size() == 1 && player == Stone::White)))
            return "你还没有落子";
        pending = command == "undo" ? Request::Undo : Request::Draw;
        requester = player;
        return {};
    }
    if (command == "yes" || command == "no") {
        if (pending == Request::None || player == requester) return "没有需要你回答的请求";
        if (command == "no") {
            clearRequest();
        } else if (pending == Request::Draw) {
            finish(Stone::Empty, Reason::Draw);
        } else {
            // 撤到申请人上次落子之前。对手已应手时，连同应手一起撤掉。
            while (!moves.empty()) {
                Move last = moves.back();
                board[last.y][last.x] = Stone::Empty;
                moves.pop_back();
                if (last.color == requester) break;
            }
            turn = requester;
            deadline = now + TurnSeconds * 1000;
            clearRequest();
        }
        return {};
    }

    std::istringstream input(command);
    std::string verb, extra;
    int x, y;
    if (!(input >> verb >> x) || verb != "move" || input.get() != ' '
        || !(input >> y) || (input >> extra))
        return "指令格式错误，落子用 move x y";
    if (player != turn) return "还没轮到你";
    if (!inside(x, y)) return "坐标超出棋盘";
    if (board[y][x] != Stone::Empty) return "这里已经有棋子";

    // 继续落子即放弃尚未完成的协商，避免对手不答复导致卡局。
    clearRequest();
    board[y][x] = player;
    moves.push_back({x, y, player});
    if (hasFive(x, y)) finish(player, Reason::Five);
    else if (moves.size() == Size * Size) finish(Stone::Empty, Reason::Full);
    else {
        turn = other(turn);
        deadline = now + TurnSeconds * 1000;
    }
    return {};
}
}
