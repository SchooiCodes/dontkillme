#ifndef DKN_SELFTEST_H
#define DKN_SELFTEST_H

#include <stdbool.h>
#include <wchar.h>

/* Headless equivalent of the tray menu actions; makes one real BIOS write. */
/* mode: NULL = restore at end, L"keep" = leave limit, L"globaloff" = restore via Global Off. */
int dkn_selftest(const wchar_t *mode);

#endif /* DKN_SELFTEST_H */
