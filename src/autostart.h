/* Optional logon task via Task Scheduler; off by default. */
#ifndef DKN_AUTOSTART_H
#define DKN_AUTOSTART_H

#include <stdbool.h>
#include <windows.h>

bool dkn_autostart_is_enabled(void);
bool dkn_autostart_set(bool enable);

#endif /* DKN_AUTOSTART_H */
