/* Обёртка для steamwebhelper.exe (встроенный Chromium в Steam).
 * Под Wine 11 на macOS окно Steam чёрное, т.к. Metal-вывод из дочернего процесса не доходит до окна.
 * Обёртка запускает настоящий steamwebhelper_real.exe с --disable-gpu --single-process.
 * Флаги добавляются только главному процессу (у дочерних есть --type=).
 * Сборка: x86_64-w64-mingw32-gcc -O2 -s -o steamwebhelper_wrapper.exe steamwebhelper_wrapper.c */
#include <windows.h>

__attribute__((used)) const char winedeck_marker[] = "WINEDECK_WEBHELPER_WRAPPER";

int main(void) {
  wchar_t real[MAX_PATH * 2];
  DWORD n = GetModuleFileNameW(NULL, real, MAX_PATH * 2);
  if (n == 0 || n >= MAX_PATH * 2) return 1;
  while (n > 0 && real[n - 1] != L'\\' && real[n - 1] != L'/') n--;
  real[n] = 0;
  lstrcatW(real, L"steamwebhelper_real.exe");

  const wchar_t* p = GetCommandLineW();  /* пропускаем argv[0] */
  if (*p == L'"') { p++; while (*p && *p != L'"') p++; if (*p) p++; }
  else while (*p && *p != L' ' && *p != L'\t') p++;
  while (*p == L' ' || *p == L'\t') p++;

  int child = 0;  /* есть ли --type= в аргументах */
  for (const wchar_t* q = p; *q; q++)
    if (q[0] == L'-' && q[1] == L'-' && q[2] == L't' && q[3] == L'y' && q[4] == L'p' && q[5] == L'e' && q[6] == L'=') { child = 1; break; }

  SIZE_T len = lstrlenW(p) + lstrlenW(real) + 64;
  wchar_t* cmd = (wchar_t*)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, len * sizeof(wchar_t));
  if (!cmd) return 1;
  lstrcatW(cmd, L"\""); lstrcatW(cmd, real); lstrcatW(cmd, L"\" "); lstrcatW(cmd, p);
  if (!child) lstrcatW(cmd, L" --disable-gpu --single-process");

  STARTUPINFOW si; PROCESS_INFORMATION pi;
  ZeroMemory(&si, sizeof si); si.cb = sizeof si; GetStartupInfoW(&si);
  if (!CreateProcessW(real, cmd, NULL, NULL, TRUE, 0, NULL, NULL, &si, &pi)) return 2;
  WaitForSingleObject(pi.hProcess, INFINITE);
  DWORD code = 0; GetExitCodeProcess(pi.hProcess, &code);
  return (int)code;
}
