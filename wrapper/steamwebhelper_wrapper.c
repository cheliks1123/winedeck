/* Обёртка для steamwebhelper.exe (встроенный Chromium в Steam).
 * Запускает настоящий steamwebhelper_real.exe, добавляя флаги ГЛАВНОМУ процессу (у дочерних есть --type=).
 * Флаги берутся из первой строки файла steamwebhelper_flags.txt рядом с обёрткой (его пишет WineDeck, настройка webflags).
 * Если файла нет, используется  --disable-gpu --single-process.  Пустой файл = без доп. флагов.
 * Сборка (GUI-подсистема, без окна консоли):
 *   x86_64-w64-mingw32-gcc -O2 -s -mwindows -o steamwebhelper_wrapper.exe steamwebhelper_wrapper.c */
#include <windows.h>

__attribute__((used)) const char winedeck_marker[] = "WINEDECK_WEBHELPER_WRAPPER";

int main(void) {
  wchar_t dir[MAX_PATH * 2], real[MAX_PATH * 2], flagsFile[MAX_PATH * 2];
  DWORD n = GetModuleFileNameW(NULL, dir, MAX_PATH * 2);
  if (n == 0 || n >= MAX_PATH * 2) return 1;
  while (n > 0 && dir[n - 1] != L'\\' && dir[n - 1] != L'/') n--;
  dir[n] = 0;
  lstrcpyW(real, dir); lstrcatW(real, L"steamwebhelper_real.exe");
  lstrcpyW(flagsFile, dir); lstrcatW(flagsFile, L"steamwebhelper_flags.txt");

  wchar_t flags[512]; flags[0] = 0;
  lstrcpyW(flags, L" --disable-gpu --single-process");  /* по умолчанию */
  HANDLE h = CreateFileW(flagsFile, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
  if (h != INVALID_HANDLE_VALUE) {
    char buf[400]; DWORD got = 0; ZeroMemory(buf, sizeof buf);
    ReadFile(h, buf, sizeof buf - 1, &got, NULL); CloseHandle(h);
    for (DWORD i = 0; i < got; i++) if (buf[i] == '\r' || buf[i] == '\n') { buf[i] = 0; break; }
    flags[0] = L' '; flags[1] = 0;
    if (buf[0]) MultiByteToWideChar(CP_UTF8, 0, buf, -1, flags + 1, 500);
    else flags[0] = 0;
  }

  const wchar_t* p = GetCommandLineW();  /* пропускаем argv[0] */
  if (*p == L'"') { p++; while (*p && *p != L'"') p++; if (*p) p++; }
  else while (*p && *p != L' ' && *p != L'\t') p++;
  while (*p == L' ' || *p == L'\t') p++;

  int child = 0;  /* есть ли --type= в аргументах */
  for (const wchar_t* q = p; *q; q++)
    if (q[0] == L'-' && q[1] == L'-' && q[2] == L't' && q[3] == L'y' && q[4] == L'p' && q[5] == L'e' && q[6] == L'=') { child = 1; break; }

  SIZE_T len = lstrlenW(p) + lstrlenW(real) + lstrlenW(flags) + 16;
  wchar_t* cmd = (wchar_t*)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, len * sizeof(wchar_t));
  if (!cmd) return 1;
  lstrcatW(cmd, L"\""); lstrcatW(cmd, real); lstrcatW(cmd, L"\" "); lstrcatW(cmd, p);
  if (!child) lstrcatW(cmd, flags);

  STARTUPINFOW si; PROCESS_INFORMATION pi;
  ZeroMemory(&si, sizeof si); si.cb = sizeof si; GetStartupInfoW(&si);
  if (!CreateProcessW(real, cmd, NULL, NULL, TRUE, 0, NULL, NULL, &si, &pi)) return 2;
  WaitForSingleObject(pi.hProcess, INFINITE);
  DWORD code = 0; GetExitCodeProcess(pi.hProcess, &code);
  return (int)code;
}
