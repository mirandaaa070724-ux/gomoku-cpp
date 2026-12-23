#include "MainWindow.h"

#include <algorithm>
#include <cmath>
#include <iterator>

using namespace gomoku;

namespace {
enum : UINT {
    Host = 2001, Join, Leave, Start, Undo, Draw, Resign, Accept, Decline,
    SendChat, Replay, Previous, Next, Play
};
constexpr UINT_PTR PollTimer = 1;
constexpr UINT_PTR ReplayTimer = 2;
constexpr COLORREF Ink = RGB(38, 47, 48);
constexpr COLORREF Board = RGB(226, 193, 139);
constexpr COLORREF Line = RGB(117, 88, 57);

CString Side(Stone side) {
    switch (side) {
    case Stone::Black: return L"黑方";
    case Stone::White: return L"白方";
    default: return L"无";
    }
}
}

BEGIN_MESSAGE_MAP(MainWindow, CFrameWnd)
    ON_WM_CREATE()
    ON_WM_DESTROY()
    ON_WM_SIZE()
    ON_WM_PAINT()
    ON_WM_LBUTTONUP()
    ON_WM_TIMER()
    ON_WM_GETMINMAXINFO()
    ON_CONTROL_RANGE(BN_CLICKED, Host, Play, &MainWindow::OnCommandButton)
END_MESSAGE_MAP()

MainWindow::MainWindow() {
    Create(nullptr, L"联机五子棋", WS_OVERLAPPEDWINDOW,
        CRect(80, 60, 1130, 820));
}

int MainWindow::OnCreate(LPCREATESTRUCT createStruct) {
    if (CFrameWnd::OnCreate(createStruct) == -1) return -1;
    CRect empty(0, 0, 0, 0);
    const DWORD label = WS_CHILD | WS_VISIBLE | SS_LEFT;
    const DWORD button = WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON;
    uiFont_.CreatePointFont(100, L"Microsoft YaHei UI");
    status_.Create(L"", label, empty, this);
    connection_.Create(L"", label, empty, this);
    timer_.Create(L"", label, empty, this);
    request_.Create(L"", label, empty, this);
    address_.Create(WS_CHILD | WS_VISIBLE | WS_BORDER | ES_AUTOHSCROLL,
        empty, this, 2100);
    address_.SetWindowText(L"127.0.0.1");
    chatHistory_.Create(WS_CHILD | WS_VISIBLE | WS_BORDER | WS_VSCROLL |
        ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL, empty, this, 2101);
    chatInput_.Create(WS_CHILD | WS_VISIBLE | WS_BORDER | ES_AUTOHSCROLL,
        empty, this, 2102);
    host_.Create(L"创建房间", button, empty, this, Host);
    join_.Create(L"加入房间", button, empty, this, Join);
    leave_.Create(L"离开", button, empty, this, Leave);
    start_.Create(L"开始 / 再来一局", button, empty, this, Start);
    undo_.Create(L"悔棋", button, empty, this, Undo);
    draw_.Create(L"求和", button, empty, this, Draw);
    resign_.Create(L"认输", button, empty, this, Resign);
    accept_.Create(L"同意", button, empty, this, Accept);
    decline_.Create(L"拒绝", button, empty, this, Decline);
    sendChat_.Create(L"发送", button, empty, this, SendChat);
    replayToggle_.Create(L"查看回放", button, empty, this, Replay);
    previous_.Create(L"上一步", button, empty, this, Previous);
    next_.Create(L"下一步", button, empty, this, Next);
    play_.Create(L"自动播放", button, empty, this, Play);
    CWnd* controls[] = { &status_, &connection_, &timer_,
        &request_, &address_, &chatHistory_, &chatInput_, &host_, &join_,
        &leave_, &start_, &undo_, &draw_, &resign_, &accept_, &decline_,
        &sendChat_, &replayToggle_, &previous_, &next_, &play_ };
    for (CWnd* control : controls) {
        control->SetFont(&uiFont_);
    }
    SetTimer(PollTimer, 40, nullptr);
    Layout();
    Refresh();
    return 0;
}

void MainWindow::OnDestroy() {
    KillTimer(PollTimer);
    KillTimer(ReplayTimer);
    net_.close();
    CFrameWnd::OnDestroy();
}

void MainWindow::OnSize(UINT type, int width, int height) {
    CFrameWnd::OnSize(type, width, height);
    if (status_.GetSafeHwnd()) Layout();
}

void MainWindow::OnGetMinMaxInfo(MINMAXINFO* info) {
    info->ptMinTrackSize.x = 850;
    info->ptMinTrackSize.y = 720;
    CFrameWnd::OnGetMinMaxInfo(info);
}

void MainWindow::Layout() {
    CRect client;
    GetClientRect(&client);
    const int w = client.Width(), h = client.Height();
    const int side = 300, margin = 22;
    const int x = (std::max)(margin + 350, w - side - margin);
    const CRect old = boardArea_;
    boardArea_.SetRect(margin, 58, x - 18, h - 68);
    const int usable = (std::max)(280,
        (std::min)(boardArea_.Width(), boardArea_.Height()) - 48);
    gap_ = (std::max)(20, (std::min)(43, usable / (Size - 1)));
    boardOrigin_ = CPoint(boardArea_.left + (boardArea_.Width() - gap_ * 14) / 2,
        boardArea_.top + (boardArea_.Height() - gap_ * 14) / 2);
    const int sw = (std::max)(230, w - x - margin);
    connection_.MoveWindow(margin, 18, x - margin - 18, 26);
    status_.MoveWindow(margin, h - 46, x - margin - 18, 26);
    timer_.MoveWindow(x, 18, sw, 32);
    address_.MoveWindow(x, 66, sw, 30);
    const int third = (sw - 16) / 3;
    host_.MoveWindow(x, 104, third, 32);
    join_.MoveWindow(x + third + 8, 104, third, 32);
    leave_.MoveWindow(x + 2 * (third + 8), 104, third, 32);
    start_.MoveWindow(x, 150, sw, 34);
    undo_.MoveWindow(x, 194, third, 32);
    draw_.MoveWindow(x + third + 8, 194, third, 32);
    resign_.MoveWindow(x + 2 * (third + 8), 194, third, 32);
    request_.MoveWindow(x, 240, sw, 26);
    accept_.MoveWindow(x, 274, (sw - 8) / 2, 32);
    decline_.MoveWindow(x + (sw + 8) / 2, 274, (sw - 8) / 2, 32);
    replayToggle_.MoveWindow(x, 322, sw, 32);
    previous_.MoveWindow(x, 362, third, 32);
    play_.MoveWindow(x + third + 8, 362, third, 32);
    next_.MoveWindow(x + 2 * (third + 8), 362, third, 32);
    const int chatTop = 420;
    chatHistory_.MoveWindow(x, chatTop, sw, (std::max)(60, h - chatTop - 86));
    chatInput_.MoveWindow(x, h - 52, sw - 78, 30);
    sendChat_.MoveWindow(x + sw - 70, h - 52, 70, 30);
    InvalidateRect(old, FALSE);
    InvalidateRect(boardArea_, FALSE);
}

void MainWindow::OnPaint() {
    CPaintDC paint(this);
    CRect client;
    GetClientRect(&client);
    CDC buffer;
    buffer.CreateCompatibleDC(&paint);
    CBitmap bitmap;
    bitmap.CreateCompatibleBitmap(&paint, client.Width(), client.Height());
    CBitmap* oldBitmap = buffer.SelectObject(&bitmap);
    buffer.FillSolidRect(client, RGB(245, 247, 246));
    DrawBoard(buffer, boardArea_);
    paint.BitBlt(0, 0, client.Width(), client.Height(), &buffer, 0, 0, SRCCOPY);
    buffer.SelectObject(oldBitmap);
}

void MainWindow::DrawBoard(CDC& dc, const CRect& area) {
    dc.FillSolidRect(area, Board);
    CPen grid(PS_SOLID, 1, Line);
    CPen* oldPen = dc.SelectObject(&grid);
    for (int i = 0; i < Size; ++i) {
        dc.MoveTo(boardOrigin_.x, boardOrigin_.y + i * gap_);
        dc.LineTo(boardOrigin_.x + 14 * gap_, boardOrigin_.y + i * gap_);
        dc.MoveTo(boardOrigin_.x + i * gap_, boardOrigin_.y);
        dc.LineTo(boardOrigin_.x + i * gap_, boardOrigin_.y + 14 * gap_);
    }
    dc.SelectObject(oldPen);
    CBrush marker(Line);
    CBrush* oldBrush = dc.SelectObject(&marker);
    for (int y : { 3, 7, 11 }) for (int x : { 3, 7, 11 }) {
        int px = boardOrigin_.x + x * gap_, py = boardOrigin_.y + y * gap_;
        dc.Ellipse(px - 3, py - 3, px + 4, py + 4);
    }
    dc.SelectObject(oldBrush);

    const Game& game = net_.game();
    auto drawStone = [&](int x, int y, Stone color) {
        const int px = boardOrigin_.x + x * gap_, py = boardOrigin_.y + y * gap_;
        const int r = gap_ / 2 - 2;
        CBrush stone(color == Stone::Black ? RGB(33, 40, 42) : RGB(251, 250, 246));
        CPen edge(PS_SOLID, 1, color == Stone::Black ? Ink : RGB(130, 130, 124));
        CBrush* previousBrush = dc.SelectObject(&stone);
        CPen* previousPen = dc.SelectObject(&edge);
        dc.Ellipse(px - r, py - r, px + r + 1, py + r + 1);
        dc.SelectObject(previousPen);
        dc.SelectObject(previousBrush);
    };
    if (inReplay_) {
        for (size_t i = 0; i < replayStep_; ++i)
            drawStone(replay_[i].x, replay_[i].y, replay_[i].color);
    } else {
        for (int y = 0; y < Size; ++y) for (int x = 0; x < Size; ++x) {
            const Stone color = game.cell(x, y);
            if (color != Stone::Empty) drawStone(x, y, color);
        }
    }
    if (inReplay_ && replayStep_ > 0) {
        const Move& move = replay_[replayStep_ - 1];
        CBrush* previous = static_cast<CBrush*>(dc.SelectStockObject(NULL_BRUSH));
        CPen ring(PS_SOLID, 2, RGB(195, 77, 51));
        CPen* previousPen = dc.SelectObject(&ring);
        const int px = boardOrigin_.x + move.x * gap_;
        const int py = boardOrigin_.y + move.y * gap_;
        dc.Ellipse(px - 6, py - 6, px + 7, py + 7);
        dc.SelectObject(previousPen);
        dc.SelectObject(previous);
    }
}

void MainWindow::OnLButtonUp(UINT flags, CPoint point) {
    CFrameWnd::OnLButtonUp(flags, point);
    const Game& game = net_.game();
    if (!boardArea_.PtInRect(point) || inReplay_ ||
        net_.link() != Link::Connected || game.phase != Phase::Playing ||
        game.turn != net_.me()) return;
    const int x = static_cast<int>(std::lround((point.x - boardOrigin_.x) / double(gap_)));
    const int y = static_cast<int>(std::lround((point.y - boardOrigin_.y) / double(gap_)));
    if (x < 0 || x >= Size || y < 0 || y >= Size ||
        game.cell(x, y) != Stone::Empty) return;
    const int dx = point.x - boardOrigin_.x - x * gap_;
    const int dy = point.y - boardOrigin_.y - y * gap_;
    if (dx * dx + dy * dy <= (gap_ / 2) * (gap_ / 2)) net_.move(x, y);
}

void MainWindow::OnTimer(UINT_PTR id) {
    if (id == PollTimer) {
        net_.poll();
        for (const auto& text : net_.takeMessages()) AppendMessage(FromUtf8(text));
        if (inReplay_ && net_.game().phase == Phase::Playing) SetReplay(false);
        Refresh();
    } else if (id == ReplayTimer && inReplay_) {
        if (replayStep_ < replay_.size()) {
            ++replayStep_;
            Refresh();
        } else {
            autoPlay_ = false;
            KillTimer(ReplayTimer);
            play_.SetWindowText(L"自动播放");
        }
    }
    CFrameWnd::OnTimer(id);
}

CString MainWindow::StatusText() const {
    const Game& game = net_.game();
    if (inReplay_) {
        CString text;
        text.Format(L"回放  %zu / %zu 手", replayStep_, replay_.size());
        return text;
    }
    if (game.phase == Phase::Waiting) return L"等待开局";
    if (game.phase == Phase::Playing) {
        CString text;
        text.Format(L"第 %d 局 · %zu 手 · 轮到%s", game.round,
            game.moves.size(), static_cast<LPCWSTR>(Side(game.turn)));
        return text;
    }
    CString result;
    if (game.reason == Reason::Disconnect) return L"连接中断 · 本局结束";
    if (game.reason == Reason::Draw || game.reason == Reason::Full) return L"本局和棋";
    const wchar_t* reason = L"";
    switch (game.reason) {
    case Reason::Five: reason = L"五连"; break;
    case Reason::Resign: reason = L"认输"; break;
    case Reason::Timeout: reason = L"超时"; break;
    default: break;
    }
    result.Format(L"%s获胜 · %s", static_cast<LPCWSTR>(Side(game.winner)), reason);
    return result;
}

void MainWindow::Refresh() {
    const Game& game = net_.game();
    if (game.round != lastRound_ || game.phase != lastPhase_) {
        lastRound_ = game.round;
        lastPhase_ = game.phase;
        if (game.phase == Phase::Playing && inReplay_) SetReplay(false);
    }
    if (net_.link() != lastLink_) lastLink_ = net_.link();
    CString connection;
    switch (net_.link()) {
    case Link::Offline: connection = L"未连接"; break;
    case Link::Listening: connection = L"正在等待对手连接"; break;
    case Link::Connecting: connection = L"正在连接"; break;
    case Link::Connected:
        connection.Format(L"已连接  ·  我是%s  ·  对手 %s",
            static_cast<LPCWSTR>(Side(net_.me())),
            static_cast<LPCWSTR>(FromUtf8(net_.peer())));
        break;
    }
    connection_.SetWindowText(connection);
    CString timer;
    if (game.phase == Phase::Playing) {
        timer.Format(L"%s落子  ·  %02d 秒", static_cast<LPCWSTR>(Side(game.turn)),
            net_.secondsLeft());
    } else {
        timer = L"联机五子棋";
    }
    timer_.SetWindowText(timer);
    const CString status = StatusText();
    if (status != lastStatus_) {
        status_.SetWindowText(status);
        lastStatus_ = status;
    }
    const bool connected = net_.link() == Link::Connected;
    const bool playing = connected && game.phase == Phase::Playing;
    const bool incoming = playing && game.pending != Request::None &&
        game.requester != net_.me();
    host_.EnableWindow(net_.link() == Link::Offline);
    join_.EnableWindow(net_.link() == Link::Offline);
    address_.EnableWindow(net_.link() == Link::Offline);
    leave_.EnableWindow(net_.link() != Link::Offline);
    start_.EnableWindow(connected && net_.me() == Stone::Black &&
        game.phase != Phase::Playing);
    const bool canUndo = !game.moves.empty() &&
        !(game.moves.size() == 1 && net_.me() == Stone::White);
    undo_.EnableWindow(playing && game.pending == Request::None && canUndo);
    draw_.EnableWindow(playing && game.pending == Request::None);
    resign_.EnableWindow(playing);
    request_.SetWindowText(incoming ?
        (game.pending == Request::Undo ? L"对手请求悔棋" : L"对手请求和棋") :
        (game.pending == Request::None ? L"" : L"等待对手答复"));
    accept_.EnableWindow(incoming);
    decline_.EnableWindow(incoming);
    sendChat_.EnableWindow(connected);
    chatInput_.EnableWindow(connected);
    replayToggle_.EnableWindow(inReplay_ || (game.phase == Phase::Over &&
        !game.moves.empty()));
    replayToggle_.SetWindowText(inReplay_ ? L"退出回放" : L"查看回放");
    previous_.EnableWindow(inReplay_ && replayStep_ > 0);
    next_.EnableWindow(inReplay_ && replayStep_ < replay_.size());
    play_.EnableWindow(inReplay_ && (autoPlay_ || replayStep_ < replay_.size()));
    InvalidateRect(boardArea_, FALSE);
}

void MainWindow::AppendMessage(const CString& text) {
    chatHistory_.SetSel(-1, -1);
    chatHistory_.ReplaceSel(text + L"\r\n");
}

void MainWindow::SetReplay(bool enabled) {
    inReplay_ = enabled;
    autoPlay_ = false;
    KillTimer(ReplayTimer);
    play_.SetWindowText(L"自动播放");
    if (enabled) {
        const auto& moves = net_.game().moves;
        replay_.assign(moves.begin(), moves.end());
        replayStep_ = 0;
    } else {
        replay_.clear();
        replayStep_ = 0;
    }
    Refresh();
}

void MainWindow::OnCommandButton(UINT id) {
    const bool playing = net_.link() == Link::Connected &&
        net_.game().phase == Phase::Playing;
    switch (id) {
    case Host:
        if (!net_.host()) AppendMessage(L"创建房间失败，请检查端口是否被占用。");
        break;
    case Join: {
        CString address;
        address_.GetWindowTextW(address);
        address.Trim();
        if (!net_.join(ToUtf8(address)))
            AppendMessage(L"加入失败，请检查 IPv4 地址。");
        break;
    }
    case Leave:
        net_.close();
        SetReplay(false);
        AppendMessage(L"已离开房间。");
        break;
    case Start: if (net_.me() == Stone::Black) net_.send("start"); break;
    case Undo: if (playing) net_.send("undo"); break;
    case Draw: if (playing) net_.send("draw"); break;
    case Resign:
        if (playing && AfxMessageBox(L"确定认输并结束本局吗？",
            MB_YESNO | MB_ICONQUESTION) == IDYES) net_.send("resign");
        break;
    case Accept:
        if (playing && net_.game().pending != Request::None &&
            net_.game().requester != net_.me()) net_.send("yes");
        break;
    case Decline:
        if (playing && net_.game().pending != Request::None &&
            net_.game().requester != net_.me()) net_.send("no");
        break;
    case SendChat: {
        if (net_.link() != Link::Connected) break;
        CString text;
        chatInput_.GetWindowTextW(text);
        text.Trim();
        const std::string utf8 = ToUtf8(text);
        if (utf8.empty()) break;
        if (utf8.size() > 500) {
            AppendMessage(L"消息过长，请缩短后发送。");
            break;
        }
        net_.send("chat " + utf8);
        chatInput_.SetWindowText(L"");
        break;
    }
    case Replay:
        if (inReplay_) SetReplay(false);
        else if (net_.game().phase == Phase::Over) SetReplay(true);
        break;
    case Previous: if (inReplay_ && replayStep_ > 0) --replayStep_; break;
    case Next: if (inReplay_ && replayStep_ < replay_.size()) ++replayStep_; break;
    case Play:
        if (!inReplay_) break;
        autoPlay_ = !autoPlay_;
        if (autoPlay_) SetTimer(ReplayTimer, 600, nullptr);
        else KillTimer(ReplayTimer);
        play_.SetWindowText(autoPlay_ ? L"暂停" : L"自动播放");
        break;
    }
    Refresh();
}

CString MainWindow::FromUtf8(const std::string& text) {
    if (text.empty()) return L"";
    const int length = MultiByteToWideChar(CP_UTF8, 0, text.data(),
        static_cast<int>(text.size()), nullptr, 0);
    if (length <= 0) return L"";
    CString value;
    wchar_t* buffer = value.GetBuffer(length);
    MultiByteToWideChar(CP_UTF8, 0, text.data(),
        static_cast<int>(text.size()), buffer, length);
    value.ReleaseBuffer(length);
    return value;
}

std::string MainWindow::ToUtf8(const CString& text) {
    if (text.IsEmpty()) return {};
    const int length = WideCharToMultiByte(CP_UTF8, 0, text, text.GetLength(),
        nullptr, 0, nullptr, nullptr);
    if (length <= 0) return {};
    std::string value(static_cast<size_t>(length), '\0');
    WideCharToMultiByte(CP_UTF8, 0, text, text.GetLength(),
        value.data(), length, nullptr, nullptr);
    return value;
}
