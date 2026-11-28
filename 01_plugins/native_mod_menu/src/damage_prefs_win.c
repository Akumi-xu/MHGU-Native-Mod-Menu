#include <stdio.h>
#include <string.h>
#include <wchar.h>
#include <windows.h>

#include "damage_settings.h"

/* Separate overrides permit the shipped plugin to keep its own Forge INI. */
enum { INI_LIMIT = 1024 };

static bool override_path(wchar_t path[MAX_PATH], const char *save_root)
{
    wchar_t root[MAX_PATH];
    if (!save_root || !MultiByteToWideChar(CP_ACP, 0, save_root, -1, root, MAX_PATH))
        return false;
    int size = swprintf(path, MAX_PATH, L"%ls\\save_0\\gu_damage_settings.ini", root);
    return size >= 0 && size < MAX_PATH;
}

static bool read_ini(const wchar_t *path, char data[INI_LIMIT + 1])
{
    HANDLE file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) {
        data[0] = 0;
        return GetLastError() == ERROR_FILE_NOT_FOUND;
    }
    DWORD size = 0;
    bool ok = ReadFile(file, data, INI_LIMIT + 1, &size, NULL);
    CloseHandle(file);
    if (!ok || size > INI_LIMIT || memchr(data, 0, size))
        return false;
    data[size] = 0;
    return true;
}

static bool write_ini(const wchar_t *path, const char *data, DWORD size)
{
    wchar_t temp[MAX_PATH];
    int written = swprintf(temp, MAX_PATH, L"%ls.%lu.tmp", path, (unsigned long)GetCurrentProcessId());
    if (written < 0 || written >= MAX_PATH)
        return false;
    HANDLE file = CreateFileW(temp, GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE)
        return false;
    DWORD bytes = 0;
    bool ok = WriteFile(file, data, size, &bytes, NULL) && bytes == size && FlushFileBuffers(file);
    CloseHandle(file);
    if (ok)
        ok = MoveFileExW(temp, path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
    if (!ok)
        DeleteFileW(temp);
    return ok;
}

bool damage_save_value(const char *save_root, const char *key, const char *value)
{
    wchar_t path[MAX_PATH];
    char data[INI_LIMIT + 1], output[INI_LIMIT + 1];
    if (!override_path(path, save_root) || !read_ini(path, data))
        return false;
    size_t used = 0, key_len = strlen(key);
    for (const char *line = data; *line;) {
        const char *next = strchr(line, '\n');
        size_t size = next ? (size_t)(next - line + 1) : strlen(line);
        if (size <= key_len || line[key_len] != '=' || memcmp(line, key, key_len)) {
            memcpy(output + used, line, size);
            used += size;
        }
        line += size;
    }
    const char *sep = used && output[used - 1] != '\n' ? "\n" : "";
    int rest = snprintf(output + used, sizeof(output) - used, "%s%s=%s\n", sep, key, value);
    if (rest < 0 || (size_t)rest > INI_LIMIT - used)
        return false;
    return write_ini(path, output, (DWORD)(used + rest));
}

void damage_read_values(const char *save_root, DamagePrefReader on_value, void *context)
{
    wchar_t path[MAX_PATH];
    char data[INI_LIMIT + 1];
    if (!override_path(path, save_root) || !read_ini(path, data))
        return;
    for (char *line = data; line && *line;) {
        char *next = strchr(line, '\n');
        if (next)
            *next++ = 0;
        char *eq = strchr(line, '=');
        if (eq) {
            *eq++ = 0;
            on_value(context, line, eq);
        }
        line = next;
    }
}
