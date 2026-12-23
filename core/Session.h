#pragma once
#include "Game.h"
#include <memory>
#include <vector>

namespace gomoku {
enum class Link { Offline, Listening, Connecting, Connected };

// 一个窗口持有一个 Session。所有方法在同一个线程调用，无需自己写网络线程。
class Session {
public:
    Session();
    ~Session();
    bool host(int port = 45678);
    bool join(const std::string& ipv4, int port = 45678);
    void close();
    void poll(); // 定时器每 30~50 ms 调一次，收发、心跳和计时都在这里推进

    // start / move x y / undo / draw / yes / no / resign / chat 文本
    // 白方发出后等待服务端确认，两端始终按 game() 重画。
    void send(const std::string& command);
    void move(int x, int y);
    const Game& game() const;
    Link link() const;
    Stone me() const;
    std::string peer() const; // 对方 IPv4
    int secondsLeft() const;
    std::vector<std::string> takeMessages(); // UTF-8，取走未读消息、错误及提示
private:
    struct Impl;
    std::unique_ptr<Impl> p;
};
}
