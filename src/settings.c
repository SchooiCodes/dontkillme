#include "settings.h"

#include "thresholds.h"

#include <stdio.h>
#include <wchar.h>
#include <windows.h>

static void append_name(WCHAR *buf, unsigned cap, const WCHAR *suffix)
{
    size_t len = wcslen(buf);
    size_t i = 0;
    while (suffix[i] != L'\0' && len + i + 1u < cap) {
        buf[len + i] = suffix[i];
        ++i;
    }
    buf[len + i] = L'\0';
}

bool dkn_app_dir(WCHAR *out, unsigned cap)
{
    DWORD n = GetEnvironmentVariableW(L"APPDATA", out, cap);
    if (n == 0u || n >= cap) {
        return false;
    }
    append_name(out, cap, L"\\DontKillMe");
    if (!CreateDirectoryW(out, NULL)) {
        DWORD err = GetLastError();
        if (err != ERROR_ALREADY_EXISTS) {
            return false;
        }
    }
    return true;
}

bool dkn_data_path(WCHAR *out, unsigned cap, const WCHAR *filename)
{
    if (!dkn_app_dir(out, cap)) {
        return false;
    }
    append_name(out, cap, L"\\");
    append_name(out, cap, filename);
    return true;
}

void dkn_settings_load(DknSettings *s)
{
    WCHAR path[MAX_PATH];

    s->global_on = true;
    s->stop_enabled = true;
    s->stop_pct = 85;
    s->start_enabled = true;
    s->start_pct = 70;
    s->autostop_on = false;
    s->restore_on_exit = false;

    if (!dkn_data_path(path, MAX_PATH, L"config.ini")) {
        return;
    }

    s->global_on = GetPrivateProfileIntW(L"General", L"GlobalOn", 1, path) != 0;
    s->stop_enabled = GetPrivateProfileIntW(L"LevelStop", L"Enabled", 1, path) != 0;
    s->stop_pct = GetPrivateProfileIntW(L"LevelStop", L"Percent", 85, path);
    s->start_enabled = GetPrivateProfileIntW(L"LevelStart", L"Enabled", 1, path) != 0;
    s->start_pct = GetPrivateProfileIntW(L"LevelStart", L"Percent", 70, path);
    s->autostop_on = GetPrivateProfileIntW(L"AutoStop", L"Enabled", 0, path) != 0;
    s->restore_on_exit = GetPrivateProfileIntW(L"General", L"RestoreOnExit", 0, path) != 0;

    dkn_settings_normalize(s);
}

void dkn_settings_save(const DknSettings *s)
{
    WCHAR path[MAX_PATH];
    WCHAR value[32];

    if (!dkn_data_path(path, MAX_PATH, L"config.ini")) {
        return;
    }

    (void)_snwprintf(value, 32, L"%d", s->global_on ? 1 : 0);
    WritePrivateProfileStringW(L"General", L"GlobalOn", value, path);
    (void)_snwprintf(value, 32, L"%d", s->restore_on_exit ? 1 : 0);
    WritePrivateProfileStringW(L"General", L"RestoreOnExit", value, path);

    (void)_snwprintf(value, 32, L"%d", s->stop_enabled ? 1 : 0);
    WritePrivateProfileStringW(L"LevelStop", L"Enabled", value, path);
    (void)_snwprintf(value, 32, L"%d", s->stop_pct);
    WritePrivateProfileStringW(L"LevelStop", L"Percent", value, path);

    (void)_snwprintf(value, 32, L"%d", s->start_enabled ? 1 : 0);
    WritePrivateProfileStringW(L"LevelStart", L"Enabled", value, path);
    (void)_snwprintf(value, 32, L"%d", s->start_pct);
    WritePrivateProfileStringW(L"LevelStart", L"Percent", value, path);

    (void)_snwprintf(value, 32, L"%d", s->autostop_on ? 1 : 0);
    WritePrivateProfileStringW(L"AutoStop", L"Enabled", value, path);
}

bool dkn_settings_has_backup(void)
{
    WCHAR path[MAX_PATH];

    return dkn_data_path(path, MAX_PATH, L"config.ini") &&
           GetPrivateProfileIntW(L"DellBackup", L"Saved", 0, path) == 1;
}

bool dkn_settings_migrate_for_backend(DknSettings *s, bool dell_backend)
{
    int old_start = s->start_pct;
    int old_stop = s->stop_pct;
    DknThresholdPair pair;

    if (!dell_backend) {
        return false;
    }

    /* Older configs used LevelStart=15, which Dell firmware rejects. */
    if (s->start_pct < DELL_START_MIN) {
        s->start_pct = 70;
    }
    pair = dkn_thresholds_for_backend(true, s->start_pct, s->stop_pct);
    s->start_pct = pair.start;
    s->stop_pct = pair.stop;
    dkn_settings_normalize(s);
    return s->start_pct != old_start || s->stop_pct != old_stop;
}
