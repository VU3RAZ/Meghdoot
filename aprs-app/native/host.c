// The few things the standard library does not offer on Windows: COM ports, running a program
// without a console window, and the folder the program is in; on Linux the kernel's AX.25; and on both
// sound cards and push-to-talk for the sound modem.
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#include <mmsystem.h>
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


void mg_dtr(uint64_t h, int32_t on) { EscapeCommFunction((HANDLE)(uintptr_t)h, on ? SETDTR : CLRDTR); }

uint64_t mg_app_dir(uint8_t *out, size_t cap) {
    WCHAR w[1024];
    DWORD n = GetModuleFileNameW(NULL, w, 1024);
    if (n == 0 || n >= 1024) return 0;
    WCHAR *cut = wcsrchr(w, L'\\');
    if (cut) *cut = 0;
    return put_utf8(w, out, cap);
}

int32_t mg_daylight(void) {
    DWORD v = 0, n = sizeof v;
    RegGetValueA(HKEY_CURRENT_USER, "Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", "AppsUseLightTheme", RRF_RT_REG_DWORD, NULL, &v, &n);
    return v != 0;
}

// ---- Sound (waveIn and waveOut) ----

#define PARTS 32
struct snd { HWAVEIN in; HWAVEOUT out; uint32_t rate, chans; size_t each, next, have; WAVEHDR hdr[PARTS]; int16_t *mem; };

static _Thread_local char why[200];
static void because(const char *s) { strncpy(why, s, sizeof why - 1); }

uint64_t mg_com_why(uint8_t *out, size_t cap) {
    size_t n = strlen(why);
    if (n > cap) n = cap;
    memcpy(out, why, n);
    return n;
}

static int snd_name(int play, UINT i, char *name, size_t cap) {
    WAVEINCAPSW a; WAVEOUTCAPSW b;
    const WCHAR *w = play ? b.szPname : a.szPname;
    if (play ? waveOutGetDevCapsW(i, &b, sizeof b) : waveInGetDevCapsW(i, &a, sizeof a)) return 0;
    return put_utf8(w, (uint8_t *)name, cap) > 0;
}

uint64_t mg_snd_list(int32_t play, uint8_t *out, size_t cap) {
    size_t at = 0;
    UINT n = play ? waveOutGetNumDevs() : waveInGetNumDevs();
    for (UINT i = 0; i < n; i++) {
        char name[128];
        if (!snd_name(play, i, name, sizeof name)) continue;
        size_t k = strlen(name);
        if (at + k + 2 > cap) break;
        memcpy(out + at, name, k); at += k; out[at++] = '\t'; out[at++] = '\n';
    }
    return at;
}

void mg_snd_close(uint64_t h) {
    struct snd *s = (struct snd *)(uintptr_t)h;
    if (s->in) { waveInReset(s->in); for (int i = 0; i < PARTS; i++) waveInUnprepareHeader(s->in, &s->hdr[i], sizeof(WAVEHDR)); waveInClose(s->in); }
    if (s->out) { waveOutReset(s->out); for (int i = 0; i < PARTS; i++) waveOutUnprepareHeader(s->out, &s->hdr[i], sizeof(WAVEHDR)); waveOutClose(s->out); }
    free(s->mem);
    free(s);
}

uint64_t mg_snd_open(const uint8_t *name, size_t len, int32_t play, uint32_t rate, uint32_t chans) {
    UINT dev = WAVE_MAPPER;
    if (!(len == 7 && !memcmp(name, "default", 7))) {
        UINT n = play ? waveOutGetNumDevs() : waveInGetNumDevs();
        for (UINT i = 0; i < n && dev == WAVE_MAPPER; i++) {
            char have[128];
            if (snd_name(play, i, have, sizeof have) && strlen(have) == len && !memcmp(have, name, len)) dev = i;
        }
        if (dev == WAVE_MAPPER) { because("no such sound card"); return 0; }
    }
    struct snd *s = calloc(1, sizeof *s);
    if (!s) return 0;
    s->rate = rate; s->chans = chans;
    s->each = (size_t)rate / 50 * chans;
    s->mem = calloc(s->each * PARTS, sizeof(int16_t));
    WAVEFORMATEX f = { WAVE_FORMAT_PCM, (WORD)chans, rate, rate * chans * 2, (WORD)(chans * 2), 16, 0 };
    MMRESULT r = play ? waveOutOpen(&s->out, dev, &f, 0, 0, CALLBACK_NULL) : waveInOpen(&s->in, dev, &f, 0, 0, CALLBACK_NULL);
    if (!s->mem || r) {
        because(r == MMSYSERR_ALLOCATED ? "the sound card is in use" : r == WAVERR_BADFORMAT ? "the sound card does not have this sample rate" : "the sound card cannot be opened");
        if (play) s->out = NULL; else s->in = NULL;
        mg_snd_close((uint64_t)(uintptr_t)s);
        return 0;
    }
    for (int i = 0; i < PARTS; i++) {
        s->hdr[i].lpData = (char *)(s->mem + s->each * i);
        s->hdr[i].dwBufferLength = (DWORD)(s->each * 2);
        if (play) { waveOutPrepareHeader(s->out, &s->hdr[i], sizeof(WAVEHDR)); s->hdr[i].dwFlags |= WHDR_DONE; }
        else { waveInPrepareHeader(s->in, &s->hdr[i], sizeof(WAVEHDR)); waveInAddBuffer(s->in, &s->hdr[i], sizeof(WAVEHDR)); }
    }
    if (!play) waveInStart(s->in);
    return (uint64_t)(uintptr_t)s;
}

// Whole samples of all channels; 0 when there is nothing yet, -1 when the card is gone.
int64_t mg_snd_read(uint64_t h, int16_t *buf, size_t cap) {
    struct snd *s = (struct snd *)(uintptr_t)h;
    size_t at = 0;
    while (s->hdr[s->next].dwFlags & WHDR_DONE) {
        WAVEHDR *d = &s->hdr[s->next];
        size_t n = d->dwBytesRecorded / 2;
        if (at + n > cap) break;
        memcpy(buf + at, d->lpData, n * 2);
        at += n;
        d->dwFlags &= ~(DWORD)WHDR_DONE;
        d->dwBytesRecorded = 0;
        if (waveInAddBuffer(s->in, d, sizeof *d)) return at ? (int64_t)at : -1;
        s->next = (s->next + 1) % PARTS;
    }
    return (int64_t)at;
}

// How many samples were taken; the last piece of a transmission may be short.
int64_t mg_snd_write(uint64_t h, const int16_t *buf, size_t len) {
    struct snd *s = (struct snd *)(uintptr_t)h;
    size_t at = 0;
    while (at < len && (s->hdr[s->next].dwFlags & WHDR_DONE)) {
        WAVEHDR *d = &s->hdr[s->next];
        size_t n = len - at < s->each ? len - at : s->each;
        memcpy(d->lpData, buf + at, n * 2);
        d->dwBufferLength = (DWORD)(n * 2);
        d->dwFlags &= ~(DWORD)WHDR_DONE;
        if (waveOutWrite(s->out, d, sizeof *d)) { d->dwFlags |= WHDR_DONE; return -1; }
        at += n;
        s->next = (s->next + 1) % PARTS;
    }
    return (int64_t)at;
}

// Samples per channel that are still to be played.
int64_t mg_snd_left(uint64_t h) {
    struct snd *s = (struct snd *)(uintptr_t)h;
    int64_t n = 0;
    for (int i = 0; i < PARTS; i++) if (!(s->hdr[i].dwFlags & WHDR_DONE)) n += s->hdr[i].dwBufferLength / 2 / s->chans;
    return n;
}

// Forgets what has not been played.
void mg_snd_drop(uint64_t h) { waveOutReset(((struct snd *)(uintptr_t)h)->out); }

// ---- Push-to-talk ----

// A serial port with both of its lines off.
uint64_t mg_ptt_open(const uint8_t *name, size_t len, uint32_t baud) {
    char path[32] = "\\\\.\\";
    because("the serial port cannot be opened");
    if (len < 4 || len > 12) return 0;
    memcpy(path + 4, name, len);
    HANDLE h = CreateFileA(path, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return 0;
    DCB d = { .DCBlength = sizeof d };
    COMMTIMEOUTS t = { MAXDWORD, 0, 0, 0, 500 };
    BOOL ok = GetCommState(h, &d);
    d.BaudRate = baud; d.ByteSize = 8; d.Parity = NOPARITY; d.StopBits = ONESTOPBIT;
    d.fBinary = TRUE; d.fOutxCtsFlow = FALSE; d.fOutxDsrFlow = FALSE; d.fDsrSensitivity = FALSE; d.fOutX = FALSE; d.fInX = FALSE;
    d.fDtrControl = DTR_CONTROL_DISABLE; d.fRtsControl = RTS_CONTROL_DISABLE;
    if (!ok || !SetCommState(h, &d) || !SetCommTimeouts(h, &t)) { CloseHandle(h); return 0; }
    return (uint64_t)(uintptr_t)h;
}

int32_t mg_ptt_line(uint64_t h, int32_t dtr, int32_t on) {
    return EscapeCommFunction((HANDLE)(uintptr_t)h, dtr ? (on ? SETDTR : CLRDTR) : (on ? SETRTS : CLRRTS)) != 0;
}
int32_t mg_ptt_write(uint64_t h, const uint8_t *b, size_t len) { return mg_com_write(h, b, len); }
void mg_ptt_speed(uint64_t h, uint32_t baud) {
    DCB d = { .DCBlength = sizeof d };
    if (GetCommState((HANDLE)(uintptr_t)h, &d)) { d.BaudRate = baud; SetCommState((HANDLE)(uintptr_t)h, &d); }
    PurgeComm((HANDLE)(uintptr_t)h, PURGE_RXCLEAR);
}
// Windows does not tell here what is behind a port; one in use cannot be opened anyway.
uint64_t mg_plugs(uint8_t *out, size_t cap) {
    static uint8_t names[4096];
    size_t n = mg_com_list(names, sizeof names), at = 0;
    for (size_t i = 0; i < n;) {
        size_t k = i;
        while (k < n && names[k] != '\n') k++;
        if (k > i && at + 2 * (k - i) + 6 <= cap) {
            memcpy(out + at, names + i, k - i); at += k - i; out[at++] = '\t';
            memcpy(out + at, names + i, k - i); at += k - i;
            memcpy(out + at, "\t\t0\t\n", 5); at += 5;
        }
        i = k + 1;
    }
    return at;
}
int64_t mg_ptt_read(uint64_t h, uint8_t *b, size_t cap) { return mg_com_read(h, b, cap); }
void mg_ptt_close(uint64_t h) { CloseHandle((HANDLE)(uintptr_t)h); }

#else

// On Linux the "COM port" calls serve AX.25 interfaces of the kernel, through meghdoot-ax25.
// To the caller such an interface looks like a KISS TNC.
#include <dirent.h>
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <poll.h>
#include <signal.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <termios.h>
#include <unistd.h>

extern char **environ;

static _Thread_local char why[200];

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

int32_t mg_daylight(void) { return 0; }

// ---- Sound (ALSA, loaded when it is first needed) ----

typedef struct _snd_pcm pcm_t;
static struct {
    int ok;
    int (*open)(pcm_t **, const char *, int, int);
    int (*close)(pcm_t *);
    int (*params)(pcm_t *, int, int, unsigned, unsigned, int, unsigned);
    long (*readi)(pcm_t *, void *, unsigned long);
    long (*writei)(pcm_t *, const void *, unsigned long);
    int (*start)(pcm_t *);
    int (*drop)(pcm_t *);
    int (*prepare)(pcm_t *);
    int (*recover)(pcm_t *, int, int);
    int (*delay)(pcm_t *, long *);
    int (*state)(pcm_t *);
    int (*hint)(int, const char *, void ***);
    char *(*hint_get)(const void *, const char *);
    int (*hint_free)(void **);
    const char *(*text)(int);
    int (*on_error)(void (*)(const char *, int, const char *, int, const char *, ...));
} A;

struct snd { pcm_t *pcm; unsigned chans; int play; };

static void hush(const char *f, int l, const char *fn, int e, const char *fmt, ...) { (void)f; (void)l; (void)fn; (void)e; (void)fmt; }

static int alsa(void) {
    static int tried;
    if (__atomic_load_n(&tried, __ATOMIC_ACQUIRE) == 2) return A.ok;
    int none = 0;
    if (!__atomic_compare_exchange_n(&tried, &none, 1, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) {
        while (__atomic_load_n(&tried, __ATOMIC_ACQUIRE) != 2) usleep(1000);
        return A.ok;
    }
    void *l = dlopen("libasound.so.2", RTLD_NOW | RTLD_LOCAL);
    if (l) {
        A.ok = 1;
#define GET(field, name) do { void *p = dlsym(l, name); if (!p) A.ok = 0; memcpy(&A.field, &p, sizeof p); } while (0)
        GET(open, "snd_pcm_open"); GET(close, "snd_pcm_close"); GET(params, "snd_pcm_set_params");
        GET(readi, "snd_pcm_readi"); GET(writei, "snd_pcm_writei"); GET(start, "snd_pcm_start"); GET(drop, "snd_pcm_drop");
        GET(prepare, "snd_pcm_prepare"); GET(recover, "snd_pcm_recover"); GET(delay, "snd_pcm_delay"); GET(state, "snd_pcm_state");
        GET(hint, "snd_device_name_hint"); GET(hint_get, "snd_device_name_get_hint"); GET(hint_free, "snd_device_name_free_hint");
        GET(text, "snd_strerror"); GET(on_error, "snd_lib_error_set_handler");
#undef GET
        if (A.ok) A.on_error(hush);
    }
    __atomic_store_n(&tried, 2, __ATOMIC_RELEASE);
    return A.ok;
}

// "name<tab>description", one per line: the cards themselves, and the sound server.
uint64_t mg_snd_list(int32_t play, uint8_t *out, size_t cap) {
    void **all;
    size_t at = 0;
    if (!alsa() || A.hint(-1, "pcm", &all) < 0) return 0;
    for (void **h = all; *h; h++) {
        char *name = A.hint_get(*h, "NAME"), *desc = A.hint_get(*h, "DESC"), *io = A.hint_get(*h, "IOID");
        int fits = !io || !strcmp(io, play ? "Output" : "Input");
        int kind = name && (!strncmp(name, "plughw:", 7) || !strcmp(name, "default") || !strcmp(name, "pulse") || !strcmp(name, "pipewire"));
        if (fits && kind) {
            size_t n = strlen(name), d = desc ? strlen(desc) : 0;
            if (at + n + d + 2 <= cap) {
                memcpy(out + at, name, n); at += n; out[at++] = '\t';
                for (size_t i = 0; i < d; i++) out[at++] = desc[i] == '\n' || desc[i] == '\t' ? ' ' : (uint8_t)desc[i];
                out[at++] = '\n';
            }
        }
        free(name); free(desc); free(io);
    }
    A.hint_free(all);
    return at;
}

uint64_t mg_snd_open(const uint8_t *name, size_t len, int32_t play, uint32_t rate, uint32_t chans) {
    char dev[256];
    strcpy(why, "ALSA (libasound.so.2) is missing");
    if (!alsa()) return 0;
    strcpy(why, "no such sound card");
    if (len == 0 || len >= sizeof dev) return 0;
    memcpy(dev, name, len);
    dev[len] = 0;
    pcm_t *pcm = NULL;
    // Stream 0 plays, 1 records; mode 1 never waits; format 2 is 16 bit little endian; access 3 is interleaved.
    int r = A.open(&pcm, dev, play ? 0 : 1, 1);
    if (r >= 0) {
        r = A.params(pcm, 2, 3, chans, rate, 1, play ? 300000 : 500000);
        if (r >= 0 && !play) r = A.start(pcm);
        if (r < 0) A.close(pcm);
    }
    if (r < 0) { snprintf(why, sizeof why, "sound card: %s", A.text(r)); return 0; }
    struct snd *s = malloc(sizeof *s);
    if (!s) { A.close(pcm); return 0; }
    *s = (struct snd){ pcm, chans, play };
    return (uint64_t)(uintptr_t)s;
}

// Whole samples of all channels; 0 when there is nothing yet, -1 when the card is gone.
int64_t mg_snd_read(uint64_t h, int16_t *buf, size_t cap) {
    struct snd *s = (struct snd *)(uintptr_t)h;
    size_t at = 0;
    while (cap - at >= s->chans) {
        long n = A.readi(s->pcm, buf + at, (cap - at) / s->chans);
        if (n == -EAGAIN || n == 0) break;
        if (n < 0) {
            // Too late to take it all, or back from sleep: go on with what comes now.
            if (A.recover(s->pcm, (int)n, 1) < 0 || A.start(s->pcm) < 0) return -1;
            break;
        }
        at += (size_t)n * s->chans;
    }
    return (int64_t)at;
}

// How many samples were taken.
int64_t mg_snd_write(uint64_t h, const int16_t *buf, size_t len) {
    struct snd *s = (struct snd *)(uintptr_t)h;
    size_t at = 0;
    int tries = 0;
    while (len - at >= s->chans) {
        long n = A.writei(s->pcm, buf + at, (len - at) / s->chans);
        if (n == -EAGAIN || n == 0) break;
        if (n < 0) {
            if (++tries > 3 || A.recover(s->pcm, (int)n, 1) < 0) return -1;
            continue;
        }
        at += (size_t)n * s->chans;
    }
    // State 2 is "prepared": a short piece would wait for more.
    if (at > 0 && A.state(s->pcm) == 2) A.start(s->pcm);
    return (int64_t)at;
}

// Samples per channel that are still to be played.
int64_t mg_snd_left(uint64_t h) {
    struct snd *s = (struct snd *)(uintptr_t)h;
    long n = 0;
    // State 3 is "running"; after the last sample it changes.
    if (A.state(s->pcm) != 3 || A.delay(s->pcm, &n) < 0 || n < 0) return 0;
    return n;
}

// Forgets what has not been played, and is ready for the next time.
void mg_snd_drop(uint64_t h) {
    struct snd *s = (struct snd *)(uintptr_t)h;
    A.drop(s->pcm);
    A.prepare(s->pcm);
}

void mg_snd_close(uint64_t h) {
    struct snd *s = (struct snd *)(uintptr_t)h;
    A.drop(s->pcm);
    A.close(s->pcm);
    free(s);
}

// ---- Push-to-talk ----

// A serial port with both of its lines off, or a CM108 sound chip (/dev/hidraw...).
static const struct { uint32_t n; speed_t b; } speeds[] = { {1200, B1200}, {2400, B2400}, {4800, B4800}, {9600, B9600}, {19200, B19200}, {38400, B38400}, {57600, B57600}, {115200, B115200} };
static void set_speed(struct termios *t, uint32_t baud) {
    for (size_t i = 0; i < sizeof speeds / sizeof *speeds; i++) if (speeds[i].n == baud) cfsetspeed(t, speeds[i].b);
}
void mg_ptt_speed(uint64_t h, uint32_t baud) {
    struct termios t;
    if (tcgetattr((int)(h - 1), &t) == 0) { set_speed(&t, baud); tcsetattr((int)(h - 1), TCSADRAIN, &t); }
    tcflush((int)(h - 1), TCIFLUSH);
}

static int one_line(const char *dir, const char *file, char *out, size_t cap) {
    char p[PATH_MAX + 32];
    snprintf(p, sizeof p, "%s/%s", dir, file);
    FILE *f = fopen(p, "re");
    if (!f) return 0;
    int ok = fgets(out, (int)cap, f) != NULL;
    fclose(f);
    if (ok) out[strcspn(out, "\r\n\t")] = 0;
    return ok;
}

// The USB device that something in /sys/class belongs to, and the number of its interface.
static int usb_of(const char *cls, char *dev, char *iface) {
    char p[PATH_MAX], v[16];
    strcpy(iface, "00");
    if (!realpath(cls, p)) return 0;
    for (;;) {
        if (one_line(p, "bInterfaceNumber", v, sizeof v)) snprintf(iface, 3, "%.2s", v);
        if (one_line(p, "idVendor", v, sizeof v)) { strcpy(dev, p); return 1; }
        char *s = strrchr(p, '/');
        if (!s || s == p) return 0;
        *s = 0;
    }
}

// Whether one of this user's programs, this one included, has the port open.
static int held(const char *dev) {
    DIR *all = opendir("/proc");
    int yes = 0;
    for (struct dirent *e; all && !yes && (e = readdir(all));) {
        if (e->d_name[0] < '0' || e->d_name[0] > '9') continue;
        char d[300], l[700], to[300];
        snprintf(d, sizeof d, "/proc/%s/fd", e->d_name);
        DIR *fds = opendir(d);
        for (struct dirent *f; fds && !yes && (f = readdir(fds));) {
            snprintf(l, sizeof l, "%s/%s", d, f->d_name);
            ssize_t n = readlink(l, to, sizeof to - 1);
            if (n > 0) { to[n] = 0; yes = !strcmp(to, dev); }
        }
        if (fds) closedir(fds);
    }
    if (all) closedir(all);
    return yes;
}

// The sound card in the same device, or at the same hub inside it. Empty when there is none or more than one.
static void card_near(const char *usb, char *out, size_t cap) {
    char hub[PATH_MAX], p[300], dev[PATH_MAX], no[3], id[64];
    int n = 0;
    strcpy(hub, usb);
    char *s = strrchr(hub, '/');
    if (s) *s = 0;
    s = strrchr(hub, '/');
    int root = !s || !strncmp(s + 1, "usb", 3);
    out[0] = 0;
    for (int c = 0; c < 32; c++) {
        snprintf(p, sizeof p, "/sys/class/sound/card%d/device", c);
        if (!usb_of(p, dev, no)) continue;
        int same = !strcmp(dev, usb);
        char *t = strrchr(dev, '/');
        if (t) *t = 0;
        if (!same && (root || strcmp(dev, hub))) continue;
        snprintf(p, sizeof p, "/sys/class/sound/card%d", c);
        if (one_line(p, "id", id, sizeof id)) { snprintf(out, cap, "plughw:CARD=%s,DEV=0", id); n++; }
    }
    if (n != 1) out[0] = 0;
}

uint64_t mg_plugs(uint8_t *out, size_t cap) {
    struct dirent **all;
    size_t at = 0;
    int n = scandir("/sys/class/tty", &all, NULL, alphasort);
    for (int i = 0; i < n; i++) {
        const char *t = all[i]->d_name;
        char cls[300], dev[300], name[PATH_MAX], usb[PATH_MAX], no[3], v[16] = "", p[16] = "", id[40] = "", card[100] = "", line[PATH_MAX + 600];
        int serial = !strncmp(t, "ttyS", 4), want = serial || !strncmp(t, "ttyUSB", 6) || !strncmp(t, "ttyACM", 6);
        if (serial) {
            // Most of these names have no port behind them.
            snprintf(cls, sizeof cls, "/sys/class/tty/%s", t);
            want = one_line(cls, "type", v, sizeof v) && strcmp(v, "0");
        }
        if (want) {
            snprintf(dev, sizeof dev, "/dev/%s", t);
            strcpy(name, dev);
            snprintf(cls, sizeof cls, "/sys/class/tty/%s/device", t);
            if (!serial && usb_of(cls, usb, no)) {
                one_line(usb, "idVendor", v, sizeof v);
                one_line(usb, "idProduct", p, sizeof p);
                snprintf(id, sizeof id, "%s:%s:%s", v, p, no);
                card_near(usb, card, sizeof card);
            }
            // The name that stays the same wherever it is plugged in.
            DIR *by = serial ? NULL : opendir("/dev/serial/by-id");
            for (struct dirent *e; by && (e = readdir(by));) {
                char l[600], to[PATH_MAX];
                snprintf(l, sizeof l, "/dev/serial/by-id/%s", e->d_name);
                if (realpath(l, to) && !strcmp(to, dev) && strlen(l) < 256) strcpy(name, l);
            }
            if (by) closedir(by);
            int k = snprintf(line, sizeof line, "%s\t%s\t%s\t%d\t%s\n", name, dev, id, held(dev), card);
            if (k > 0 && at + (size_t)k <= cap) { memcpy(out + at, line, (size_t)k); at += (size_t)k; }
        }
        free(all[i]);
    }
    if (n >= 0) free(all);
    return at;
}

uint64_t mg_ptt_open(const uint8_t *name, size_t len, uint32_t baud) {
    char dev[256];
    strcpy(why, "the port for push-to-talk cannot be opened");
    if (len == 0 || len >= sizeof dev) return 0;
    memcpy(dev, name, len);
    dev[len] = 0;
    int fd = open(dev, O_RDWR | O_NOCTTY | O_NONBLOCK | O_CLOEXEC);
    if (fd < 0) { snprintf(why, sizeof why, "push-to-talk: %s", strerror(errno)); return 0; }
    if (strncmp(dev, "/dev/hidraw", 11) != 0) {
        // Opening raises both lines.
        int both = TIOCM_RTS | TIOCM_DTR;
        int set = ioctl(fd, TIOCMBIC, &both);
        struct termios t;
        if (tcgetattr(fd, &t) < 0) { snprintf(why, sizeof why, "push-to-talk: this is no serial port"); close(fd); return 0; }
        cfmakeraw(&t);
        // HUPCL: both lines drop when the program ends, in whatever way.
        t.c_cflag |= CLOCAL | CREAD | HUPCL;
        t.c_cflag &= ~(tcflag_t)(CRTSCTS | CSTOPB);
        set_speed(&t, baud);
        tcsetattr(fd, TCSANOW, &t);
        // Setting the speed may raise them again.
        if (set == 0) ioctl(fd, TIOCMBIC, &both);
    }
    return (uint64_t)fd + 1;
}

int32_t mg_ptt_line(uint64_t h, int32_t dtr, int32_t on) {
    int bit = dtr ? TIOCM_DTR : TIOCM_RTS;
    return ioctl((int)(h - 1), on ? TIOCMBIS : TIOCMBIC, &bit) == 0;
}

int32_t mg_ptt_write(uint64_t h, const uint8_t *b, size_t len) { return write((int)(h - 1), b, len) == (ssize_t)len; }
int64_t mg_ptt_read(uint64_t h, uint8_t *b, size_t cap) {
    ssize_t n = read((int)(h - 1), b, cap);
    return n >= 0 ? n : errno == EAGAIN || errno == EINTR ? 0 : -1;
}
void mg_ptt_close(uint64_t h) { close((int)(h - 1)); }

#endif
