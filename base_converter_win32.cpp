#include <windows.h>
#include <wincrypt.h>
#include <commdlg.h>
#include <shellapi.h>
#include <string>
#include <cwctype>
#include <cerrno>
#include <vector>

#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "comdlg32.lib")
#pragma comment(lib, "shell32.lib")

namespace {
    constexpr int ID_EDIT_BIN = 101;
    constexpr int ID_EDIT_DEC = 102;
    constexpr int ID_EDIT_HEX = 103;
    constexpr int ID_STATUS = 104;

    constexpr int ID_EDIT_PATH = 201;
    constexpr int ID_BUTTON_BROWSE = 202;
    constexpr int ID_BUTTON_MD5 = 203;
    constexpr int ID_EDIT_MD5 = 204;
    constexpr int ID_BUTTON_COPY = 205;

    HWND g_title = nullptr;
    HWND g_hint = nullptr;
    HWND g_sectionConvert = nullptr;
    HWND g_sectionMd5 = nullptr;

    HWND g_labelBin = nullptr;
    HWND g_labelDec = nullptr;
    HWND g_labelHex = nullptr;
    HWND g_editBin = nullptr;
    HWND g_editDec = nullptr;
    HWND g_editHex = nullptr;

    HWND g_pathLabel = nullptr;
    HWND g_editPath = nullptr;
    HWND g_btnBrowse = nullptr;
    HWND g_btnCalc = nullptr;
    HWND g_md5Label = nullptr;
    HWND g_editMd5 = nullptr;
    HWND g_btnCopy = nullptr;

    HWND g_status = nullptr;

    HFONT g_fontTitle = nullptr;
    HFONT g_fontBody = nullptr;
    HFONT g_fontStatus = nullptr;
    HFONT g_fontSection = nullptr;

    HBRUSH g_brushWindow = nullptr;
    HBRUSH g_brushEdit = nullptr;

    bool g_internalUpdate = false;
    COLORREF g_statusColor = RGB(40, 110, 70);

    std::wstring Trim(const std::wstring& text) {
        size_t start = 0;
        while (start < text.size() && iswspace(text[start])) {
            ++start;
        }
        size_t end = text.size();
        while (end > start && iswspace(text[end - 1])) {
            --end;
        }
        return text.substr(start, end - start);
    }

    std::wstring GetWindowTextString(HWND hWnd) {
        int len = GetWindowTextLengthW(hWnd);
        std::wstring value(static_cast<size_t>(len), L'\0');
        if (len > 0) {
            GetWindowTextW(hWnd, value.data(), len + 1);
        }
        return value;
    }

    bool ValidateForBase(const std::wstring& value, int base) {
        if (value.empty()) {
            return true;
        }

        for (wchar_t ch : value) {
            if (base == 2) {
                if (ch != L'0' && ch != L'1') {
                    return false;
                }
            } else if (base == 10) {
                if (!iswdigit(ch)) {
                    return false;
                }
            } else if (base == 16) {
                bool digit = (ch >= L'0' && ch <= L'9');
                bool lower = (ch >= L'a' && ch <= L'f');
                bool upper = (ch >= L'A' && ch <= L'F');
                if (!(digit || lower || upper)) {
                    return false;
                }
            }
        }
        return true;
    }

    bool ParseUnsigned(const std::wstring& value, int base, unsigned long long& out) {
        if (value.empty()) {
            return false;
        }

        errno = 0;
        wchar_t* endPtr = nullptr;
        const wchar_t* raw = value.c_str();
        unsigned long long number = wcstoull(raw, &endPtr, base);
        if (errno == ERANGE) {
            return false;
        }
        if (endPtr == raw || *endPtr != L'\0') {
            return false;
        }

        out = number;
        return true;
    }

    std::wstring ToBaseString(unsigned long long value, int base) {
        if (base == 10) {
            return std::to_wstring(value);
        }

        if (value == 0) {
            return L"0";
        }

        const wchar_t* chars = L"0123456789ABCDEF";
        std::wstring result;
        while (value > 0) {
            unsigned long long digit = value % static_cast<unsigned long long>(base);
            result.insert(result.begin(), chars[digit]);
            value /= static_cast<unsigned long long>(base);
        }
        return result;
    }

    const wchar_t* BaseName(int base) {
        if (base == 2) return L"二进制";
        if (base == 10) return L"十进制";
        return L"十六进制";
    }

    void SetStatus(const std::wstring& text, bool isError) {
        g_statusColor = isError ? RGB(186, 46, 46) : RGB(34, 112, 80);
        SetWindowTextW(g_status, text.c_str());
        InvalidateRect(g_status, nullptr, TRUE);
    }

    void SetEditText(HWND hEdit, const std::wstring& text) {
        SetWindowTextW(hEdit, text.c_str());
    }

    void ClearOtherFields(int activeId) {
        if (activeId != ID_EDIT_BIN) SetEditText(g_editBin, L"");
        if (activeId != ID_EDIT_DEC) SetEditText(g_editDec, L"");
        if (activeId != ID_EDIT_HEX) SetEditText(g_editHex, L"");
    }

    void ProcessBaseInput(int sourceId) {
        if (g_internalUpdate) {
            return;
        }

        HWND sourceEdit = nullptr;
        int base = 10;

        if (sourceId == ID_EDIT_BIN) {
            sourceEdit = g_editBin;
            base = 2;
        } else if (sourceId == ID_EDIT_DEC) {
            sourceEdit = g_editDec;
            base = 10;
        } else if (sourceId == ID_EDIT_HEX) {
            sourceEdit = g_editHex;
            base = 16;
        } else {
            return;
        }

        std::wstring raw = Trim(GetWindowTextString(sourceEdit));

        if (raw.empty()) {
            g_internalUpdate = true;
            ClearOtherFields(sourceId);
            g_internalUpdate = false;
            SetStatus(L"", false);
            return;
        }

        if (!ValidateForBase(raw, base)) {
            if (base == 2) {
                SetStatus(L"二进制仅允许输入 0 或 1。", true);
            } else if (base == 10) {
                SetStatus(L"十进制仅允许输入数字 0-9。", true);
            } else {
                SetStatus(L"十六进制仅允许输入 0-9 或 A-F。", true);
            }
            return;
        }

        unsigned long long value = 0;
        if (!ParseUnsigned(raw, base, value)) {
            SetStatus(L"数值过大，请输入 0 到 18446744073709551615。", true);
            return;
        }

        std::wstring bin = ToBaseString(value, 2);
        std::wstring dec = ToBaseString(value, 10);
        std::wstring hex = ToBaseString(value, 16);

        g_internalUpdate = true;
        SetEditText(g_editBin, bin);
        SetEditText(g_editDec, dec);
        SetEditText(g_editHex, hex);
        g_internalUpdate = false;

        std::wstring msg = std::wstring(BaseName(base)) + L"输入已同步到其余进制。";
        SetStatus(msg, false);
    }

    std::wstring WinErrorText(DWORD err) {
        LPWSTR buffer = nullptr;
        DWORD flags = FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS;
        DWORD len = FormatMessageW(flags, nullptr, err, 0, reinterpret_cast<LPWSTR>(&buffer), 0, nullptr);
        if (len == 0 || buffer == nullptr) {
            return L"系统错误代码: " + std::to_wstring(err);
        }

        std::wstring msg(buffer, len);
        LocalFree(buffer);
        while (!msg.empty() && (msg.back() == L'\r' || msg.back() == L'\n' || msg.back() == L' ')) {
            msg.pop_back();
        }
        return msg;
    }

    bool ComputeFileMd5(const std::wstring& filePath, std::wstring& outMd5, std::wstring& outErr) {
        HANDLE hFile = CreateFileW(
            filePath.c_str(),
            GENERIC_READ,
            FILE_SHARE_READ,
            nullptr,
            OPEN_EXISTING,
            FILE_ATTRIBUTE_NORMAL,
            nullptr
        );
        if (hFile == INVALID_HANDLE_VALUE) {
            outErr = L"打开文件失败: " + WinErrorText(GetLastError());
            return false;
        }

        HCRYPTPROV hProv = 0;
        HCRYPTHASH hHash = 0;
        bool ok = false;

        do {
            if (!CryptAcquireContextW(&hProv, nullptr, nullptr, PROV_RSA_FULL, CRYPT_VERIFYCONTEXT)) {
                outErr = L"初始化加密上下文失败。";
                break;
            }
            if (!CryptCreateHash(hProv, CALG_MD5, 0, 0, &hHash)) {
                outErr = L"创建MD5对象失败。";
                break;
            }

            std::vector<BYTE> buffer(8192);
            while (true) {
                DWORD bytesRead = 0;
                BOOL readOk = ReadFile(hFile, buffer.data(), static_cast<DWORD>(buffer.size()), &bytesRead, nullptr);
                if (!readOk) {
                    outErr = L"读取文件失败: " + WinErrorText(GetLastError());
                    break;
                }
                if (bytesRead == 0) {
                    break;
                }
                if (!CryptHashData(hHash, buffer.data(), bytesRead, 0)) {
                    outErr = L"读取文件时计算哈希失败。";
                    break;
                }
            }
            if (!outErr.empty()) {
                break;
            }

            BYTE hash[16] = {};
            DWORD hashLen = sizeof(hash);
            if (!CryptGetHashParam(hHash, HP_HASHVAL, hash, &hashLen, 0)) {
                outErr = L"获取MD5结果失败。";
                break;
            }

            const wchar_t* hexChars = L"0123456789ABCDEF";
            std::wstring md5;
            md5.reserve(hashLen * 2);
            for (DWORD i = 0; i < hashLen; ++i) {
                md5.push_back(hexChars[(hash[i] >> 4) & 0x0F]);
                md5.push_back(hexChars[hash[i] & 0x0F]);
            }

            outMd5 = md5;
            ok = true;
        } while (false);

        if (hHash) {
            CryptDestroyHash(hHash);
        }
        if (hProv) {
            CryptReleaseContext(hProv, 0);
        }
        CloseHandle(hFile);
        return ok;
    }

    bool CopyTextToClipboard(HWND hWnd, const std::wstring& text) {
        if (!OpenClipboard(hWnd)) {
            return false;
        }

        if (!EmptyClipboard()) {
            CloseClipboard();
            return false;
        }

        size_t bytes = (text.size() + 1) * sizeof(wchar_t);
        HGLOBAL hMem = GlobalAlloc(GMEM_MOVEABLE, bytes);
        if (!hMem) {
            CloseClipboard();
            return false;
        }

        void* ptr = GlobalLock(hMem);
        if (!ptr) {
            GlobalFree(hMem);
            CloseClipboard();
            return false;
        }

        memcpy(ptr, text.c_str(), bytes);
        GlobalUnlock(hMem);

        if (!SetClipboardData(CF_UNICODETEXT, hMem)) {
            GlobalFree(hMem);
            CloseClipboard();
            return false;
        }

        CloseClipboard();
        return true;
    }

    void OnBrowseClicked(HWND hWnd) {
        wchar_t fileName[4096] = L"";

        OPENFILENAMEW ofn{};
        ofn.lStructSize = sizeof(ofn);
        ofn.hwndOwner = hWnd;
        ofn.lpstrFile = fileName;
        ofn.nMaxFile = static_cast<DWORD>(sizeof(fileName) / sizeof(fileName[0]));
        ofn.lpstrFilter = L"所有文件 (*.*)\0*.*\0文本文件 (*.txt)\0*.txt\0\0";
        ofn.nFilterIndex = 1;
        ofn.Flags = OFN_PATHMUSTEXIST | OFN_FILEMUSTEXIST | OFN_EXPLORER;

        if (GetOpenFileNameW(&ofn)) {
            SetEditText(g_editPath, fileName);
            SetStatus(L"文件已选择，可点击“计算MD5”。", false);
        }
    }

    void OnCalcMd5Clicked() {
        std::wstring path = Trim(GetWindowTextString(g_editPath));
        if (path.empty()) {
            SetStatus(L"请先输入文件路径，或点击“浏览文件”。", true);
            return;
        }

        std::wstring md5;
        std::wstring err;
        if (!ComputeFileMd5(path, md5, err)) {
            SetEditText(g_editMd5, L"");
            SetStatus(L"MD5计算失败: " + err, true);
            return;
        }

        SetEditText(g_editMd5, md5);
        SetStatus(L"MD5计算完成。", false);
    }

    void OnCopyMd5Clicked(HWND hWnd) {
        std::wstring md5 = Trim(GetWindowTextString(g_editMd5));
        if (md5.empty()) {
            SetStatus(L"当前没有可复制的MD5。", true);
            return;
        }

        if (!CopyTextToClipboard(hWnd, md5)) {
            SetStatus(L"复制失败，请重试。", true);
            return;
        }

        SetStatus(L"MD5已复制到剪贴板。", false);
    }
}

LRESULT CALLBACK WndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
    case WM_CREATE: {
        g_fontTitle = CreateFontW(
            28, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
            CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI"
        );
        g_fontSection = CreateFontW(
            20, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
            CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI"
        );
        g_fontBody = CreateFontW(
            18, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
            CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI"
        );
        g_fontStatus = CreateFontW(
            18, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
            CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI"
        );

        g_brushWindow = CreateSolidBrush(RGB(244, 248, 255));
        g_brushEdit = CreateSolidBrush(RGB(255, 255, 255));

        g_title = CreateWindowW(L"STATIC", L"数值进制转换与文件校验工具",
            WS_CHILD | WS_VISIBLE,
            26, 14, 740, 38,
            hWnd, nullptr, nullptr, nullptr);

        g_hint = CreateWindowW(L"STATIC", L"支持二进制/十进制/十六进制实时互转，并可计算文件MD5",
            WS_CHILD | WS_VISIBLE,
            26, 52, 740, 24,
            hWnd, nullptr, nullptr, nullptr);

        g_sectionConvert = CreateWindowW(L"STATIC", L"数值进制转换",
            WS_CHILD | WS_VISIBLE,
            26, 86, 240, 28,
            hWnd, nullptr, nullptr, nullptr);

        g_labelBin = CreateWindowW(L"STATIC", L"二进制 (Binary)",
            WS_CHILD | WS_VISIBLE,
            26, 118, 220, 24,
            hWnd, nullptr, nullptr, nullptr);

        g_editBin = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
            WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
            26, 142, 720, 34,
            hWnd, reinterpret_cast<HMENU>(ID_EDIT_BIN), nullptr, nullptr);

        g_labelDec = CreateWindowW(L"STATIC", L"十进制 (Decimal)",
            WS_CHILD | WS_VISIBLE,
            26, 184, 220, 24,
            hWnd, nullptr, nullptr, nullptr);

        g_editDec = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
            WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
            26, 208, 720, 34,
            hWnd, reinterpret_cast<HMENU>(ID_EDIT_DEC), nullptr, nullptr);

        g_labelHex = CreateWindowW(L"STATIC", L"十六进制 (Hex)",
            WS_CHILD | WS_VISIBLE,
            26, 250, 220, 24,
            hWnd, nullptr, nullptr, nullptr);

        g_editHex = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
            WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
            26, 274, 720, 34,
            hWnd, reinterpret_cast<HMENU>(ID_EDIT_HEX), nullptr, nullptr);

        g_sectionMd5 = CreateWindowW(L"STATIC", L"文件MD5校验",
            WS_CHILD | WS_VISIBLE,
            26, 320, 240, 28,
            hWnd, nullptr, nullptr, nullptr);

        g_pathLabel = CreateWindowW(L"STATIC", L"文件路径",
            WS_CHILD | WS_VISIBLE,
            26, 352, 120, 24,
            hWnd, nullptr, nullptr, nullptr);

        g_editPath = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
            WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
            26, 376, 468, 34,
            hWnd, reinterpret_cast<HMENU>(ID_EDIT_PATH), nullptr, nullptr);

        g_btnBrowse = CreateWindowW(L"BUTTON", L"浏览文件",
            WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
            504, 376, 114, 34,
            hWnd, reinterpret_cast<HMENU>(ID_BUTTON_BROWSE), nullptr, nullptr);

        g_btnCalc = CreateWindowW(L"BUTTON", L"计算MD5",
            WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
            632, 376, 114, 34,
            hWnd, reinterpret_cast<HMENU>(ID_BUTTON_MD5), nullptr, nullptr);

        g_md5Label = CreateWindowW(L"STATIC", L"MD5结果",
            WS_CHILD | WS_VISIBLE,
            26, 420, 120, 24,
            hWnd, nullptr, nullptr, nullptr);

        g_editMd5 = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
            WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL | ES_READONLY,
            26, 444, 592, 34,
            hWnd, reinterpret_cast<HMENU>(ID_EDIT_MD5), nullptr, nullptr);

        g_btnCopy = CreateWindowW(L"BUTTON", L"复制MD5",
            WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
            632, 444, 114, 34,
            hWnd, reinterpret_cast<HMENU>(ID_BUTTON_COPY), nullptr, nullptr);

        g_status = CreateWindowW(L"STATIC", L"",
            WS_CHILD | WS_VISIBLE,
            26, 490, 720, 26,
            hWnd, reinterpret_cast<HMENU>(ID_STATUS), nullptr, nullptr);

        SendMessageW(g_title, WM_SETFONT, reinterpret_cast<WPARAM>(g_fontTitle), TRUE);
        SendMessageW(g_hint, WM_SETFONT, reinterpret_cast<WPARAM>(g_fontBody), TRUE);
        SendMessageW(g_sectionConvert, WM_SETFONT, reinterpret_cast<WPARAM>(g_fontSection), TRUE);
        SendMessageW(g_sectionMd5, WM_SETFONT, reinterpret_cast<WPARAM>(g_fontSection), TRUE);

        HWND bodyControls[] = {
            g_labelBin, g_editBin,
            g_labelDec, g_editDec,
            g_labelHex, g_editHex,
            g_pathLabel, g_editPath, g_btnBrowse, g_btnCalc,
            g_md5Label, g_editMd5, g_btnCopy
        };
        for (HWND ctrl : bodyControls) {
            SendMessageW(ctrl, WM_SETFONT, reinterpret_cast<WPARAM>(g_fontBody), TRUE);
        }
        SendMessageW(g_status, WM_SETFONT, reinterpret_cast<WPARAM>(g_fontStatus), TRUE);
        DragAcceptFiles(hWnd, TRUE);
        return 0;
    }
    case WM_COMMAND: {
        const int id = LOWORD(wParam);
        const int code = HIWORD(wParam);

        if (code == EN_CHANGE && (id == ID_EDIT_BIN || id == ID_EDIT_DEC || id == ID_EDIT_HEX)) {
            ProcessBaseInput(id);
            return 0;
        }

        if (id == ID_BUTTON_BROWSE && code == BN_CLICKED) {
            OnBrowseClicked(hWnd);
            return 0;
        }

        if (id == ID_BUTTON_MD5 && code == BN_CLICKED) {
            OnCalcMd5Clicked();
            return 0;
        }

        if (id == ID_BUTTON_COPY && code == BN_CLICKED) {
            OnCopyMd5Clicked(hWnd);
            return 0;
        }
        break;
    }
    case WM_CTLCOLORSTATIC: {
        HDC hdc = reinterpret_cast<HDC>(wParam);
        HWND hCtrl = reinterpret_cast<HWND>(lParam);
        SetBkColor(hdc, RGB(244, 248, 255));

        if (hCtrl == g_title) {
            SetTextColor(hdc, RGB(23, 61, 122));
            return reinterpret_cast<LRESULT>(g_brushWindow);
        }
        if (hCtrl == g_hint) {
            SetTextColor(hdc, RGB(96, 112, 140));
            return reinterpret_cast<LRESULT>(g_brushWindow);
        }
        if (hCtrl == g_sectionConvert || hCtrl == g_sectionMd5) {
            SetTextColor(hdc, RGB(28, 92, 150));
            return reinterpret_cast<LRESULT>(g_brushWindow);
        }
        if (hCtrl == g_labelBin || hCtrl == g_labelDec || hCtrl == g_labelHex ||
            hCtrl == g_pathLabel || hCtrl == g_md5Label) {
            SetTextColor(hdc, RGB(56, 80, 116));
            return reinterpret_cast<LRESULT>(g_brushWindow);
        }
        if (hCtrl == g_status) {
            SetTextColor(hdc, g_statusColor);
            return reinterpret_cast<LRESULT>(g_brushWindow);
        }

        return reinterpret_cast<LRESULT>(g_brushWindow);
    }
    case WM_CTLCOLOREDIT: {
        HDC hdc = reinterpret_cast<HDC>(wParam);
        SetBkColor(hdc, RGB(255, 255, 255));
        SetTextColor(hdc, RGB(24, 24, 24));
        return reinterpret_cast<LRESULT>(g_brushEdit);
    }
    case WM_DROPFILES: {
        HDROP hDrop = reinterpret_cast<HDROP>(wParam);
        wchar_t filePath[MAX_PATH] = L"";
        if (DragQueryFileW(hDrop, 0, filePath, MAX_PATH) > 0) {
            SetEditText(g_editPath, filePath);
            OnCalcMd5Clicked();
        } else {
            SetStatus(L"未能读取拖拽文件路径。", true);
        }
        DragFinish(hDrop);
        return 0;
    }
    case WM_DESTROY:
        DragAcceptFiles(hWnd, FALSE);
        if (g_fontTitle) {
            DeleteObject(g_fontTitle);
            g_fontTitle = nullptr;
        }
        if (g_fontSection) {
            DeleteObject(g_fontSection);
            g_fontSection = nullptr;
        }
        if (g_fontBody) {
            DeleteObject(g_fontBody);
            g_fontBody = nullptr;
        }
        if (g_fontStatus) {
            DeleteObject(g_fontStatus);
            g_fontStatus = nullptr;
        }
        if (g_brushWindow) {
            DeleteObject(g_brushWindow);
            g_brushWindow = nullptr;
        }
        if (g_brushEdit) {
            DeleteObject(g_brushEdit);
            g_brushEdit = nullptr;
        }
        PostQuitMessage(0);
        return 0;
    default:
        break;
    }

    return DefWindowProcW(hWnd, message, wParam, lParam);
}

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, PWSTR, int nCmdShow) {
    const wchar_t CLASS_NAME[] = L"FormalConverterMd5ToolClass";

    WNDCLASSW wc{};
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInstance;
    wc.lpszClassName = CLASS_NAME;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = CreateSolidBrush(RGB(244, 248, 255));

    if (!RegisterClassW(&wc)) {
        MessageBoxW(nullptr, L"窗口类注册失败。", L"错误", MB_ICONERROR | MB_OK);
        return 1;
    }

    HWND hWnd = CreateWindowExW(
        0,
        CLASS_NAME,
        L"数值进制转换与文件MD5校验工具",
        WS_OVERLAPPEDWINDOW & ~WS_MAXIMIZEBOX & ~WS_THICKFRAME,
        CW_USEDEFAULT, CW_USEDEFAULT, 790, 590,
        nullptr,
        nullptr,
        hInstance,
        nullptr
    );

    if (!hWnd) {
        MessageBoxW(nullptr, L"窗口创建失败。", L"错误", MB_ICONERROR | MB_OK);
        return 1;
    }

    ShowWindow(hWnd, nCmdShow);
    UpdateWindow(hWnd);

    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    return static_cast<int>(msg.wParam);
}





