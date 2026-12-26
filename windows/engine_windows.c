/* what engine_unix.c needs to ask Windows. kept apart because Windows and Unix headers do not mix well.
 */

#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <commdlg.h>
#include <iptypes.h>
extern DWORD WINAPI GetAdaptersInfo (PIP_ADAPTER_INFO, PULONG);
extern DWORD WINAPI GetNetworkParams (PFIXED_INFO, PULONG);
extern DWORD WINAPI GetBestInterface (ULONG, PDWORD);

static int copyIP (char *s, int len, const char *ip)
{
    if (!ip[0] || !lstrcmpA (ip, "0.0.0.0") || lstrlenA (ip) >= len)
        return (0);
    lstrcpyA (s, ip);
    return (1);
}

/* router of the adapter used to reach the internet, else the first one with a router
 */
int winGateway (char *s, int len)
{
    ULONG n = 0;
    int ok = 0;
    DWORD best = 0;
    if (GetAdaptersInfo (NULL, &n) != ERROR_BUFFER_OVERFLOW)
        return (0);
    IP_ADAPTER_INFO *list = (IP_ADAPTER_INFO *) HeapAlloc (GetProcessHeap(), 0, n), *a;
    if (!list)
        return (0);
    if (GetAdaptersInfo (list, &n) == ERROR_SUCCESS) {
        if (GetBestInterface (0x08080808, &best) == NO_ERROR)
            for (a = list; a && !ok; a = a->Next)
                if (a->Index == best)
                    ok = copyIP (s, len, a->GatewayList.IpAddress.String);
        for (a = list; a && !ok; a = a->Next)
            ok = copyIP (s, len, a->GatewayList.IpAddress.String);
    }
    HeapFree (GetProcessHeap(), 0, list);
    return (ok);
}

/* IPv4 address and mask of each adapter that has one, the one used to reach the internet first
 */
int winAddrs (char ip[][16], char mask[][16], int max)
{
    ULONG sz = 0;
    int n = 0;
    DWORD best = 0;
    if (GetAdaptersInfo (NULL, &sz) != ERROR_BUFFER_OVERFLOW)
        return (0);
    IP_ADAPTER_INFO *list = (IP_ADAPTER_INFO *) HeapAlloc (GetProcessHeap(), 0, sz), *a;
    if (!list)
        return (0);
    if (GetAdaptersInfo (list, &sz) == ERROR_SUCCESS) {
        if (GetBestInterface (0x08080808, &best) != NO_ERROR)
            best = (DWORD)-1;
        for (int pass = 0; pass < 2; pass++)
            for (a = list; a; a = a->Next)
                if ((a->Index == best) == (pass == 0))
                    for (IP_ADDR_STRING *ap = &a->IpAddressList; ap && n < max; ap = ap->Next)
                        if (copyIP (ip[n], 16, ap->IpAddress.String)) {
                            lstrcpynA (mask[n], ap->IpMask.String, 16);
                            n++;
                        }
    }
    HeapFree (GetProcessHeap(), 0, list);
    return (n);
}

int winDNS (char *s, int len)
{
    ULONG n = 0;
    int ok = 0;
    if (GetNetworkParams (NULL, &n) != ERROR_BUFFER_OVERFLOW)
        return (0);
    FIXED_INFO *f = (FIXED_INFO *) HeapAlloc (GetProcessHeap(), 0, n);
    if (!f)
        return (0);
    if (GetNetworkParams (f, &n) == ERROR_SUCCESS)
        ok = copyIP (s, len, f->DnsServerList.IpAddress.String);
    HeapFree (GetProcessHeap(), 0, f);
    return (ok);
}

void winVersion (char *s, int len)
{
    typedef LONG (WINAPI *GetVersionProc)(OSVERSIONINFOW *);
    GetVersionProc get = (GetVersionProc)(void *) GetProcAddress (GetModuleHandleA ("ntdll.dll"), "RtlGetVersion");
    OSVERSIONINFOW v;
    v.dwOSVersionInfoSize = sizeof(v);
    if (get && get (&v) == 0 && len >= 50)
        wsprintfA (s, "Windows %lu.%lu build %lu", v.dwMajorVersion, v.dwMinorVersion, v.dwBuildNumber);
}

/* ask for a log with the Windows Open dialog. return whether one was chosen, its path as UTF-8
 */
int winPickADIF (char *path, int len)
{
    WCHAR w[1000] = L"";
    OPENFILENAMEW o = {0};
    o.lStructSize = sizeof(o);
    o.hwndOwner = GetForegroundWindow();                // HamClock's own window was just clicked: stay in front of it
    o.lpstrFilter = L"ADIF logs (*.adi, *.adif)\0*.adi;*.adif\0All files\0*.*\0";
    o.lpstrFile = w;
    o.nMaxFile = sizeof(w)/sizeof(w[0]);
    o.lpstrTitle = L"Choose your ADIF log";
    o.Flags = OFN_EXPLORER|OFN_FILEMUSTEXIST|OFN_PATHMUSTEXIST|OFN_HIDEREADONLY|OFN_NOCHANGEDIR;

    // sharp on any display
    DPI_AWARENESS_CONTEXT was = SetThreadDpiAwarenessContext (DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    int ok = GetOpenFileNameW (&o) && WideCharToMultiByte (CP_UTF8, 0, w, -1, path, len, NULL, NULL) > 0;
    SetThreadDpiAwarenessContext (was);
    return (ok);
}

void *winRuntime (const char *name)
{
    HMODULE h = GetModuleHandleA ("msys-2.0.dll");
    if (!h)
        h = GetModuleHandleA ("cygwin1.dll");
    return (h ? (void *) GetProcAddress (h, name) : NULL);
}
