#include "Protocol.h"
#include <sstream>

namespace gomoku {
std::string snapshot(const Game& game, int revision, Millis now) {
    std::ostringstream out;
    Millis left = game.phase == Phase::Playing && game.deadline > now ? game.deadline - now : 0;
    out << "STATE " << revision << ' ' << game.round << ' ' << left << ' '
        << int(game.reason) << ' ' << int(game.winner) << ' '
        << int(game.pending) << ' ' << int(game.requester) << " -";
    for (const Move& m : game.moves)
        out << char('a' + m.x) << char('a' + m.y);
    return out.str();
}

bool readSnapshot(const std::string& line, Game& game, int& revision, Millis now) {
    std::istringstream in(line);
    std::string tag, record, extra;
    int version, round, left, why, win, ask, who;
    if (!(in >> tag >> version >> round >> left >> why >> win >> ask >> who >> record)
        || tag != "STATE" || (in >> extra) || version < revision || round < 0
        || left < 0 || left > TurnSeconds * 1000 || why < 0 || why > int(Reason::Timeout)
        || win < 0 || win > 2 || ask < 0 || ask > 2 || who < 0 || who > 2
        || record[0] != '-' || record.size() % 2 != 1 || record.size() > 1 + Size * Size * 2)
        return false;

    Game next;
    if (round > 0) {
        next.act(Stone::Black, "start", now);
        next.round = round;
    }
    for (size_t i = 1; i < record.size(); i += 2) {
        int x = record[i] - 'a', y = record[i + 1] - 'a';
        if (!next.act(next.turn, "move " + std::to_string(x) + " " + std::to_string(y), now).empty())
            return false;
    }
    // 五连、满盘应由棋谱本身产生。其余终局由服务端给出。
    Reason result = Reason(why);
    if (result == Reason::Draw || result == Reason::Resign || result == Reason::Timeout) {
        if (next.phase != Phase::Playing || (result == Reason::Draw) != (win == 0)
            || (result == Reason::Timeout && win == int(next.turn))) return false;
        next.phase = Phase::Over;
        next.reason = result;
        next.winner = Stone(win);
    }
    if (next.reason != result || int(next.winner) != win || (ask == 0) != (who == 0))
        return false;
    if (ask && !next.act(Stone(who), ask == 1 ? "undo" : "draw", now).empty()) return false;
    if (next.phase != Phase::Playing && left != 0) return false;
    next.deadline = now + left;
    game = std::move(next);
    revision = version;
    return true;
}
}
