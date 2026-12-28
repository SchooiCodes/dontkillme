/* Round-trip test for config.ini persistence and percentage normalization. */
#include <stdio.h>
#include <string.h>
#include <windows.h>

#include "../src/model.h"
#include "../src/settings.h"

static int check(bool cond, const char *label)
{
    printf("  %-34s %s\n", label, cond ? "PASS" : "FAIL");
    return cond ? 0 : 1;
}

int main(void)
{
    DknSettings original;
    DknSettings a;
    DknSettings b;
    int failures = 0;

    WCHAR dir[MAX_PATH];
    WCHAR path[MAX_PATH];

    printf("Settings persistence test\n");

    /* Never touch the real config: it also holds the saved BIOS originals. */
    if (GetTempPathW(MAX_PATH, path) == 0u) {
        return 1;
    }
    (void)_snwprintf(dir, MAX_PATH, L"%sdknset_%lu", path, (unsigned long)GetCurrentProcessId());
    if (!CreateDirectoryW(dir, NULL) || !SetEnvironmentVariableW(L"APPDATA", dir)) {
        printf("cannot create a temporary APPDATA\n");
        return 1;
    }

    dkn_settings_load(&original);
    a = original;
    a.global_on = false;
    a.stop_enabled = false;
    a.stop_pct = 90;
    a.start_enabled = false;
    a.start_pct = 25;
    a.autostop_on = true;
    a.restore_on_exit = true;
    dkn_settings_save(&a);

    memset(&b, 0, sizeof(b));
    dkn_settings_load(&b);

    failures += check(b.global_on == false, "global_on persisted");
    failures += check(b.stop_enabled == false, "stop_enabled persisted");
    failures += check(b.stop_pct == 90, "stop_pct persisted");
    failures += check(b.start_enabled == false, "start_enabled persisted");
    failures += check(b.start_pct == 25, "start_pct persisted");
    failures += check(b.autostop_on == true, "autostop_on persisted");
    failures += check(b.restore_on_exit == true, "restore_on_exit persisted");

    /* Invalid ordering must be repaired on load: Y < X. */
    b.stop_pct = 50;
    b.start_pct = 95;
    dkn_settings_normalize(&b);
    failures += check(b.start_pct < b.stop_pct, "start_pct forced below stop_pct");
    failures += check(b.start_pct == 49, "start_pct clamped to 49");

    /* Old config with LevelStart=15 must be migrated for the Dell backend. */
    b.start_pct = 15;
    b.stop_pct = 85;
    failures += check(dkn_settings_migrate_for_backend(&b, true), "Dell migration reports a change");
    failures += check(b.start_pct == 70 && b.stop_pct == 85, "LevelStart 15 migrates to 70");

    failures += check(!dkn_settings_has_backup(), "no BIOS backup in a fresh config");
    (void)dkn_data_path(path, MAX_PATH, L"config.ini");
    (void)WritePrivateProfileStringW(L"DellBackup", L"Saved", L"1", path);
    failures += check(dkn_settings_has_backup(), "saved BIOS backup is detected");

    (void)DeleteFileW(path);
    (void)dkn_app_dir(path, MAX_PATH);
    (void)RemoveDirectoryW(path);
    (void)RemoveDirectoryW(dir);

    printf("RESULT: %s (%d failure(s))\n", failures == 0 ? "PASS" : "FAIL", failures);
    return failures == 0 ? 0 : 1;
}
