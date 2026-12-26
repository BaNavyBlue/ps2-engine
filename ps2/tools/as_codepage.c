/* (build 220) A program started as on a Windows whose ANSI code page is
 * another (docs/harness.md, "(build 220)"):
 *
 *     as_codepage 1252 PROGRAM [ARGS...]
 *
 * Windows' narrow calls -- fopen, getenv, _mkdir, main()'s arguments --
 * read and write names in the ANSI code page, which is the system's: 1252
 * on most, 932 in Japan, and UTF-8 where "Use Unicode UTF-8 for worldwide
 * language support" is on, as it is on the desktop this port is made on.
 * There every name fits, and a player's name that 1252 cannot hold breaks
 * nothing. Changing the setting wants an administrator and a restart, so
 * this starts one program under another page instead: the process is made
 * suspended, the page's own table (C_1252.NLS in the system's folder) is
 * put where the process looks for its ANSI and OEM tables, and it goes on.
 * The system does the rest as it would at any start, a program's manifest
 * naming UTF-8 as its own page included.
 *
 * The place is the process environment block's AnsiCodePageData and
 * OemCodePageData, not documented by Microsoft: x86-64 alone, tried on
 * Windows 10 19044. If a Windows moves them the program starts under the
 * system's page, which tools/codepage_check.py finds out before it trusts
 * a run: `as_codepage 1252 as_codepage` prints the page it was started
 * under.
 *
 * Nothing but the process it starts is touched, and that one ends with it
 * (a job object's). Its exit code is the program's; 125 when it could not be
 * started so. */

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <winternl.h>

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#ifndef _WIN64
#error "as_codepage.c knows the 64-bit process environment block alone"
#endif

#define NOT_STARTED        125
#define PEB_ANSI_TABLE     0xA0     /* AnsiCodePageData, then OemCodePageData */

typedef NTSTATUS(NTAPI *QueryProcess)(HANDLE, PROCESSINFOCLASS, PVOID, ULONG,
                                      PULONG);

static int fail(const char *what)
{
    fprintf(stderr, "as_codepage: %s (error %lu)\n", what, GetLastError());
    return NOT_STARTED;
}

/* The page's table, whole (malloc'd), or NULL. */
static void *page_table(const wchar_t *page, size_t *size)
{
    wchar_t path[MAX_PATH + 32];
    UINT    n = GetSystemDirectoryW(path, MAX_PATH);
    if (n == 0 || n >= MAX_PATH) {
        return NULL;
    }
    swprintf(path + n, 32, L"\\C_%.8ls.NLS", page);
    FILE *f = _wfopen(path, L"rb");
    if (f == NULL) {
        return NULL;
    }
    void *data = NULL;
    long  len  = -1;
    if (fseek(f, 0, SEEK_END) == 0) {
        len = ftell(f);
    }
    if (len > 0 && fseek(f, 0, SEEK_SET) == 0) {
        data = malloc((size_t)len);
    }
    if (data != NULL && fread(data, 1, (size_t)len, f) != (size_t)len) {
        free(data);
        data = NULL;
    }
    fclose(f);
    *size = (data != NULL) ? (size_t)len : 0;
    return data;
}

/* The suspended process given the table as its ANSI and OEM pages'. */
static bool give_table(HANDLE process, const void *table, size_t size)
{
    HMODULE      ntdll = GetModuleHandleW(L"ntdll.dll");
    QueryProcess query = NULL;
    if (ntdll != NULL) {
        FARPROC found = GetProcAddress(ntdll, "NtQueryInformationProcess");
        memcpy(&query, &found, sizeof query);
    }
    PROCESS_BASIC_INFORMATION info;
    if (query == NULL
        || query(process, ProcessBasicInformation, &info, sizeof info,
                 NULL) != 0) {
        return false;
    }
    void *there = VirtualAllocEx(process, NULL, size,
                                 MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (there == NULL
        || !WriteProcessMemory(process, there, table, size, NULL)) {
        return false;
    }
    void *both[2] = {there, there};
    return WriteProcessMemory(process,
                              (char *)info.PebBaseAddress + PEB_ANSI_TABLE,
                              both, sizeof both, NULL) != 0;
}

/* The process in a job that ends it when this one ends, however it does: a
 * check that gives a run up kills what it started, and that is this. */
static bool tie(HANDLE process)
{
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits;
    memset(&limits, 0, sizeof limits);
    limits.BasicLimitInformation.LimitFlags =
        JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    HANDLE job = CreateJobObjectW(NULL, NULL);      /* open till the end */
    return job != NULL
        && SetInformationJobObject(job, JobObjectExtendedLimitInformation,
                                   &limits, sizeof limits)
        && AssignProcessToJobObject(job, process);
}

/* The command line from its third word on, as it was given: past the
 * launcher's name (quoted or not) and the page. */
static wchar_t *program_line(void)
{
    wchar_t *p = GetCommandLineW();
    for (int word = 0; word < 2; word++) {
        bool quoted = false;
        while (*p != L'\0' && (quoted || (*p != L' ' && *p != L'\t'))) {
            if (*p == L'"') {
                quoted = !quoted;
            }
            p++;
        }
        while (*p == L' ' || *p == L'\t') {
            p++;
        }
    }
    return p;
}

int wmain(int argc, wchar_t **argv)
{
    if (argc == 1) {
        printf("%u\n", GetACP());
        return 0;
    }
    if (argc < 3) {
        fprintf(stderr, "as_codepage PAGE PROGRAM [ARGS...]\n");
        return NOT_STARTED;
    }
    size_t size  = 0;
    void  *table = page_table(argv[1], &size);
    if (table == NULL) {
        return fail("no table for that code page");
    }
    STARTUPINFOW        si;
    PROCESS_INFORMATION pi;
    memset(&si, 0, sizeof si);
    si.cb = sizeof si;
    if (!CreateProcessW(NULL, program_line(), NULL, NULL, TRUE,
                        CREATE_SUSPENDED, NULL, NULL, &si, &pi)) {
        free(table);
        return fail("the program cannot be started");
    }
    DWORD code = NOT_STARTED;
    if (!tie(pi.hProcess) || !give_table(pi.hProcess, table, size)) {
        fail("the code page cannot be set");
        TerminateProcess(pi.hProcess, NOT_STARTED);
    } else {
        ResumeThread(pi.hThread);
        WaitForSingleObject(pi.hProcess, INFINITE);
        GetExitCodeProcess(pi.hProcess, &code);
    }
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    free(table);
    return (int)code;
}
