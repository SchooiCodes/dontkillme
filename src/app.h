#ifndef DKN_APP_H
#define DKN_APP_H

#include <windows.h>
#include <shellapi.h>

#include "model.h"

typedef struct App {
    HINSTANCE hinst;
    HWND hwnd;
    NOTIFYICONDATA nid;
    HANDLE single_instance;
    DknSettings settings;
} App;

#endif /* DKN_APP_H */
