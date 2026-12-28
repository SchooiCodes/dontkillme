#ifndef DKN_TRAY_H
#define DKN_TRAY_H

#include <stdbool.h>
#include <wchar.h>

struct App;

#define DKN_TRAY_CLASS L"DontKillMe_TrayWindow"

bool dkn_tray_init(void *hinst, struct App *app);
void dkn_tray_cleanup(struct App *app);
void dkn_tray_update_tip(struct App *app);
void dkn_tray_balloon(struct App *app, const wchar_t *title, const wchar_t *text);

#endif /* DKN_TRAY_H */
