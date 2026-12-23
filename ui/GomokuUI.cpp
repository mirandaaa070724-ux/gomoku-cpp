#include <afxwin.h>
#include "MainWindow.h"

class GomokuApp : public CWinApp {
public:
    BOOL InitInstance() override {
        CWinApp::InitInstance();
        auto* window = new MainWindow;
        m_pMainWnd = window;
        window->ShowWindow(SW_SHOW);
        window->UpdateWindow();
        return TRUE;
    }
};

GomokuApp theApp;
