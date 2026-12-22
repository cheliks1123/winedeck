/* Пробная Windows-программа: проверяет, что Wine вообще запускает наши .exe, и какие DLL (DirectX, VC++ и т.д.) есть в чистом префиксе.
 * Пишет всё в stdout и в probe_result.txt рядом с exe (то есть в текущую папку, а значит проверяет и рабочую папку запуска).
 * Последняя строка файла: CORE_OK (ядро работает) или CORE_FAIL. Отсутствие DirectX-библиотек ядро не ломает, они идут как INFO. */
#include <windows.h>
#include <stdio.h>
#include <string.h>

static FILE *out;
static int core_fail = 0;
#define LOG(...) do { printf(__VA_ARGS__); fflush(stdout); if (out) { fprintf(out, __VA_ARGS__); fflush(out); } } while (0)
static void core(const char *name, int ok) { LOG("%s %s\n", ok ? "PASS" : "FAIL", name); if (!ok) core_fail = 1; }

static DWORD WINAPI worker(LPVOID p) { *(volatile int *)p = 42; return 0; }

static void release(void *obj) { if (obj) (*(void (WINAPI ***)(void *))obj)[2](obj); }  /* IUnknown::Release, слот 2 */

int main(void) {
    char cwd[MAX_PATH] = "";
    GetCurrentDirectoryA(MAX_PATH, cwd);
    out = fopen("probe_result.txt", "w");
    LOG("cwd=%s\n", cwd);
    core("файл probe_result.txt создан в рабочей папке", out != NULL);

    /* файлы */
    FILE *f = fopen("probe_tmp.bin", "wb");
    int fok = 0;
    if (f) { fwrite("swing", 1, 5, f); fclose(f); f = fopen("probe_tmp.bin", "rb"); char b[8] = {0}; if (f) { fok = fread(b, 1, 5, f) == 5 && !memcmp(b, "swing", 5); fclose(f); } }
    DeleteFileA("probe_tmp.bin");
    core("запись и чтение файла", fok);

    /* реестр */
    HKEY k; DWORD v = 7, got = 0, sz = sizeof got, type = 0; int rok = 0;
    if (RegCreateKeyExA(HKEY_CURRENT_USER, "Software\\SwingProbe", 0, NULL, 0, KEY_ALL_ACCESS, NULL, &k, NULL) == ERROR_SUCCESS) {
        RegSetValueExA(k, "v", 0, REG_DWORD, (BYTE *)&v, sizeof v);
        rok = RegQueryValueExA(k, "v", NULL, &type, (BYTE *)&got, &sz) == ERROR_SUCCESS && got == 7;
        RegCloseKey(k); RegDeleteKeyA(HKEY_CURRENT_USER, "Software\\SwingProbe");
    }
    core("реестр", rok);

    /* потоки */
    volatile int val = 0; HANDLE th = CreateThread(NULL, 0, worker, (LPVOID)&val, 0, NULL);
    int tok = th && WaitForSingleObject(th, 5000) == WAIT_OBJECT_0 && val == 42;
    core("потоки", tok);

    /* системные вещи */
    char sys[MAX_PATH] = ""; GetSystemDirectoryA(sys, MAX_PATH);
    core("системная папка Windows", sys[0] != 0 && GetFileAttributesA(sys) != INVALID_FILE_ATTRIBUTES);
    LARGE_INTEGER fr, t1, t2; QueryPerformanceFrequency(&fr); QueryPerformanceCounter(&t1); Sleep(50); QueryPerformanceCounter(&t2);
    core("таймер и Sleep", fr.QuadPart > 0 && t2.QuadPart > t1.QuadPart);
    SYSTEM_INFO si; GetSystemInfo(&si);
    LOG("INFO  Windows %lu.%lu, процессоров: %lu\n", (unsigned long)(GetVersion() & 0xff), (unsigned long)((GetVersion() >> 8) & 0xff), (unsigned long)si.dwNumberOfProcessors);

    /* DLL, которые просят игры */
    static const char *dlls[] = {
        "d3d9.dll", "d3d10.dll", "d3d11.dll", "d3d12.dll", "dxgi.dll", "d3dcompiler_47.dll", "d3dcompiler_43.dll",
        "d3dx9_43.dll", "d3dx10_43.dll", "d3dx11_43.dll", "xinput1_3.dll", "xinput1_4.dll", "xaudio2_7.dll", "xaudio2_9.dll",
        "dinput8.dll", "dsound.dll", "msvcp140.dll", "vcruntime140.dll", "vcruntime140_1.dll", "msvcp120.dll", "msvcr120.dll", "msvcp100.dll", "msvcr100.dll",
        "ucrtbase.dll", "mfplat.dll", "winhttp.dll", "crypt32.dll", "vulkan-1.dll", NULL };
    int miss = 0;
    for (int i = 0; dlls[i]; i++) {
        HMODULE m = LoadLibraryA(dlls[i]);
        LOG("INFO  dll %-20s %s\n", dlls[i], m ? "есть" : "НЕТ");
        if (m) FreeLibrary(m); else miss++;
    }
    LOG("INFO  не нашлось DLL: %d из %d\n", miss, (int)(sizeof dlls / sizeof *dlls) - 1);

    /* графика: только информация, в облачном раннере виртуальная GPU, поэтому ядро от этого не зависит */
    HMODULE d11 = LoadLibraryA("d3d11.dll");
    if (d11) {
        typedef HRESULT (WINAPI *Create11)(void *, UINT, HMODULE, UINT, const UINT *, UINT, UINT, void **, UINT *, void **);
        Create11 c = (Create11)GetProcAddress(d11, "D3D11CreateDevice");
        void *dev = NULL, *ctx = NULL; UINT lvl = 0;
        HRESULT hr = c ? c(NULL, 1 /* HARDWARE */, NULL, 0, NULL, 0, 7 /* SDK */, &dev, &lvl, &ctx) : (HRESULT)-1;
        LOG("INFO  D3D11CreateDevice: hr=0x%08lx feature_level=0x%x\n", (unsigned long)hr, lvl);
        release(ctx); release(dev);
    }
    HMODULE d9 = LoadLibraryA("d3d9.dll");
    if (d9) {
        typedef void *(WINAPI *Create9)(UINT);
        Create9 c = (Create9)GetProcAddress(d9, "Direct3DCreate9");
        void *o = c ? c(32) : NULL;
        LOG("INFO  Direct3DCreate9: %s\n", o ? "объект создан" : "не создался");
        release(o);
    }

    LOG("%s\n", core_fail ? "CORE_FAIL" : "CORE_OK");
    if (out) fclose(out);
    return core_fail;
}
