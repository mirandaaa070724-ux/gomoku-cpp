#pragma once

#include <afxwin.h>
#include <vector>
#include "../core/Session.h"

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
    afx_msg void OnCommandButton(UINT id);
    afx_msg void OnGetMinMaxInfo(MINMAXINFO* info);
    DECLARE_MESSAGE_MAP()

private:
    void Layout();
    void DrawBoard(CDC& dc, const CRect& area);
    void Refresh();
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
    CPoint boardOrigin_;
    int gap_ = 32;
    int lastRound_ = 0;
    gomoku::Phase lastPhase_ = gomoku::Phase::Waiting;
    gomoku::Link lastLink_ = gomoku::Link::Offline;
    CString lastStatus_;
    CFont uiFont_;
    CStatic status_;
    CStatic connection_;
    CStatic timer_;
    CStatic request_;
    CEdit address_;
    CEdit chatHistory_;
    CEdit chatInput_;
    CButton host_;
    CButton join_;
    CButton leave_;
    CButton start_;
    CButton undo_;
    CButton draw_;
    CButton resign_;
    CButton accept_;
    CButton decline_;
    CButton sendChat_;
    CButton replayToggle_;
    CButton previous_;
    CButton next_;
    CButton play_;
};
