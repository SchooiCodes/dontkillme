#ifndef DKN_SETTINGS_H
#define DKN_SETTINGS_H

#include <windows.h>

#include "model.h"

/* Load %APPDATA%\DontKillMe\config.ini, applying defaults and normalizing. */
void dkn_settings_load(DknSettings *s);

/* Persist current settings; creates the app data directory if needed. */
void dkn_settings_save(const DknSettings *s);

/* Repair an older config (e.g. LevelStart=15) for the selected backend. */
bool dkn_settings_migrate_for_backend(DknSettings *s, bool dell_backend);

/* True when the original BIOS limit is saved in config.ini ([DellBackup]). */
bool dkn_settings_has_backup(void);

/* Build the application data directory and a file path inside it. */
bool dkn_app_dir(WCHAR *out, unsigned cap);
bool dkn_data_path(WCHAR *out, unsigned cap, const WCHAR *filename);

#endif /* DKN_SETTINGS_H */
