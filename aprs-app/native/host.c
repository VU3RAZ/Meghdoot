// The few things the standard library does not offer on Windows: COM ports, running a program
// without a console window, and the folder the program is in. On Linux they do nothing.
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#include <stdlib.h>

static size_t put_utf8(const WCHAR *w, uint8_t *out, size_t cap) {
    int n = WideCharToMultiByte(CP_UTF8, 0, w, -1, (char *)out, cap > 32767 ? 32767 : (int)cap, NULL, NULL);
    return n > 0 ? (size_t)n - 1 : 0;
}

uint64_t mg_com_open(const uint8_t *name, size_t len, uint32_t baud) {
    char path[32] = "\\\\.\\";
    if (len < 4 || len > 12) return 0;
    memcpy(path + 4, name, len);
    HANDLE h = CreateFileA(path, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return 0;
    DCB d = { .DCBlength = sizeof d };
    // Reads return at once with what is there; a write gives up after two seconds.
    COMMTIMEOUTS t = { MAXDWORD, 0, 0, 0, 2000 };
    BOOL ok = GetCommState(h, &d);
    d.BaudRate = baud; d.ByteSize = 8; d.Parity = NOPARITY; d.StopBits = ONESTOPBIT;
    d.fBinary = TRUE; d.fParity = FALSE; d.fNull = FALSE; d.fErrorChar = FALSE; d.fAbortOnError = FALSE;
    d.fOutxCtsFlow = FALSE; d.fOutxDsrFlow = FALSE; d.fDsrSensitivity = FALSE; d.fOutX = FALSE; d.fInX = FALSE;
    d.fDtrControl = DTR_CONTROL_ENABLE; d.fRtsControl = RTS_CONTROL_ENABLE;
    if (!ok || !SetCommState(h, &d) || !SetCommTimeouts(h, &t)) { CloseHandle(h); return 0; }
    return (uint64_t)(uintptr_t)h;
}

int64_t mg_com_read(uint64_t h, uint8_t *buf, size_t cap) {
    DWORD n = 0;
    return ReadFile((HANDLE)(uintptr_t)h, buf, (DWORD)cap, &n, NULL) ? (int64_t)n : -1;
}

int32_t mg_com_write(uint64_t h, const uint8_t *buf, size_t len) {
    DWORD n = 0;
    return WriteFile((HANDLE)(uintptr_t)h, buf, (DWORD)len, &n, NULL) && n == len;
}

void mg_com_close(uint64_t h) { CloseHandle((HANDLE)(uintptr_t)h); }

// Names of the COM ports, one per line.
uint64_t mg_com_list(uint8_t *out, size_t cap) {
    size_t at = 0;
    for (int i = 1; i <= 256; i++) {
        char name[16], where[512];
        wsprintfA(name, "COM%d", i);
        if (!QueryDosDeviceA(name, where, sizeof where)) continue;
        size_t n = strlen(name);
        if (at + n + 1 > cap) break;
        memcpy(out + at, name, n); at += n; out[at++] = '\n';
    }
    return at;
}

// Runs a command line, UTF-8, without a window and waits for it, half a minute at most.
int32_t mg_run(const uint8_t *line, size_t len) {
    int n = MultiByteToWideChar(CP_UTF8, 0, (const char *)line, (int)len, NULL, 0);
    WCHAR *w = calloc((size_t)n + 1, sizeof *w);
    if (!w) return 0;
    MultiByteToWideChar(CP_UTF8, 0, (const char *)line, (int)len, w, n);
    STARTUPINFOW si = { .cb = sizeof si };
    PROCESS_INFORMATION pi = { 0 };
    BOOL ok = CreateProcessW(NULL, w, NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi);
    free(w);
    if (!ok) return 0;
    if (WaitForSingleObject(pi.hProcess, 30000) != WAIT_OBJECT_0) TerminateProcess(pi.hProcess, 1);
    CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
    return 1;
}

uint64_t mg_app_dir(uint8_t *out, size_t cap) {
    WCHAR w[1024];
    DWORD n = GetModuleFileNameW(NULL, w, 1024);
    if (n == 0 || n >= 1024) return 0;
    WCHAR *cut = wcsrchr(w, L'\\');
    if (cut) *cut = 0;
    return put_utf8(w, out, cap);
}

#else

uint64_t mg_com_open(const uint8_t *name, size_t len, uint32_t baud) { (void)name; (void)len; (void)baud; return 0; }
int64_t mg_com_read(uint64_t h, uint8_t *buf, size_t cap) { (void)h; (void)buf; (void)cap; return -1; }
int32_t mg_com_write(uint64_t h, const uint8_t *buf, size_t len) { (void)h; (void)buf; (void)len; return 0; }
void mg_com_close(uint64_t h) { (void)h; }
uint64_t mg_com_list(uint8_t *out, size_t cap) { (void)out; (void)cap; return 0; }
int32_t mg_run(const uint8_t *line, size_t len) { (void)line; (void)len; return 0; }
uint64_t mg_app_dir(uint8_t *out, size_t cap) { (void)out; (void)cap; return 0; }

#endif
