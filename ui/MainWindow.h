#pragma once

#include <afxwin.h>
#include <vector>
#include "../core/Session.h"

class IslandButton : public CButton {
public:
    enum class Tone { Primary, Neutral, Gentle, Danger };
    explicit IslandButton(Tone tone = Tone::Neutral) : tone_(tone) {}
    void DrawItem(LPDRAWITEMSTRUCT item) override;

private:
    afx_msg void OnMouseMove(UINT flags, CPoint point);
    afx_msg void OnMouseLeave();
    DECLARE_MESSAGE_MAP()
    Tone tone_;
    bool hot_ = false;
};

class MainWindow : public CFrameWnd {
public:
    MainWindow();

protected:
    afx_msg int OnCreate(LPCREATESTRUCT createStruct);
    afx_msg void OnDestroy();
    afx_msg void OnSize(UINT type, int width, int height);
    afx_msg void OnPaint();
    afx_msg void OnLButtonUp(UINT flags, CPoint point);
    afx_msg void OnTimer(UINT_PTR id);
    afx_msg HBRUSH OnCtlColor(CDC* dc, CWnd* wnd, UINT color);
    afx_msg void OnCommandButton(UINT id);
    afx_msg void OnGetMinMaxInfo(MINMAXINFO* info);
    DECLARE_MESSAGE_MAP()

private:
    void Layout();
    void UpdateFonts(int scale);
    void DrawBoard(CDC& dc, const CRect& area);
    void Refresh();
    void ShowGameResult();
    void AppendMessage(const CString& text);
    void SetReplay(bool enabled);
    CString StatusText() const;
    static CString FromUtf8(const std::string& text);
    static std::string ToUtf8(const CString& text);

    gomoku::Session net_;
    std::vector<gomoku::Move> replay_;
    size_t replayStep_ = 0;
    bool inReplay_ = false;
    bool autoPlay_ = false;
    CRect boardArea_;
    bool resultVisible_ = false;
    ULONGLONG resultUntil_ = 0;
    CString resultTitle_;
    CString resultDetail_;
    CPoint boardOrigin_;
    int sidebarX_ = 0;
    int layoutScale_ = 100;
    int fontScale_ = 0;
    int gap_ = 32;
    int lastRound_ = 0;
    size_t lastBoardMoves_ = static_cast<size_t>(-1);
    size_t lastReplayStep_ = static_cast<size_t>(-1);
    bool lastBoardReplay_ = false;
    gomoku::Phase lastPhase_ = gomoku::Phase::Waiting;
    gomoku::Link lastLink_ = gomoku::Link::Offline;
    CString lastStatus_;
    CFont uiFont_;
    CFont titleFont_;
    CFont headingFont_;
    CBrush backgroundBrush_;
    CBrush railBrush_;
    CBrush inputBrush_;
    CStatic status_;
    CStatic connection_;
    CStatic timer_;
    CStatic request_;
    CEdit address_;
    CEdit chatHistory_;
    CEdit chatInput_;
    IslandButton host_{ IslandButton::Tone::Primary };
    IslandButton join_{ IslandButton::Tone::Primary };
    IslandButton leave_;
    IslandButton start_{ IslandButton::Tone::Primary };
    IslandButton undo_{ IslandButton::Tone::Gentle };
    IslandButton draw_;
    IslandButton resign_{ IslandButton::Tone::Danger };
    IslandButton accept_{ IslandButton::Tone::Gentle };
    IslandButton decline_{ IslandButton::Tone::Danger };
    IslandButton sendChat_{ IslandButton::Tone::Primary };
    IslandButton replayToggle_{ IslandButton::Tone::Primary };
    IslandButton previous_;
    IslandButton next_;
    IslandButton play_{ IslandButton::Tone::Primary };
};
