#include "settings.h"

#include <stdio.h>
#include <string.h>
#include <windows.h>

static void append_name(char *buf, unsigned cap, const char *suffix)
{
    size_t len = strlen(buf);
    size_t i = 0;
    while (suffix[i] != '\0' && len + i + 1u < cap) {
        buf[len + i] = suffix[i];
        ++i;
    }
    buf[len + i] = '\0';
}

bool dkn_app_dir(char *out, unsigned cap)
{
    DWORD n = GetEnvironmentVariableA("APPDATA", out, cap);
    if (n == 0u || n >= cap) {
        return false;
    }
    append_name(out, cap, "\\DontKillMe");
    if (!CreateDirectoryA(out, NULL)) {
        DWORD err = GetLastError();
        if (err != ERROR_ALREADY_EXISTS) {
            return false;
        }
    }
    return true;
}

bool dkn_data_path(char *out, unsigned cap, const char *filename)
{
    if (!dkn_app_dir(out, cap)) {
        return false;
    }
    append_name(out, cap, "\\");
    append_name(out, cap, filename);
    return true;
}

void dkn_settings_load(DknSettings *s)
{
    char path[MAX_PATH];

    s->global_on = true;
    s->stop_enabled = true;
    s->stop_pct = 85;
    s->start_enabled = true;
    s->start_pct = 15;
    s->autostop_on = false;

    if (!dkn_data_path(path, sizeof(path), "config.ini")) {
        return;
    }

    s->global_on = GetPrivateProfileIntA("General", "GlobalOn", 1, path) != 0;
    s->stop_enabled = GetPrivateProfileIntA("LevelStop", "Enabled", 1, path) != 0;
    s->stop_pct = GetPrivateProfileIntA("LevelStop", "Percent", 85, path);
    s->start_enabled = GetPrivateProfileIntA("LevelStart", "Enabled", 1, path) != 0;
    s->start_pct = GetPrivateProfileIntA("LevelStart", "Percent", 15, path);
    s->autostop_on = GetPrivateProfileIntA("AutoStop", "Enabled", 0, path) != 0;

    dkn_settings_normalize(s);
}

void dkn_settings_save(const DknSettings *s)
{
    char path[MAX_PATH];
    char value[32];

    if (!dkn_data_path(path, sizeof(path), "config.ini")) {
        return;
    }

    (void)snprintf(value, sizeof(value), "%d", s->global_on ? 1 : 0);
    WritePrivateProfileStringA("General", "GlobalOn", value, path);

    (void)snprintf(value, sizeof(value), "%d", s->stop_enabled ? 1 : 0);
    WritePrivateProfileStringA("LevelStop", "Enabled", value, path);
    (void)snprintf(value, sizeof(value), "%d", s->stop_pct);
    WritePrivateProfileStringA("LevelStop", "Percent", value, path);

    (void)snprintf(value, sizeof(value), "%d", s->start_enabled ? 1 : 0);
    WritePrivateProfileStringA("LevelStart", "Enabled", value, path);
    (void)snprintf(value, sizeof(value), "%d", s->start_pct);
    WritePrivateProfileStringA("LevelStart", "Percent", value, path);

    (void)snprintf(value, sizeof(value), "%d", s->autostop_on ? 1 : 0);
    WritePrivateProfileStringA("AutoStop", "Enabled", value, path);
}
