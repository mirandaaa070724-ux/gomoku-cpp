#include "Session.h"
#include "Protocol.h"
#include <winsock2.h>
#include <ws2tcpip.h>
#include <chrono>
#include <sstream>
#pragma comment(lib, "Ws2_32.lib")

namespace gomoku {
static Millis clockMs() {
    using namespace std::chrono;
    return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}

static bool nonblocking(SOCKET s) {
    u_long enabled = 1;
    return ioctlsocket(s, FIONBIO, &enabled) == 0;
}

static bool validLine(const std::string& line) {
    if (line.empty() || line.size() > 1024) return false;
    for (unsigned char c : line)
        if (c < 32 || c == 127) return false;
    return MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, line.data(),
                               int(line.size()), nullptr, 0) > 0;
}

struct Session::Impl {
    bool initialized = false;
    SOCKET sock = INVALID_SOCKET;
    Link link = Link::Offline;
    Stone me = Stone::Empty;
    Game game;
    int revision = 0;
    Millis lastRead = 0, lastPing = 0;
    std::string peer, input, output;
    std::vector<std::string> messages;

    void note(const std::string& message) {
        if (messages.size() >= 200) messages.erase(messages.begin());
        messages.push_back(message);
    }

    bool stop(const std::string& message) {
        if (sock != INVALID_SOCKET) closesocket(sock);
        sock = INVALID_SOCKET;
        link = Link::Offline;
        game.disconnected();
        input.clear();
        output.clear();
        peer.clear();
        if (!message.empty()) note(message);
        return false;
    }

    void queue(const std::string& line) {
        if (output.size() + line.size() + 1 > 65536) {
            stop("发送积压过多，连接已关闭");
            return;
        }
        output += line + "\n";
    }

    bool open(Stone side, const std::string& address, int port) {
        if (link != Link::Offline) {
            note("请先关闭现有连接");
            return false;
        }
        messages.clear();
        if (!initialized || port < 1 || port > 65535) return stop("网络初始化失败或端口无效");
        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_port = htons(static_cast<unsigned short>(port));
        if (inet_pton(AF_INET, address.c_str(), &addr.sin_addr) != 1)
            return stop("请填写正确的 IPv4 地址");
        sock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        if (sock == INVALID_SOCKET || !nonblocking(sock)) return stop("创建套接字失败");
        me = side;
        game = Game{};
        revision = 0;
        if (me == Stone::Black) {
            if (bind(sock, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0 || listen(sock, 1) != 0)
                return stop("监听失败，请检查端口是否被占用");
            link = Link::Listening;
            note("黑方等待连接，端口 " + std::to_string(port));
        } else {
            peer = address;
            lastRead = clockMs();
            link = Link::Connecting;
            if (connect(sock, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == 0)
                connected(lastRead);
            else if (WSAGetLastError() != WSAEWOULDBLOCK) return stop("连接失败");
        }
        return true;
    }

    void connected(Millis now) {
        link = Link::Connected;
        lastRead = lastPing = now;
        note("已连接 " + peer + "，等待黑方开局");
        if (me == Stone::Black) queue(snapshot(game, revision, now));
    }

    void tryConnect(Millis now) {
        if (link == Link::Listening) {
            sockaddr_in addr{};
            int length = sizeof(addr);
            SOCKET client = accept(sock, reinterpret_cast<sockaddr*>(&addr), &length);
            if (client == INVALID_SOCKET) {
                if (WSAGetLastError() != WSAEWOULDBLOCK) stop("接受连接失败");
                return;
            }
            closesocket(sock); // 单桌双人，接入后关闭监听
            sock = client;
            if (!nonblocking(sock)) {
                stop("无法设置非阻塞模式");
                return;
            }
            char ip[INET_ADDRSTRLEN]{};
            inet_ntop(AF_INET, &addr.sin_addr, ip, sizeof(ip));
            peer = ip;
            connected(now);
        } else if (link == Link::Connecting) {
            fd_set ready{}, failed{};
            FD_SET(sock, &ready);
            FD_SET(sock, &failed);
            timeval noWait{};
            int n = select(0, nullptr, &ready, &failed, &noWait);
            if (n < 0 || FD_ISSET(sock, &failed)) stop("连接失败，请确认黑方已监听");
            else if (FD_ISSET(sock, &ready)) connected(now);
            else if (now - lastRead >= 8000) stop("连接超时");
        }
    }

    void publish(Millis now) {
        queue(snapshot(game, ++revision, now));
    }

    void judge(Stone side, const std::string& cmd, Millis now) {
        bool playing = game.phase == Phase::Playing;
        std::string error = game.act(side, cmd, now);
        if (error.empty() || (playing && game.reason == Reason::Timeout)) publish(now);
        if (!error.empty() && link == Link::Connected) {
            if (side == Stone::White) queue("ERR " + error);
            else note(error);
        }
    }

    void chat(Stone sender, const std::string& text) {
        const std::string label = sender == Stone::Black ? "黑方说　" : "白方说　";
        note(label + text);
    }

    void handle(const std::string& line, Millis now) {
        if (!validLine(line)) {
            stop("收到无效数据");
            return;
        }
        lastRead = now;
        if (line == "PING") return;
        if (line.rfind("CHAT ", 0) == 0 && line.size() > 5 && line.size() <= 517) {
            chat(me == Stone::Black ? Stone::White : Stone::Black, line.substr(5));
            return;
        }
        if (me == Stone::White) {
            if (line.rfind("ERR ", 0) == 0) note(line.substr(4));
            else if (!readSnapshot(line, game, revision, now)) stop("棋局数据无效，已停止同步");
            return;
        }

        // 只接受当前版本的操作，防止慢到的同意指令错误地作用于下一次请求。
        std::istringstream in(line);
        std::string tag, cmd;
        int version;
        if (!(in >> tag >> version) || tag != "DO" || in.get() != ' ' || !std::getline(in, cmd))
            stop("操作数据无效");
        else if (version != revision) queue("ERR 棋局已更新，请确认后重试");
        else judge(Stone::White, cmd, now);
    }

    void poll() {
        Millis now = clockMs();
        if (link != Link::Connected) tryConnect(now);
        if (link != Link::Connected) return;
        if (me == Stone::Black && game.checkTimeout(now)) publish(now);
        if (link != Link::Connected) return;

        // TCP 不保留消息边界。一次读取可能只有半行，也可能包含多行。
        char data[4096];
        int count = recv(sock, data, sizeof(data), 0);
        if (count == 0 || (count < 0 && WSAGetLastError() != WSAEWOULDBLOCK)) {
            stop("对方已断开连接");
            return;
        }
        if (count > 0) input.append(data, count);
        size_t pos;
        while ((pos = input.find('\n')) != std::string::npos) {
            std::string line = input.substr(0, pos);
            input.erase(0, pos + 1);
            handle(line, clockMs());
            if (link != Link::Connected) return;
        }
        if (input.size() > 1024 || now - lastRead >= 15000) {
            stop(input.size() > 1024 ? "消息过长" : "心跳超时，连接已断开");
            return;
        }
        if (now - lastPing >= 3000) {
            queue("PING");
            lastPing = now;
        }
        if (!output.empty()) {
            int sent = ::send(sock, output.data(), int(output.size()), 0);
            if (sent > 0) output.erase(0, sent);
            else if (sent == 0 || WSAGetLastError() != WSAEWOULDBLOCK) stop("发送失败，连接已关闭");
        }
    }
};

Session::Session() : p(new Impl) {
    WSADATA data{};
    p->initialized = WSAStartup(MAKEWORD(2, 2), &data) == 0;
}

Session::~Session() {
    close();
    if (p->initialized) WSACleanup();
}

bool Session::host(int port) { return p->open(Stone::Black, "0.0.0.0", port); }
bool Session::join(const std::string& ip, int port) { return p->open(Stone::White, ip, port); }
void Session::close() { p->stop(""); }
void Session::poll() { p->poll(); }
const Game& Session::game() const { return p->game; }
Link Session::link() const { return p->link; }
Stone Session::me() const { return p->me; }
std::string Session::peer() const { return p->peer; }
int Session::secondsLeft() const { return p->game.secondsLeft(clockMs()); }

std::vector<std::string> Session::takeMessages() {
    std::vector<std::string> result;
    result.swap(p->messages);
    return result;
}

void Session::move(int x, int y) {
    send("move " + std::to_string(x) + " " + std::to_string(y));
}

void Session::send(const std::string& command) {
    if (p->link != Link::Connected) p->note("尚未连接");
    else if (!validLine(command) || command.size() > 517) p->note("指令无效或过长");
    else if (command.rfind("chat ", 0) == 0 && command.size() > 5) {
        p->queue("CHAT " + command.substr(5));
        if (p->link == Link::Connected) p->chat(p->me, command.substr(5));
    } else if (p->me == Stone::Black) p->judge(Stone::Black, command, clockMs());
    else p->queue("DO " + std::to_string(p->revision) + " " + command);
}
}
