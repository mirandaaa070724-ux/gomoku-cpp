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
constexpr COLORREF Paper = RGB(225, 235, 250);
constexpr COLORREF Rail = RGB(246, 242, 250);
constexpr COLORREF White = RGB(255, 253, 250);
constexpr COLORREF Ink = RGB(68, 53, 65);
constexpr COLORREF Muted = RGB(112, 101, 119);
constexpr COLORREF Border = RGB(180, 171, 190);
constexpr COLORREF Board = RGB(255, 240, 201);
constexpr COLORREF Line = RGB(151, 112, 101);

COLORREF Blend(COLORREF from, COLORREF to, int percent) {
    const int keep = 100 - percent;
    return RGB((GetRValue(from) * keep + GetRValue(to) * percent) / 100,
        (GetGValue(from) * keep + GetGValue(to) * percent) / 100,
        (GetBValue(from) * keep + GetBValue(to) * percent) / 100);
}

void Rounded(CDC& dc, CRect rect, COLORREF fill, COLORREF outline,
    int radius, int penWidth = 1) {
    CBrush brush(fill);
    CPen pen(PS_SOLID, penWidth, outline);
    CBrush* oldBrush = dc.SelectObject(&brush);
    CPen* oldPen = dc.SelectObject(&pen);
    dc.RoundRect(rect, CPoint(radius, radius));
    dc.SelectObject(oldPen);
    dc.SelectObject(oldBrush);
}

void Text(CDC& dc, const CString& value, CRect rect, CFont& font,
    COLORREF color, UINT format = DT_LEFT | DT_VCENTER | DT_SINGLELINE) {
    CFont* old = dc.SelectObject(&font);
    dc.SetTextColor(color);
    dc.SetBkMode(TRANSPARENT);
    dc.DrawText(value, rect, format);
    dc.SelectObject(old);
}

void Rule(CDC& dc, int x, int y, int width) {
    dc.FillSolidRect(x, y, width, 2, RGB(205, 190, 203));
}

void SetTextIfChanged(CWnd& control, const CString& text) {
    CString current;
    control.GetWindowText(current);
    if (current != text) control.SetWindowText(text);
}

void EnableIfChanged(CWnd& control, bool enabled) {
    if (!!control.IsWindowEnabled() != enabled) control.EnableWindow(enabled);
}

CString Side(Stone side) {
    switch (side) {
    case Stone::Black: return L"黑方";
    case Stone::White: return L"白方";
    default: return L"无";
    }
}
}

BEGIN_MESSAGE_MAP(IslandButton, CButton)
    ON_WM_MOUSEMOVE()
    ON_WM_MOUSELEAVE()
END_MESSAGE_MAP()

void IslandButton::OnMouseMove(UINT flags, CPoint point) {
    if (!hot_) {
        hot_ = true;
        TRACKMOUSEEVENT track{ sizeof(track), TME_LEAVE, m_hWnd, 0 };
        TrackMouseEvent(&track);
        Invalidate(FALSE);
    }
    CButton::OnMouseMove(flags, point);
}

void IslandButton::OnMouseLeave() {
    hot_ = false;
    Invalidate(FALSE);
    CButton::OnMouseLeave();
}

void IslandButton::DrawItem(LPDRAWITEMSTRUCT item) {
    CDC dc;
    dc.Attach(item->hDC);
    CRect rect(item->rcItem);
    const bool enabled = (item->itemState & ODS_DISABLED) == 0;
    const bool pressed = (item->itemState & ODS_SELECTED) != 0;
    dc.FillSolidRect(rect, Rail);
    COLORREF fill = White, edge = Ink, shadow = RGB(171, 151, 174);
    switch (tone_) {
    case Tone::Primary:
        fill = RGB(163, 197, 246); shadow = RGB(95, 131, 192);
        break;
    case Tone::Gentle:
        fill = RGB(185, 226, 188); shadow = RGB(110, 169, 128); break;
    case Tone::Danger:
        fill = RGB(250, 179, 193); shadow = RGB(197, 112, 145); break;
    default: break;
    }
    if (!enabled) {
        fill = Blend(fill, Rail, 38);
        edge = RGB(152, 139, 155);
        shadow = Blend(shadow, Rail, 40);
    } else if (hot_ && !pressed) {
        fill = Blend(fill, White, 24);
    }
    const int depth = (std::max)(3, rect.Height() / 8);
    CRect base(rect);
    base.DeflateRect(2, 2);
    base.top += depth;
    Rounded(dc, base, shadow, edge, 19, 3);
    CRect body(base);
    body.OffsetRect(0, pressed ? -1 : -depth);
    Rounded(dc, body, fill, edge, 19, 3);
    if (enabled) {
        CRect shine(body);
        shine.DeflateRect(10, 5);
        shine.bottom = shine.top + 2;
        Rounded(dc, shine, Blend(fill, White, 60),
            Blend(fill, White, 60), 3);
    }
    CString label;
    GetWindowText(label);
    CFont* oldFont = dc.SelectObject(GetFont());
    dc.SetBkMode(TRANSPARENT);
    dc.SetTextColor(enabled ? Ink : RGB(112, 101, 119));
    dc.DrawText(label, body, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    dc.SelectObject(oldFont);
    if (item->itemState & ODS_FOCUS) {
        CRect focus(body);
        focus.DeflateRect(5, 5);
        dc.DrawFocusRect(focus);
    }
    dc.Detach();
}

BEGIN_MESSAGE_MAP(MainWindow, CFrameWnd)
    ON_WM_CREATE()
    ON_WM_DESTROY()
    ON_WM_SIZE()
    ON_WM_PAINT()
    ON_WM_LBUTTONUP()
    ON_WM_TIMER()
    ON_WM_CTLCOLOR()
    ON_WM_GETMINMAXINFO()
    ON_CONTROL_RANGE(BN_CLICKED, Host, Play, &MainWindow::OnCommandButton)
END_MESSAGE_MAP()

MainWindow::MainWindow() {
    Create(nullptr, L"五子棋 · 联机对弈", WS_OVERLAPPEDWINDOW,
        CRect(80, 60, 1240, 900));
}

int MainWindow::OnCreate(LPCREATESTRUCT createStruct) {
    if (CFrameWnd::OnCreate(createStruct) == -1) return -1;
    CRect empty(0, 0, 0, 0);
    const DWORD label = WS_CHILD | WS_VISIBLE | SS_LEFT;
    const DWORD button = WS_CHILD | WS_VISIBLE | BS_OWNERDRAW;
    backgroundBrush_.CreateSolidBrush(Paper);
    railBrush_.CreateSolidBrush(Rail);
    inputBrush_.CreateSolidBrush(White);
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
    info->ptMinTrackSize.x = 950;
    info->ptMinTrackSize.y = 780;
    CFrameWnd::OnGetMinMaxInfo(info);
}

void MainWindow::UpdateFonts(int scale) {
    if (fontScale_ == scale) return;
    fontScale_ = scale;
    if (uiFont_.GetSafeHandle()) uiFont_.DeleteObject();
    if (titleFont_.GetSafeHandle()) titleFont_.DeleteObject();
    if (headingFont_.GetSafeHandle()) headingFont_.DeleteObject();
    auto createFont = [scale](CFont& font, int pixels, LONG weight) {
        LOGFONT spec{};
        spec.lfHeight = -(std::max)(1, pixels * scale / 100);
        spec.lfWeight = weight;
        spec.lfCharSet = DEFAULT_CHARSET;
        wcscpy_s(spec.lfFaceName, L"Microsoft YaHei UI");
        font.CreateFontIndirect(&spec);
    };
    createFont(uiFont_, 18, FW_NORMAL);
    createFont(titleFont_, 38, FW_NORMAL);
    createFont(headingFont_, 22, FW_NORMAL);
    CWnd* controls[] = { &status_, &connection_, &timer_,
        &request_, &address_, &chatHistory_, &chatInput_, &host_, &join_,
        &leave_, &start_, &undo_, &draw_, &resign_, &accept_, &decline_,
        &sendChat_, &replayToggle_, &previous_, &next_, &play_ };
    for (CWnd* control : controls) control->SetFont(&uiFont_, FALSE);
    timer_.SetFont(&headingFont_, FALSE);
}

void MainWindow::Layout() {
    CRect client;
    GetClientRect(&client);
    const int w = client.Width(), h = client.Height();
    const int scale = (std::max)(90, (std::min)({ 135, w * 100 / 1100,
        h * 100 / 760 }));
    layoutScale_ = scale;
    UpdateFonts(scale);
    auto s = [scale](int value) { return value * scale / 100; };
    const int side = s(400), margin = s(24);
    const int x = w - side - margin;
    sidebarX_ = x;
    const CRect old = boardArea_;
    const int boardSize = (std::min)(x - margin - s(38), h - s(155));
    const int boardX = margin + (x - margin - s(28) - boardSize) / 2;
    const int boardY = s(88) + (h - s(150) - boardSize) / 2;
    boardArea_.SetRect(boardX, boardY, boardX + boardSize, boardY + boardSize);
    gap_ = (boardSize - s(60)) / (Size - 1);
    boardOrigin_ = CPoint(boardArea_.left + (boardArea_.Width() - gap_ * 14) / 2,
        boardArea_.top + (boardArea_.Height() - gap_ * 14) / 2);
    const int sw = side, gap = s(10), third = (sw - 2 * gap) / 3;
    connection_.MoveWindow(boardX, s(58), boardSize, s(24));
    status_.MoveWindow(boardX, h - s(42), boardSize, s(28));
    timer_.MoveWindow(x, s(19), sw, s(42));
    address_.MoveWindow(x, s(99), sw, s(34));
    host_.MoveWindow(x, s(141), third, s(40));
    join_.MoveWindow(x + third + gap, s(141), third, s(40));
    leave_.MoveWindow(x + 2 * (third + gap), s(141), third, s(40));
    start_.MoveWindow(x, s(237), sw, s(43));
    undo_.MoveWindow(x, s(289), third, s(40));
    draw_.MoveWindow(x + third + gap, s(289), third, s(40));
    resign_.MoveWindow(x + 2 * (third + gap), s(289), third, s(40));
    request_.MoveWindow(x, s(341), sw, s(22));
    accept_.MoveWindow(x, s(367), (sw - gap) / 2, s(38));
    decline_.MoveWindow(x + (sw + gap) / 2, s(367), (sw - gap) / 2, s(38));
    replayToggle_.MoveWindow(x, s(458), sw, s(40));
    previous_.MoveWindow(x, s(507), third, s(40));
    play_.MoveWindow(x + third + gap, s(507), third, s(40));
    next_.MoveWindow(x + 2 * (third + gap), s(507), third, s(40));
    const int chatTop = s(594), chatBottom = h - s(66);
    chatHistory_.MoveWindow(x, chatTop, sw, (std::max)(s(55), chatBottom - chatTop));
    chatInput_.MoveWindow(x, h - s(56), sw - s(92), s(38));
    sendChat_.MoveWindow(x + sw - s(84), h - s(57), s(84), s(41));
    InvalidateRect(old, FALSE);
    Invalidate(FALSE);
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
    buffer.FillSolidRect(client, Paper);
    const int scale = layoutScale_;
    auto s = [scale](int value) { return value * scale / 100; };
    CRect header(boardArea_.left, s(11), boardArea_.right, s(55));
    Text(buffer, L"五子棋", header, titleFont_, Ink);
    const int x = sidebarX_;
    const int sw = client.right - x - s(24);
    CRect rail(x - s(15), 0, client.right, client.bottom);
    buffer.FillSolidRect(rail, Rail);
    buffer.FillSolidRect(x - s(15), 0, s(2), client.bottom,
        RGB(219, 208, 222));
    CRect section(x, s(70), x + sw, s(96));
    Text(buffer, L"联机房间", section, headingFont_, Ink);
    Rule(buffer, x, s(194), sw);
    section.SetRect(x, s(206), x + sw, s(231));
    Text(buffer, L"本局操作", section, headingFont_, Ink);
    Rule(buffer, x, s(419), sw);
    section.SetRect(x, s(428), x + sw, s(453));
    Text(buffer, L"棋谱回放", section, headingFont_, Ink);
    Rule(buffer, x, s(560), sw);
    section.SetRect(x, s(568), x + sw, s(592));
    Text(buffer, L"对局聊天", section, headingFont_, Ink);
    DrawBoard(buffer, boardArea_);
    if (resultVisible_) {
        CRect notice(boardArea_);
        notice.DeflateRect(s(18), 0);
        notice.top = notice.bottom - s(104);
        notice.bottom -= s(16);
        const bool victory = net_.game().winner == net_.me() &&
            net_.game().winner != Stone::Empty;
        const COLORREF fill = victory ? RGB(225, 246, 229) : White;
        Rounded(buffer, notice, fill, Ink, s(14), 2);
        CRect line(notice);
        line.DeflateRect(s(16), 0);
        line.bottom = line.top + s(43);
        Text(buffer, resultTitle_, line, headingFont_, Ink, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        line.top = line.bottom;
        line.bottom = notice.bottom - s(7);
        Text(buffer, resultDetail_, line, uiFont_, Muted, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }
    paint.BitBlt(0, 0, client.Width(), client.Height(), &buffer, 0, 0, SRCCOPY);
    buffer.SelectObject(oldBitmap);
}

HBRUSH MainWindow::OnCtlColor(CDC* dc, CWnd* wnd, UINT color) {
    const HWND handle = wnd->GetSafeHwnd();
    if (handle == chatHistory_.GetSafeHwnd() ||
        handle == chatInput_.GetSafeHwnd() ||
        handle == address_.GetSafeHwnd()) {
        dc->SetTextColor(Ink);
        dc->SetBkColor(White);
        return inputBrush_;
    }
    dc->SetTextColor(handle == request_.GetSafeHwnd()
        ? RGB(165, 83, 105) : (handle == connection_.GetSafeHwnd()
            ? Muted : Ink));
    if (color == CTLCOLOR_EDIT) {
        dc->SetBkColor(White);
        return inputBrush_;
    }
    if (color == CTLCOLOR_STATIC) {
        const bool onRail = handle == timer_.GetSafeHwnd() ||
            handle == request_.GetSafeHwnd();
        dc->SetBkColor(onRail ? Rail : Paper);
        return onRail ? railBrush_ : backgroundBrush_;
    }
    return CFrameWnd::OnCtlColor(dc, wnd, color);
}

void MainWindow::DrawBoard(CDC& dc, const CRect& area) {
    CRect shadow(area);
    shadow.OffsetRect(0, 5);
    Rounded(dc, shadow, RGB(170, 163, 187), Ink, 22, 2);
    Rounded(dc, area, RGB(250, 220, 164), Ink, 22, 2);
    CRect face(area);
    face.DeflateRect(7, 7);
    Rounded(dc, face, Board, RGB(189, 140, 116), 15, 2);
    CRect inner(face);
    inner.DeflateRect(5, 5);
    dc.Draw3dRect(inner, RGB(255, 249, 223), RGB(224, 186, 136));
    CPen grid(PS_SOLID, 1, Line);
    CPen* oldPen = dc.SelectObject(&grid);
    for (int i = 0; i < Size; ++i) {
        dc.MoveTo(boardOrigin_.x, boardOrigin_.y + i * gap_);
        dc.LineTo(boardOrigin_.x + 14 * gap_, boardOrigin_.y + i * gap_);
        dc.MoveTo(boardOrigin_.x + i * gap_, boardOrigin_.y);
        dc.LineTo(boardOrigin_.x + i * gap_, boardOrigin_.y + 14 * gap_);
    }
    dc.SelectObject(oldPen);
    CBrush marker(RGB(128, 91, 83));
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
        CBrush shadow(RGB(190, 158, 127));
        CBrush* previousBrush = dc.SelectObject(&shadow);
        CPen* previousPen = static_cast<CPen*>(dc.SelectStockObject(NULL_PEN));
        dc.Ellipse(px - r + 2, py - r + 3, px + r + 3, py + r + 4);
        dc.SelectObject(previousPen);
        dc.SelectObject(previousBrush);
        CBrush stone(color == Stone::Black ? RGB(72, 62, 82) : RGB(255, 253, 247));
        CPen edge(PS_SOLID, 2, color == Stone::Black ? Ink : RGB(144, 127, 139));
        previousBrush = dc.SelectObject(&stone);
        previousPen = dc.SelectObject(&edge);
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
    const Move* last = nullptr;
    if (inReplay_ && replayStep_ > 0) last = &replay_[replayStep_ - 1];
    else if (!inReplay_ && !game.moves.empty()) last = &game.moves.back();
    if (last) {
        CBrush dot(RGB(232, 110, 85));
        CBrush* previous = dc.SelectObject(&dot);
        CPen* previousPen = static_cast<CPen*>(dc.SelectStockObject(NULL_PEN));
        const int px = boardOrigin_.x + last->x * gap_;
        const int py = boardOrigin_.y + last->y * gap_;
        dc.Ellipse(px - 3, py - 3, px + 4, py + 4);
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
        if (resultVisible_ && GetTickCount64() >= resultUntil_) {
            resultVisible_ = false;
            InvalidateRect(boardArea_, FALSE);
        }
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
    const bool finished = lastPhase_ == Phase::Playing &&
        game.phase == Phase::Over;
    if (game.round != lastRound_ || game.phase != lastPhase_) {
        lastRound_ = game.round;
        lastPhase_ = game.phase;
        if (game.phase == Phase::Playing) {
            if (resultVisible_) {
                resultVisible_ = false;
                InvalidateRect(boardArea_, FALSE);
            }
            if (inReplay_) SetReplay(false);
        }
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
    SetTextIfChanged(connection_, connection);
    CString timer;
    if (game.phase == Phase::Playing) {
        timer.Format(L"%s落子  ·  %02d 秒", static_cast<LPCWSTR>(Side(game.turn)),
            net_.secondsLeft());
    } else {
        timer = L"联机五子棋";
    }
    SetTextIfChanged(timer_, timer);
    const CString status = StatusText();
    if (status != lastStatus_) {
        status_.SetWindowText(status);
        lastStatus_ = status;
    }
    const bool connected = net_.link() == Link::Connected;
    const bool playing = connected && game.phase == Phase::Playing;
    const bool incoming = playing && game.pending != Request::None &&
        game.requester != net_.me();
    EnableIfChanged(host_, net_.link() == Link::Offline);
    EnableIfChanged(join_, net_.link() == Link::Offline);
    EnableIfChanged(address_, net_.link() == Link::Offline);
    EnableIfChanged(leave_, net_.link() != Link::Offline);
    EnableIfChanged(start_, connected && net_.me() == Stone::Black &&
        game.phase != Phase::Playing);
    const bool canUndo = !game.moves.empty() &&
        !(game.moves.size() == 1 && net_.me() == Stone::White);
    EnableIfChanged(undo_, playing && game.pending == Request::None && canUndo);
    EnableIfChanged(draw_, playing && game.pending == Request::None);
    EnableIfChanged(resign_, playing);
    SetTextIfChanged(request_, incoming ?
        (game.pending == Request::Undo ? L"对手请求悔棋" : L"对手请求和棋") :
        (game.pending == Request::None ? L"" : L"等待对手答复"));
    EnableIfChanged(accept_, incoming);
    EnableIfChanged(decline_, incoming);
    EnableIfChanged(sendChat_, connected);
    EnableIfChanged(chatInput_, connected);
    EnableIfChanged(replayToggle_, inReplay_ || (game.phase == Phase::Over &&
        !game.moves.empty()));
    SetTextIfChanged(replayToggle_, inReplay_ ? L"退出回放" : L"查看回放");
    EnableIfChanged(previous_, inReplay_ && replayStep_ > 0);
    EnableIfChanged(next_, inReplay_ && replayStep_ < replay_.size());
    EnableIfChanged(play_, inReplay_ && (autoPlay_ || replayStep_ < replay_.size()));
    if (lastBoardMoves_ != game.moves.size() || lastReplayStep_ != replayStep_ ||
        lastBoardReplay_ != inReplay_) {
        lastBoardMoves_ = game.moves.size();
        lastReplayStep_ = replayStep_;
        lastBoardReplay_ = inReplay_;
        InvalidateRect(boardArea_, FALSE);
    }
    if (finished) {
        ShowGameResult();
    }
}

void MainWindow::ShowGameResult() {
    const Game& game = net_.game();
    if (game.reason == Reason::Disconnect) {
        resultTitle_ = L"连接中断";
        resultDetail_ = L"对手已断开连接，本局结束。";
    } else if (game.winner == Stone::Empty) {
        resultTitle_ = L"本局和棋";
        resultDetail_ = L"双方势均力敌，本局以和棋结束。";
    } else {
        resultTitle_ = game.winner == net_.me() ? L"你赢了！" : L"你输了";
        const wchar_t* reason = L"";
        switch (game.reason) {
        case Reason::Five: reason = L"五子连珠"; break;
        case Reason::Resign: reason = L"认输"; break;
        case Reason::Timeout: reason = L"超时"; break;
        default: break;
        }
        resultDetail_.Format(L"%s获胜 · %s", static_cast<LPCWSTR>(Side(game.winner)),
            reason);
    }
    resultVisible_ = true;
    resultUntil_ = GetTickCount64() + 6000;
    MessageBeep(game.winner == net_.me() && game.winner != Stone::Empty
        ? MB_ICONASTERISK : MB_ICONEXCLAMATION);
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
