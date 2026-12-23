// 联调工具。队友的 GDI 项目只需添加 core 目录下的源文件。
#include "../core/Session.h"
#include <windows.h>
#include <iostream>
#include <iomanip>
#include <sstream>
#include <thread>
#include <mutex>
#include <queue>

using namespace gomoku;

static const char* nameOf(Stone color) {
    return color == Stone::Black ? "黑方" : color == Stone::White ? "白方" : "无";
}

static void printBoard(const Game& g, int steps) {
    char board[Size][Size]{};
    int n = 0;
    for (const Move& m : g.moves) {
        if (n++ >= steps) break;
        board[m.y][m.x] = m.color == Stone::Black ? 'X' : 'O';
    }
    std::cout << "   ";
    for (int x = 0; x < Size; ++x) std::cout << std::setw(3) << x;
    std::cout << "\n";
    for (int y = 0; y < Size; ++y) {
        std::cout << std::setw(3) << y;
        for (char c : board[y]) std::cout << std::setw(3) << (c ? c : '.');
        std::cout << "\n";
    }
}

static std::string status(const Session& session) {
    const Game& g = session.game();
    if (g.phase == Phase::Waiting) return "等待开局";
    std::ostringstream out;
    out << "第 " << g.round << " 局  " << g.moves.size() << " 手  ";
    if (g.phase == Phase::Over) {
        const char* reasons[] = {"", "五连", "满盘", "双方同意和棋", "认输", "超时", "断线中止"};
        out << reasons[int(g.reason)] << "  ";
        if (g.winner != Stone::Empty) out << nameOf(g.winner) << "胜";
        else if (g.reason != Reason::Disconnect) out << "和棋";
    } else {
        out << "轮到" << nameOf(g.turn);
        if (g.pending != Request::None)
            out << "  " << nameOf(g.requester) << "申请"
                << (g.pending == Request::Undo ? "悔棋" : "和棋") << "，对手输入 yes 或 no";
    }
    return out.str();
}

// Windows 控制台用宽字符读取中文，重定向测试用 UTF-8。
static bool readLine(std::string& line) {
    HANDLE input = GetStdHandle(STD_INPUT_HANDLE);
    DWORD mode, count;
    if (!GetConsoleMode(input, &mode)) return bool(std::getline(std::cin, line));
    wchar_t buffer[1024];
    line.clear();
    do {
        if (!ReadConsoleW(input, buffer, 1024, &count, nullptr) || count == 0) return false;
        char bytes[4096];
        int len = WideCharToMultiByte(CP_UTF8, 0, buffer, int(count), bytes, sizeof(bytes), nullptr, nullptr);
        line.append(bytes, len);
    } while (line.find('\n') == std::string::npos);
    line.erase(line.find_first_of("\r\n"));
    return true;
}

int main(int argc, char** argv) {
    SetConsoleOutputCP(CP_UTF8);
    std::string ip;
    if (argc > 1) ip = argv[1];
    else {
        std::cout << "输入 host 创建黑方，或输入黑方 IPv4 加入（本机输入 127.0.0.1）\n" << std::flush;
        if (!readLine(ip)) return 1;
    }
    Session session;
    const bool host = ip == "host";
    bool ok = host ? session.host() : session.join(ip);
    if (!ok) {
        for (const auto& s : session.takeMessages()) std::cout << s << '\n';
        return 1;
    }
    std::cout << (host ? "你是黑方 X" : "你是白方 O")
              << "    左上角 (0,0)，先列后行，范围 0~14\n"
              << "start 开始或再来一局    move 7 7 落子    chat 你好 发消息\n"
              << "undo 悔棋    draw 求和    yes 同意    no 拒绝    resign 认输\n"
              << "show 查看棋盘和剩余时间    replay 3 查看第3手    quit 退出\n" << std::flush;

    // 等待键盘输入不能耽误计时。只把文本交给工作线程，棋局由它独占。
    std::mutex lock;
    std::queue<std::string> commands;
    std::thread worker([&] {
        std::string previous;
        int lastSeconds = -1;
        while (true) {
            session.poll();
            std::string cmd;
            {
                std::lock_guard<std::mutex> guard(lock);
                if (!commands.empty()) {
                    cmd = commands.front();
                    commands.pop();
                }
            }
            if (cmd == "quit") return;
            const Game& g = session.game();
            if (cmd.rfind("replay ", 0) == 0) {
                int step;
                std::string rest;
                std::istringstream input(cmd.substr(7));
                if ((input >> step) && !(input >> rest) && step >= 0 && step <= int(g.moves.size())) {
                    std::cout << "回放至第 " << step << " 手，show 返回现场\n";
                    printBoard(g, step);
                } else std::cout << "回放步数无效\n";
            } else if (!cmd.empty() && cmd != "show") session.send(cmd);

            for (const auto& s : session.takeMessages()) std::cout << s << '\n';
            std::string current = status(session);
            int left = session.secondsLeft();
            if (current != previous || cmd == "show") {
                if (g.phase != Phase::Waiting) printBoard(g, int(g.moves.size()));
                std::cout << current;
                if (g.phase == Phase::Playing) std::cout << "  剩余 " << left << " 秒";
                std::cout << "\n";
                previous = current;
            } else if (left != lastSeconds && left <= 10 && left > 0)
                std::cout << "剩余 " << left << " 秒\n";
            lastSeconds = left;
            std::cout.flush();
            Sleep(25);
        }
    });
    std::string command;
    do {
        if (!readLine(command)) command = "quit";
        std::lock_guard<std::mutex> guard(lock);
        commands.push(command);
    } while (command != "quit");
    worker.join();
}
