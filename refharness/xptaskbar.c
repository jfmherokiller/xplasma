// SPDX-License-Identifier: GPL-3.0-or-later
/* xptaskbar -- the live taskbar's window tree and sizes, straight from XP.
 * Not part of the pixel reference; answers how XP itself lays out
 * Shell_TrayWnd under whatever visual style is currently applied (applying
 * the style is a separate step -- this only reads).
 *
 *   xptaskbar.exe <outdir>
 *
 * Writes <outdir>\taskbar.txt: the tray window's rect, every descendant
 * window's class/rect/parent (EnumChildWindows), the rebar's RB_GETBARHEIGHT
 * and RB_GETROWCOUNT, and for the task-button toolbar (the ToolbarWindow32
 * inside MSTaskSwWClass) TB_GETBUTTONSIZE and the first button's
 * TB_GETITEMRECT.
 */
#define WIN32_LEAN_AND_MEAN
#define _WIN32_WINNT 0x0501
#include <windows.h>
#include <commctrl.h>
#include <shellapi.h>
#include <uxtheme.h>

void *memset(void *d, int c, unsigned n)
{
    volatile unsigned char *p = d;
    while (n--) *p++ = (unsigned char)c;
    return d;
}

static HANDLE out;
static HWND g_rebar, g_msTaskSw, g_taskToolbar;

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

/* Cross-process TB_GETITEMRECT: the message writes a RECT through its
 * lParam, which must be valid in the *target* process, not ours. Allocate
 * the buffer in the toolbar's own process, send the message, read it back. */
/* Allocate `size` bytes in TB's process, send MSG(wparam, remote_ptr), read
 * `size` bytes back. Generic so we can sanity-check TB_GETBUTTON (known-good
 * marshalled message) against TB_GETITEMRECT. */
static BOOL remote_struct_msg(HWND tb, UINT msg, WPARAM wparam, void *out_buf, size_t size, int diag)
{
    DWORD pid = 0;
    HANDLE proc;
    LPVOID remote;
    LRESULT sent;
    BOOL ok = FALSE, read_ok;

    GetWindowThreadProcessId(tb, &pid);
    if (!pid)
        return FALSE;
    proc = OpenProcess(PROCESS_VM_OPERATION | PROCESS_VM_READ | PROCESS_VM_WRITE |
                        PROCESS_QUERY_INFORMATION, FALSE, pid);
    if (!proc) {
        if (diag) note(L"  (remote msg=%u: OpenProcess failed gle=%ld)", msg, (long)GetLastError());
        return FALSE;
    }
    remote = VirtualAllocEx(proc, NULL, size, MEM_COMMIT, PAGE_READWRITE);
    if (remote) {
        SetLastError(0);
        sent = SendMessageW(tb, msg, wparam, (LPARAM)remote);
        if (diag) note(L"  (remote msg=%u wparam=%ld: send=%ld gle=%ld)", msg, (long)wparam,
                        (long)sent, (long)GetLastError());
        if (sent) {
            read_ok = ReadProcessMemory(proc, remote, out_buf, size, NULL);
            ok = read_ok;
        }
        VirtualFreeEx(proc, remote, 0, MEM_RELEASE);
    } else if (diag) {
        note(L"  (remote msg=%u: VirtualAllocEx failed gle=%ld)", msg, (long)GetLastError());
    }
    CloseHandle(proc);
    return ok;
}

static BOOL CALLBACK enum_child(HWND hwnd, LPARAM lp)
{
    wchar_t cls[64], pcls[64];
    RECT r;
    HWND parent;
    (void)lp;

    cls[0] = 0;
    GetClassNameW(hwnd, cls, 64);
    pcls[0] = 0;
    parent = GetParent(hwnd);
    if (parent)
        GetClassNameW(parent, pcls, 64);
    memset(&r, 0, sizeof r);
    GetWindowRect(hwnd, &r);
    note(L"child class=%s parent=%s rect=%ld,%ld,%ld,%ld %ldx%ld hwnd=%08lx",
         cls, pcls, (long)r.left, (long)r.top, (long)r.right, (long)r.bottom,
         (long)(r.right - r.left), (long)(r.bottom - r.top), (long)(LONG_PTR)hwnd);

    if (!lstrcmpW(cls, L"ReBarWindow32"))
        g_rebar = hwnd;
    if (!lstrcmpW(cls, L"MSTaskSwWClass"))
        g_msTaskSw = hwnd;
    if (!lstrcmpW(cls, L"ToolbarWindow32") && parent && !lstrcmpW(pcls, L"MSTaskSwWClass"))
        g_taskToolbar = hwnd;
    return TRUE;
}

static void dump(void)
{
    wchar_t name[260];
    HWND tray, button;
    RECT tr, br, ir;
    DWORD size;
    int count;

    note(L"theme_active=%ld", (long)IsThemeActive());
    if (GetCurrentThemeName(name, 260, NULL, 0, NULL, 0))
        note(L"theme_file=%s", name);

    tray = FindWindowW(L"Shell_TrayWnd", NULL);
    note(L"tray_found=%d", tray != NULL);
    if (!tray)
        return;
    memset(&tr, 0, sizeof tr);
    if (!GetWindowRect(tray, &tr)) {
        note(L"tray: no rect");
        return;
    }
    note(L"tray rect=%ld,%ld,%ld,%ld %ldx%ld", (long)tr.left, (long)tr.top,
         (long)tr.right, (long)tr.bottom, (long)(tr.right - tr.left), (long)(tr.bottom - tr.top));
    note(L"screen=%ldx%ld", (long)GetSystemMetrics(SM_CXSCREEN), (long)GetSystemMetrics(SM_CYSCREEN));

    g_rebar = g_msTaskSw = g_taskToolbar = NULL;
    EnumChildWindows(tray, enum_child, 0);

    button = FindWindowExW(tray, NULL, L"Button", NULL);
    note(L"start_button_found=%d", button != NULL);
    if (button) {
        memset(&br, 0, sizeof br);
        GetWindowRect(button, &br);
        note(L"start_button rect=%ld,%ld,%ld,%ld %ldx%ld", (long)br.left, (long)br.top,
             (long)br.right, (long)br.bottom, (long)(br.right - br.left), (long)(br.bottom - br.top));
    }

    note(L"rebar_found=%d", g_rebar != NULL);
    if (g_rebar) {
        LRESULT h = SendMessageW(g_rebar, RB_GETBARHEIGHT, 0, 0);
        LRESULT rows = SendMessageW(g_rebar, RB_GETROWCOUNT, 0, 0);
        note(L"rebar bar_height=%ld row_count=%ld", (long)h, (long)rows);
    }

    note(L"task_toolbar_found=%d (via MSTaskSwWClass=%d)", g_taskToolbar != NULL, g_msTaskSw != NULL);
    if (g_taskToolbar) {
        LRESULT sz = SendMessageW(g_taskToolbar, TB_GETBUTTONSIZE, 0, 0);
        size = (DWORD)sz;
        count = (int)SendMessageW(g_taskToolbar, TB_BUTTONCOUNT, 0, 0);
        note(L"task_toolbar button_size cx=%ld cy=%ld button_count=%d",
             (long)LOWORD(size), (long)HIWORD(size), count);
        note(L"task_toolbar IsWindow=%d style=%08lx", (int)IsWindow(g_taskToolbar),
             (long)GetWindowLongW(g_taskToolbar, GWL_STYLE));
        {
            int idx, first_visible = -1;
            TBBUTTON tbb;
            for (idx = 0; idx < count && idx < 8; idx++) {
                memset(&tbb, 0, sizeof tbb);
                if (remote_struct_msg(g_taskToolbar, TB_GETBUTTON, (WPARAM)idx, &tbb, sizeof tbb, 0))
                    note(L"task_toolbar button%d idCommand=%ld fsState=%d fsStyle=%d hidden=%d", idx,
                         (long)tbb.idCommand, (int)tbb.fsState, (int)tbb.fsStyle,
                         (tbb.fsState & TBSTATE_HIDDEN) != 0);
                else
                    note(L"task_toolbar button%d: TB_GETBUTTON failed", idx);
                memset(&ir, 0, sizeof ir);
                if (remote_struct_msg(g_taskToolbar, TB_GETITEMRECT, (WPARAM)idx, &ir, sizeof ir, 0))
                    note(L"task_toolbar item%d rect=%ld,%ld,%ld,%ld %ldx%ld", idx,
                         (long)ir.left, (long)ir.top, (long)ir.right, (long)ir.bottom,
                         (long)(ir.right - ir.left), (long)(ir.bottom - ir.top));
                else
                    note(L"task_toolbar item%d rect: TB_GETITEMRECT failed", idx);
                if (first_visible < 0 && !(tbb.fsState & TBSTATE_HIDDEN))
                    first_visible = idx;
            }
            /* The requested "first button": literally index 0 (above) plus,
             * since the task toolbar also carries hidden template buttons
             * (the group/overflow chevrons) ahead of real window buttons,
             * the first *visible* one -- the one a screenshot would show. */
            note(L"task_toolbar first_visible_button=%d", first_visible);
            if (first_visible >= 0) {
                memset(&ir, 0, sizeof ir);
                if (remote_struct_msg(g_taskToolbar, TB_GETITEMRECT, (WPARAM)first_visible, &ir, sizeof ir, 0))
                    note(L"task_toolbar first_visible_rect=%ld,%ld,%ld,%ld %ldx%ld",
                         (long)ir.left, (long)ir.top, (long)ir.right, (long)ir.bottom,
                         (long)(ir.right - ir.left), (long)(ir.bottom - ir.top));
            }
        }
    }
}

void __stdcall entry(void)
{
    int argc;
    wchar_t **argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    wchar_t path[260];

    if (argc > 1)
        wsprintfW(path, L"%s\\taskbar.txt", argv[1]);
    else
        lstrcpynW(path, L"C:\\taskbar.txt", 260);
    out = CreateFileW(path, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS, 0, NULL);
    if (out == INVALID_HANDLE_VALUE) {
        lstrcpynW(path, L"C:\\taskbar.txt", 260);
        out = CreateFileW(path, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS, 0, NULL);
    }
    note(L"# xptaskbar: Shell_TrayWnd's tree, rebar and task-toolbar sizes");
    dump();
    if (out != INVALID_HANDLE_VALUE)
        CloseHandle(out);
    ExitProcess(0);
}
