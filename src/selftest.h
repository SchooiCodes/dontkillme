#ifndef DKN_SELFTEST_H
#define DKN_SELFTEST_H

#include <stdbool.h>

/* Headless equivalent of the tray menu actions; makes one real BIOS write. */
/* keep=true leaves the test limit in place for an independent oracle read. */
int dkn_selftest(bool keep_limit);

#endif /* DKN_SELFTEST_H */
