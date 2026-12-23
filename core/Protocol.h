#pragma once
#include "Game.h"

namespace gomoku {
// 用完整的有效棋谱表示棋盘，每步两个字母。接收方校验完再替换原棋局。
std::string snapshot(const Game& game, int revision, Millis now);
bool readSnapshot(const std::string& line, Game& game, int& revision, Millis now);
}
