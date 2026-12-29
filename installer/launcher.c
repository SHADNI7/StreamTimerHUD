/*
 * Native Windows x64 launcher for StreamTimer HUD installer.
 * The only executed child is the system's Windows PowerShell, running the
 * embedded installer source. No installation of or execution of the DLL here.
 * No elevation, networking, registry writes, or OBS configuration changes.
 */
#define WIN32_LEAN_AND_MEAN
#define UNICODE 1
#define _UNICODE 1
#include <windows.h>
#include <strsafe.h>
#include <string.h>

#define ID_PAYLOAD 101

static int show_failure(const wchar_t *message, DWORD code) {
    wchar_t text[1024];
    if (FAILED(StringCchPrintfW(text, ARRAYSIZE(text),
        L"%ls\n\nКод ошибки Windows: %lu\nНичего не запускайте повторно, пока причина не ясна.", message, (unsigned long)code))) {
        return 1;
    }
    MessageBoxW(NULL, text, L"StreamTimer HUD — установщик", MB_OK | MB_ICONERROR);
    return 1;
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE previous, PWSTR args, int show) {
    (void)previous; (void)args; (void)show;
    wchar_t temp_dir[MAX_PATH + 1] = {0};
    wchar_t temp_file[MAX_PATH + 1] = {0};
    wchar_t powershell[MAX_PATH + 128] = {0};

    HRSRC res = FindResourceW(instance, MAKEINTRESOURCEW(ID_PAYLOAD), RT_RCDATA);
    if (!res) return show_failure(L"Встроенный установочный пакет отсутствует.", GetLastError());
    DWORD payload_len = SizeofResource(instance, res);
    HGLOBAL loaded = LoadResource(instance, res);
    const void *payload = loaded ? LockResource(loaded) : NULL;
    if (!payload || payload_len == 0) return show_failure(L"Встроенный пакет повреждён.", GetLastError());

    UINT syslen = GetSystemDirectoryW(powershell, ARRAYSIZE(powershell));
    if (syslen == 0 || syslen >= ARRAYSIZE(powershell))
        return show_failure(L"Системная папка Windows не найдена.", GetLastError());
    if (FAILED(StringCchCatW(powershell, ARRAYSIZE(powershell),
        L"\\WindowsPowerShell\\v1.0\\powershell.exe")))
        return show_failure(L"Слишком длинный системный путь.", ERROR_INSUFFICIENT_BUFFER);
    DWORD attributes = GetFileAttributesW(powershell);
    if (attributes == INVALID_FILE_ATTRIBUTES || (attributes & FILE_ATTRIBUTE_DIRECTORY))
        return show_failure(L"Windows PowerShell не найден. Установщик не изменяет настройки Windows.", ERROR_FILE_NOT_FOUND);

    DWORD temp_len = GetTempPathW(ARRAYSIZE(temp_dir), temp_dir);
    if (temp_len == 0 || temp_len >= MAX_PATH)
        return show_failure(L"Временная папка недоступна.", GetLastError());
    if (!GetTempFileNameW(temp_dir, L"HUD", 0, temp_file))
        return show_failure(L"Невозможно создать временный файл установщика.", GetLastError());

    // GetTempFileNameW created a new unique installer-owned file.
    // Open the existing empty reservation; don't follow a substituted reparse point.
    HANDLE file = CreateFileW(temp_file, GENERIC_WRITE, 0, NULL, OPEN_EXISTING,
                    FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OPEN_REPARSE_POINT, NULL);
    if (file == INVALID_HANDLE_VALUE) {
        DWORD code = GetLastError(); DeleteFileW(temp_file);
        return show_failure(L"Нет доступа к временному файлу.", code);
    }
    BY_HANDLE_FILE_INFORMATION info;
    LARGE_INTEGER size;
    if (!GetFileInformationByHandle(file, &info) ||
        (info.dwFileAttributes & (FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_DIRECTORY)) ||
        !GetFileSizeEx(file, &size) || size.QuadPart != 0) {
        CloseHandle(file); // malicious/concurrent replacement: do not overwrite or delete it.
        return show_failure(L"Временный файл изменился до записи. Установка остановлена.", ERROR_INVALID_DATA);
    }

    DWORD written = 0;
    BOOL ok = WriteFile(file, payload, payload_len, &written, NULL);
    DWORD write_err = ok ? ERROR_WRITE_FAULT : GetLastError();
    if (ok && written == payload_len) {
        ok = FlushFileBuffers(file);
        if (!ok) write_err = GetLastError();
    }
    CloseHandle(file);
    if (!ok || written != payload_len) {
        DeleteFileW(temp_file);
        return show_failure(L"Не удалось сохранить встроенный пакет во временной папке.", write_err);
    }

    // Hold a read-only sharing lock for the child's lifetime, and byte-verify the
    // file after reopening it. Other processes cannot replace, rename or write it.
    HANDLE verify_lock = CreateFileW(temp_file, GENERIC_READ, FILE_SHARE_READ, NULL,
                        OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, NULL);
    if (verify_lock == INVALID_HANDLE_VALUE) {
        return show_failure(L"Не удалось заблокировать временный файл для чтения.", GetLastError());
    }
    if (!GetFileInformationByHandle(verify_lock, &info) ||
        (info.dwFileAttributes & (FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_DIRECTORY)) ||
        !GetFileSizeEx(verify_lock, &size) || size.QuadPart != payload_len) {
        CloseHandle(verify_lock);
        return show_failure(L"Временный файл был изменён. Установка остановлена.", ERROR_INVALID_DATA);
    }
    const unsigned char *expected = (const unsigned char *)payload;
    unsigned char chunk[8192];
    DWORD offset = 0;
    while (offset < payload_len) {
        DWORD need = payload_len - offset;
        if (need > sizeof(chunk)) need = sizeof(chunk);
        DWORD got = 0;
        if (!ReadFile(verify_lock, chunk, need, &got, NULL) || got != need ||
            memcmp(chunk, expected + offset, need) != 0) {
            CloseHandle(verify_lock);
            return show_failure(L"Проверка временного пакета не пройдена.", ERROR_INVALID_DATA);
        }
        offset += need;
    }

    // Child inherits this process-local variable only. No user/system variable is persisted.
    if (!SetEnvironmentVariableW(L"HUD_SETUP_SELF", temp_file)) {
        DWORD code = GetLastError(); CloseHandle(verify_lock); DeleteFileW(temp_file);
        return show_failure(L"Не удалось передать источник установщику.", code);
    }

    // Explicit Windows system executable, no shell and no interpolated user path.
    // CREATE_NO_WINDOW suppresses the console only; WinForms displays its own dialog.
    wchar_t command[] =
        L"\"powershell.exe\" -NoLogo -NoProfile -STA -Command "
        L"\"$ErrorActionPreference='Stop'; try { "
        L"$l=[IO.File]::ReadAllLines($env:HUD_SETUP_SELF,[Text.Encoding]::UTF8); "
        L"$i=[Array]::IndexOf($l,'#--HUD-PS-BEGIN--'); "
        L"$j=[Array]::IndexOf($l,'#--HUD-PS-END--'); "
        L"if($i -lt 0 -or $j -le $i){throw 'Installer script is missing.'}; "
        L"$s=[string]::Join([Environment]::NewLine,$l[($i+1)..($j-1)]); "
        L"& ([ScriptBlock]::Create($s)) "
        L"} catch { try { Add-Type -AssemblyName System.Windows.Forms; "
        L"[void][System.Windows.Forms.MessageBox]::Show($_.Exception.Message,'StreamTimer HUD') } catch {}; exit 1 }\"";

    STARTUPINFOW si = {0};
    PROCESS_INFORMATION pi = {0};
    si.cb = sizeof(si);
    if (!CreateProcessW(powershell, command, NULL, NULL, FALSE, CREATE_NO_WINDOW,
                        NULL, NULL, &si, &pi)) {
        DWORD code = GetLastError();
        CloseHandle(verify_lock);
        DeleteFileW(temp_file);
        return show_failure(L"Не удалось запустить графическую оболочку Windows PowerShell.", code);
    }
    CloseHandle(pi.hThread);
    DWORD wait = WaitForSingleObject(pi.hProcess, INFINITE);
    DWORD exit_code = 1;
    if (wait != WAIT_OBJECT_0 || !GetExitCodeProcess(pi.hProcess, &exit_code)) {
        DWORD code = GetLastError();
        CloseHandle(pi.hProcess);
        CloseHandle(verify_lock);
        // Keep payload when child status cannot be verified; don't delete while child may need it.
        return show_failure(L"Не удалось проверить завершение установщика.", code);
    }
    CloseHandle(pi.hProcess);
    CloseHandle(verify_lock);
    DeleteFileW(temp_file);
    if (exit_code != 0)
        return show_failure(L"Графический установщик завершился с ошибкой. Проверьте сообщение установщика или руководство.", exit_code);
    return 0;
}
