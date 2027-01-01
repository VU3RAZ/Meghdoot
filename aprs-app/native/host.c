// The few things the standard library does not offer on Windows: COM ports, running a program
// without a console window, and the folder the program is in; and on Linux the kernel's AX.25.
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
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

// Runs a command line, UTF-8, without a window and waits for it, a minute and a half at most. 1 when it
// ended well.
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
    DWORD code = 1;
    if (WaitForSingleObject(pi.hProcess, 90000) != WAIT_OBJECT_0) TerminateProcess(pi.hProcess, 1);
    else GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
    return code == 0;
}

uint64_t mg_com_why(uint8_t *out, size_t cap) { (void)out; (void)cap; return 0; }

void mg_dtr(uint64_t h, int32_t on) { EscapeCommFunction((HANDLE)(uintptr_t)h, on ? SETDTR : CLRDTR); }

uint64_t mg_app_dir(uint8_t *out, size_t cap) {
    WCHAR w[1024];
    DWORD n = GetModuleFileNameW(NULL, w, 1024);
    if (n == 0 || n >= 1024) return 0;
    WCHAR *cut = wcsrchr(w, L'\\');
    if (cut) *cut = 0;
    return put_utf8(w, out, cap);
}

#else

// On Linux the "COM port" calls serve AX.25 interfaces of the kernel, through meghdoot-ax25.
// To the caller such an interface looks like a KISS TNC.
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <spawn.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <termios.h>
#include <unistd.h>

extern char **environ;

static char why[200];

uint64_t mg_app_dir(uint8_t *out, size_t cap) { (void)out; (void)cap; return 0; }

uint64_t mg_com_open(const uint8_t *name, size_t len, uint32_t baud) {
    (void)baud;
    strcpy(why, "meghdoot-ax25 could not be started");
    char dev[16], exe[1100];
    if (len == 0 || len >= sizeof dev) return 0;
    memcpy(dev, name, len);
    dev[len] = 0;
    ssize_t n = readlink("/proc/self/exe", exe, 1024);
    if (n <= 0 || n >= 1024) return 0;
    exe[n] = 0;
    char *cut = strrchr(exe, '/');
    if (!cut) return 0;
    strcpy(cut, "/meghdoot-ax25");
    int two[2];
    if (socketpair(AF_UNIX, SOCK_SEQPACKET | SOCK_CLOEXEC, 0, two) < 0) return 0;
    // Number 3 without the close-on-exec mark, whatever number the socket has now.
    int high = fcntl(two[1], F_DUPFD_CLOEXEC, 10);
    posix_spawn_file_actions_t act;
    posix_spawn_file_actions_init(&act);
    posix_spawn_file_actions_adddup2(&act, high, 3);
    char *argv[] = { exe, dev, NULL };
    pid_t pid = 0;
    int bad = high < 0 ? 1 : posix_spawn(&pid, exe, &act, NULL, argv, environ);
    posix_spawn_file_actions_destroy(&act);
    close(two[1]);
    if (high >= 0) close(high);
    char word[200];
    struct pollfd p = { .fd = two[0], .events = POLLIN };
    ssize_t got = 0;
    if (!bad && poll(&p, 1, 3000) == 1) got = recv(two[0], word, sizeof word - 1, 0);
    if (got == 1 && word[0] == 'K' && pid > 0) return ((uint64_t)(uint32_t)pid << 32) | (uint32_t)(two[0] + 1);
    if (got > 1 && word[0] == 'E') { word[got] = 0; memcpy(why, word + 1, (size_t)got); }
    close(two[0]);
    if (!bad) { kill(pid, SIGTERM); waitpid(pid, NULL, 0); }
    return 0;
}

uint64_t mg_com_why(uint8_t *out, size_t cap) {
    size_t n = strlen(why);
    if (n > cap) n = cap;
    memcpy(out, why, n);
    return n;
}

static int link_of(uint64_t h) { return (int)(uint32_t)h - 1; }

int64_t mg_com_read(uint64_t h, uint8_t *buf, size_t cap) {
    size_t at = 0;
    uint8_t f[1000];
    // A frame may double in size.
    while (at + 2 * sizeof f + 3 <= cap || at == 0) {
        if (cap < 2 * sizeof f + 3) return -1;
        ssize_t n = recv(link_of(h), f, sizeof f, MSG_DONTWAIT);
        if (n == 0) return at ? (int64_t)at : -1;
        if (n < 0) return at || errno == EAGAIN || errno == EINTR ? (int64_t)at : -1;
        buf[at++] = 0xC0; buf[at++] = 0;
        for (ssize_t i = 0; i < n; i++) {
            if (f[i] == 0xC0) { buf[at++] = 0xDB; buf[at++] = 0xDC; }
            else if (f[i] == 0xDB) { buf[at++] = 0xDB; buf[at++] = 0xDD; }
            else buf[at++] = f[i];
        }
        buf[at++] = 0xC0;
    }
    return (int64_t)at;
}

// Takes one KISS frame.
int32_t mg_com_write(uint64_t h, const uint8_t *buf, size_t len) {
    uint8_t f[2048];
    size_t n = 0;
    for (size_t i = 2; i + 1 < len && n < sizeof f; i++) {
        uint8_t c = buf[i];
        if (c == 0xDB && i + 2 < len) { i++; c = buf[i] == 0xDC ? 0xC0 : 0xDB; }
        f[n++] = c;
    }
    return n == 0 || send(link_of(h), f, n, MSG_NOSIGNAL | MSG_DONTWAIT) == (ssize_t)n || errno == EAGAIN;
}

void mg_com_close(uint64_t h) {
    close(link_of(h));
    // The helper ends when its connection does.
    waitpid((pid_t)(h >> 32), NULL, 0);
}

uint64_t mg_com_list(uint8_t *out, size_t cap) { (void)out; (void)cap; return 0; }
int32_t mg_run(const uint8_t *line, size_t len) { (void)line; (void)len; return 0; }

void mg_dtr(uint64_t h, int32_t on) {
    int bit = TIOCM_DTR;
    ioctl((int)h, on ? TIOCMBIS : TIOCMBIC, &bit);
}

#endif
