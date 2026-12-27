#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef PIB_HOST
#include "release.h"
#else
#include "../build/tmp-power-linux-x64/release.h"
#endif
#ifdef _WIN32
#include <windows.h>
#include <process.h>
#else
#include <unistd.h>
#include <limits.h>
#ifdef __APPLE__
#include <mach-o/dyld.h>
#elif defined(__FreeBSD__)
#include <sys/types.h>
#include <sys/sysctl.h>
#endif
#endif

/* 0 identifies a candidate, 1 checks, 2 installs. Never interpret a path as code. */
int pib_update(int action) {
  if (!action) return puts(PIB_BUILD " " PIB_TARGET) < 0;
  if (action > 2) { fputs("Usage: pib update [--check]\n", stderr); return 1; }
#ifdef _WIN32
  wchar_t exe[32768], shell[MAX_PATH], pid[24];
  DWORD n = GetModuleFileNameW(NULL, exe, 32768);
  UINT k = GetSystemDirectoryW(shell, MAX_PATH);
  if (!n || n >= 32768 || !k || k >= MAX_PATH - 40) return 1;
  wcscat(shell, L"\\WindowsPowerShell\\v1.0\\powershell.exe");
  swprintf(pid, 24, L"%lu", GetCurrentProcessId());
  if (!SetEnvironmentVariableW(L"PIB_EXE", exe) || !SetEnvironmentVariableW(L"PIB_PARENT", pid)
      || !SetEnvironmentVariableA("PIB_TARGET", PIB_TARGET) || !SetEnvironmentVariableA("PIB_BUILD", PIB_BUILD)
      || !SetEnvironmentVariableW(L"PIB_CHECK", action == 1 ? L"1" : L"0")) return 1;
  wchar_t event[64];
  swprintf(event, 64, L"Local\\pib-update-%ls", pid);
  HANDLE ready = CreateEventW(NULL, TRUE, FALSE, event);
  if (!ready || GetLastError() == ERROR_ALREADY_EXISTS) return 1;
  intptr_t result = _wspawnl(action == 1 ? _P_WAIT : _P_NOWAIT, shell, L"powershell",
      L"-NoProfile", L"-NonInteractive", L"-Command", PIB_SCRIPT, (wchar_t *)NULL);
  if (result == -1) { perror("PowerShell"); return 1; }
  if (action == 1) return (int)result;
  HANDLE handles[] = {ready, (HANDLE)result};
  DWORD done = WaitForMultipleObjects(2, handles, FALSE, 30000);
  if (done != WAIT_OBJECT_0) { fputs("Update helper failed to start.\n", stderr); return 1; }
  CloseHandle(ready);
  CloseHandle((HANDLE)result);
  puts("PowerShell will finish the update after pib exits. Watch this terminal for the result.");
  return 0;
#else
  char path[PATH_MAX];
#ifdef __APPLE__
  uint32_t size = sizeof path;
  if (_NSGetExecutablePath(path, &size)) return 1;
#elif defined(__FreeBSD__)
  int mib[] = {CTL_KERN, KERN_PROC, KERN_PROC_PATHNAME, -1};
  size_t size = sizeof path;
  if (sysctl(mib, 4, path, &size, NULL, 0)) return 1;
#else
  ssize_t n = readlink("/proc/self/exe", path, sizeof path);
  if (n < 1 || n >= (ssize_t)sizeof path) { perror("/proc/self/exe"); return 1; }
  path[n] = 0;
#endif
  char file[PATH_MAX];
  if (!realpath(path, file)) { perror(path); return 1; }
  const char *shell = access("/bin/sh", X_OK) == 0 ? "/bin/sh" : "/system/bin/sh";
  execl(shell, "sh", "-c", PIB_SCRIPT, "pib update", file, PIB_TARGET, PIB_BUILD,
        action == 1 ? "check" : "apply", (char *)NULL);
  perror(shell);
  return 1;
#endif
}
