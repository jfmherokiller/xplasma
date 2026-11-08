// SPDX-License-Identifier: GPL-3.0-or-later
/* xpmeasure -- GDI text metrics and the taskbar's Start button rectangle,
 * straight from XP. Not part of the pixel reference; it answers questions about
 * numbers the reference's BMPs don't carry.
 *
 *   xpmeasure.exe <outdir>
 *
 * Writes <outdir>\measure.txt. Step 1 (font metrics) needs no theme; step 2
 * reads the live tray and button windows, so it is only meaningful once the
 * style being measured is the applied one.
 */
#define WIN32_LEAN_AND_MEAN
#define _WIN32_WINNT 0x0501
#include <windows.h>
#include <shellapi.h>
#include <uxtheme.h>
#include <commctrl.h>

void *memset(void *d, int c, unsigned n)
{
    volatile unsigned char *p = d;
    while (n--) *p++ = (unsigned char)c;
    return d;
}

static HANDLE out;

static void note(const wchar_t *fmt, ...)
{
    wchar_t w[512];
    char a[1024];
    DWORD n, done;
    va_list ap;
    va_start(ap, fmt);
    wvsprintfW(w, fmt, ap);
    va_end(ap);
    n = WideCharToMultiByte(CP_ACP, 0, w, -1, a, sizeof a, NULL, NULL);
    if (out != INVALID_HANDLE_VALUE) {
        SetFilePointer(out, 0, NULL, FILE_END);
        WriteFile(out, a, n ? n - 1 : 0, &done, NULL);
        WriteFile(out, "\r\n", 2, &done, NULL);
    }
}

static void font_metrics(int height)
{
    static const wchar_t chars[4] = {L's', L't', L'a', L'r'};
    HDC dc = GetDC(NULL);
    HFONT font;
    HGDIOBJ old;
    TEXTMETRICW tm;
    LOGFONTW lf;
    SIZE sz;
    int i;

    if (!dc) {
        note(L"height=%d no dc", height);
        return;
    }
    font = CreateFontW(height, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET,
                       0, 0, 0, 0, L"Tahoma");
    if (!font) {
        note(L"height=%d no font", height);
        ReleaseDC(NULL, dc);
        return;
    }
    old = SelectObject(dc, font);
    sz.cx = sz.cy = 0;
    note(L"height=%d extent_ok=%ld cx=%ld cy=%ld", height,
         (long)GetTextExtentPoint32W(dc, L"start", 5, &sz), (long)sz.cx, (long)sz.cy);
    for (i = 0; i < 4; i++) {
        INT width = 0;
        BOOL ok = GetCharWidth32W(dc, chars[i], chars[i], &width);
        note(L"height=%d char=%c ok=%ld width=%ld", height, (int)chars[i], (long)ok, (long)width);
    }
    if (GetTextMetricsW(dc, &tm))
        note(L"height=%d tm height=%ld ascent=%ld descent=%ld internal_leading=%ld "
             L"external_leading=%ld ave_char_width=%ld max_char_width=%ld weight=%ld "
             L"italic=%ld underlined=%ld struckout=%ld pitch_and_family=%ld charset=%ld",
             height, (long)tm.tmHeight, (long)tm.tmAscent, (long)tm.tmDescent,
             (long)tm.tmInternalLeading, (long)tm.tmExternalLeading, (long)tm.tmAveCharWidth,
             (long)tm.tmMaxCharWidth, (long)tm.tmWeight, (long)tm.tmItalic,
             (long)tm.tmUnderlined, (long)tm.tmStruckOut, (long)tm.tmPitchAndFamily,
             (long)tm.tmCharSet);
    if (GetObjectW(font, sizeof lf, &lf))
        note(L"height=%d selected lf height=%ld width=%ld weight=%ld quality=%ld "
             L"pitch_and_family=%ld face=%s",
             height, (long)lf.lfHeight, (long)lf.lfWidth, (long)lf.lfWeight,
             (long)lf.lfQuality, (long)lf.lfPitchAndFamily, lf.lfFaceName);
    SelectObject(dc, old);
    DeleteObject(font);
    ReleaseDC(NULL, dc);
}

/* Start button's font, per the task brief: Franklin Gothic Medium, 14 pt
 * (height -19 at 96 DPI), italic -- and non-italic for comparison -- in a
 * screen DC. GetTextFaceW confirms what GDI actually selected (the family
 * may not be installed, in which case this falls back to something else). */
static void face_metrics(const wchar_t *face, int height, BOOL italic)
{
    HDC dc = GetDC(NULL);
    HFONT font;
    HGDIOBJ old;
    TEXTMETRICW tm;
    wchar_t actual[64];
    SIZE sz;

    if (!dc) {
        note(L"face=%s height=%d italic=%d no dc", face, height, (long)italic);
        return;
    }
    font = CreateFontW(height, 0, 0, 0, FW_NORMAL, italic, 0, 0, DEFAULT_CHARSET,
                       0, 0, 0, 0, face);
    if (!font) {
        note(L"face=%s height=%d italic=%d no font", face, height, (long)italic);
        ReleaseDC(NULL, dc);
        return;
    }
    old = SelectObject(dc, font);
    actual[0] = 0;
    GetTextFaceW(dc, 64, actual);
    sz.cx = sz.cy = 0;
    GetTextExtentPoint32W(dc, L"start", 5, &sz);
    if (GetTextMetricsW(dc, &tm))
        note(L"face=%s height=%d italic=%d actual_face=%s "
             L"tm_height=%ld tm_ascent=%ld tm_descent=%ld tm_internal_leading=%ld "
             L"tm_external_leading=%ld extent_cx=%ld extent_cy=%ld",
             face, height, (long)italic, actual,
             (long)tm.tmHeight, (long)tm.tmAscent, (long)tm.tmDescent,
             (long)tm.tmInternalLeading, (long)tm.tmExternalLeading,
             (long)sz.cx, (long)sz.cy);
    else
        note(L"face=%s height=%d italic=%d actual_face=%s: GetTextMetricsW failed",
             face, height, (long)italic, actual);
    SelectObject(dc, old);
    DeleteObject(font);
    ReleaseDC(NULL, dc);
}

/* BCM_GETIDEALSIZE/BCM_GETTEXTMARGIN/BCM_GETIMAGELIST write through a
 * pointer in lParam; the button belongs to explorer.exe, a different
 * process from this probe, so that pointer must be valid in *its* address
 * space, not ours. Allocate the buffer there, send the message, read it
 * back -- the same cross-process technique xptaskbar.c uses for
 * TB_GETITEMRECT. */
static BOOL remote_struct_msg(HWND hwnd, UINT msg, WPARAM wparam, void *out_buf, size_t size)
{
    DWORD pid = 0;
    HANDLE proc;
    LPVOID remote;
    LRESULT sent;
    BOOL ok = FALSE;

    GetWindowThreadProcessId(hwnd, &pid);
    if (!pid)
        return FALSE;
    proc = OpenProcess(PROCESS_VM_OPERATION | PROCESS_VM_READ | PROCESS_VM_WRITE |
                        PROCESS_QUERY_INFORMATION, FALSE, pid);
    if (!proc)
        return FALSE;
    remote = VirtualAllocEx(proc, NULL, size, MEM_COMMIT, PAGE_READWRITE);
    if (remote) {
        sent = SendMessageW(hwnd, msg, wparam, (LPARAM)remote);
        if (sent)
            ok = ReadProcessMemory(proc, remote, out_buf, size, NULL);
        VirtualFreeEx(proc, remote, 0, MEM_RELEASE);
    }
    CloseHandle(proc);
    return ok;
}

static void window_rects(void)
{
    wchar_t name[260];
    HWND tray = FindWindowW(L"Shell_TrayWnd", NULL);
    HWND button;
    RECT tr, br, cr;

    memset(&tr, 0, sizeof tr);
    memset(&br, 0, sizeof br);
    memset(&cr, 0, sizeof cr);
    note(L"theme_active=%ld", (long)IsThemeActive());
    if (GetCurrentThemeName(name, 260, NULL, 0, NULL, 0))
        note(L"theme_file=%s", name);
    note(L"tray_found=%d", tray != NULL);
    if (!tray)
        return;
    if (!GetWindowRect(tray, &tr)) {
        note(L"tray: no rect");
        return;
    }
    note(L"tray rect=%ld,%ld,%ld,%ld  %ldx%ld",
         (long)tr.left, (long)tr.top, (long)tr.right, (long)tr.bottom,
         (long)(tr.right - tr.left), (long)(tr.bottom - tr.top));
    note(L"screen=%ldx%ld", (long)GetSystemMetrics(SM_CXSCREEN), (long)GetSystemMetrics(SM_CYSCREEN));

    button = FindWindowExW(tray, NULL, L"Button", NULL);
    note(L"button_by_class=%d", button != NULL);
    if (!button) {
        button = FindWindowExW(tray, NULL, NULL, L"Start");
        note(L"button_by_text=%d", button != NULL);
    }
    if (!button) {
        note(L"button: none");
        return;
    }
    GetWindowTextW(button, name, 260);
    note(L"button text=%s", name);
    GetClassNameW(button, name, 260);
    note(L"button class=%s", name);
    if (!GetWindowRect(button, &br)) {
        note(L"button: no rect");
        return;
    }
    note(L"button rect=%ld,%ld,%ld,%ld  %ldx%ld",
         (long)br.left, (long)br.top, (long)br.right, (long)br.bottom,
         (long)(br.right - br.left), (long)(br.bottom - br.top));
    note(L"button relative x=%ld y=%ld w=%ld h=%ld  right_gap=%ld bottom_gap=%ld",
         (long)(br.left - tr.left), (long)(br.top - tr.top),
         (long)(br.right - br.left), (long)(br.bottom - br.top),
         (long)(tr.right - br.right), (long)(tr.bottom - br.bottom));

    if (GetClientRect(button, &cr))
        note(L"button client_rect=%ld,%ld,%ld,%ld  %ldx%ld",
             (long)cr.left, (long)cr.top, (long)cr.right, (long)cr.bottom,
             (long)(cr.right - cr.left), (long)(cr.bottom - cr.top));
    else
        note(L"button: GetClientRect failed");

    {
        SIZE ideal;
        memset(&ideal, 0, sizeof ideal);
        if (remote_struct_msg(button, BCM_GETIDEALSIZE, 0, &ideal, sizeof ideal))
            note(L"button BCM_GETIDEALSIZE cx=%ld cy=%ld", (long)ideal.cx, (long)ideal.cy);
        else
            note(L"button BCM_GETIDEALSIZE failed");
    }

    {
        RECT margin;
        memset(&margin, 0, sizeof margin);
        if (remote_struct_msg(button, BCM_GETTEXTMARGIN, 0, &margin, sizeof margin))
            note(L"button BCM_GETTEXTMARGIN rect=%ld,%ld,%ld,%ld",
                 (long)margin.left, (long)margin.top, (long)margin.right, (long)margin.bottom);
        else
            note(L"button BCM_GETTEXTMARGIN failed");
    }

    {
        BUTTON_IMAGELIST bil;
        memset(&bil, 0, sizeof bil);
        if (remote_struct_msg(button, BCM_GETIMAGELIST, 0, &bil, sizeof bil)) {
            note(L"button BCM_GETIMAGELIST himl=%08lx margin=%ld,%ld,%ld,%ld uAlign=%lu",
                 (long)(LONG_PTR)bil.himl, (long)bil.margin.left, (long)bil.margin.top,
                 (long)bil.margin.right, (long)bil.margin.bottom, (unsigned long)bil.uAlign);
            if (bil.himl)
                note(L"  (himl is a handle in explorer.exe's process; "
                     L"ImageList_GetIconSize not read cross-process -- not attempted)");
        } else {
            note(L"button BCM_GETIMAGELIST failed");
        }
    }

    {
        LRESULT fontH = SendMessageW(button, WM_GETFONT, 0, 0);
        LOGFONTW lf;
        memset(&lf, 0, sizeof lf);
        note(L"button WM_GETFONT hfont=%08lx", (long)fontH);
        if (fontH && GetObjectW((HGDIOBJ)fontH, sizeof lf, &lf))
            note(L"button font lfHeight=%ld lfWeight=%ld lfItalic=%ld lfFaceName=%s",
                 (long)lf.lfHeight, (long)lf.lfWeight, (long)lf.lfItalic, lf.lfFaceName);
        else if (fontH)
            note(L"button font: GetObjectW failed");
        else
            note(L"button font: WM_GETFONT returned NULL (default stock font)");
    }
}

void __stdcall entry(void)
{
    int argc;
    wchar_t **argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    wchar_t path[260];

    if (argc > 1)
        wsprintfW(path, L"%s\\measure.txt", argv[1]);
    else
        lstrcpynW(path, L"C:\\measure.txt", 260);
    out = CreateFileW(path, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS, 0, NULL);
    if (out == INVALID_HANDLE_VALUE) {
        lstrcpynW(path, L"C:\\measure.txt", 260);
        out = CreateFileW(path, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS, 0, NULL);
    }
    note(L"# xpmeasure: GDI needs no theme; window rects follow the applied style");
    font_metrics(-1);
    font_metrics(-2);
    face_metrics(L"Franklin Gothic Medium", -19, TRUE);
    face_metrics(L"Franklin Gothic Medium", -19, FALSE);
    window_rects();
    if (out != INVALID_HANDLE_VALUE)
        CloseHandle(out);
    ExitProcess(0);
}
