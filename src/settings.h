#ifndef DKN_SETTINGS_H
#define DKN_SETTINGS_H

#include "model.h"

/* Load %APPDATA%\DontKillMe\config.ini, applying defaults and normalizing. */
void dkn_settings_load(DknSettings *s);

/* Persist current settings; creates the app data directory if needed. */
void dkn_settings_save(const DknSettings *s);

/* Build the application data directory and a file path inside it. */
bool dkn_app_dir(char *out, unsigned cap);
bool dkn_data_path(char *out, unsigned cap, const char *filename);

#endif /* DKN_SETTINGS_H */
