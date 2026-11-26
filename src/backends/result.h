/* Hardware-free parsing of Dell SetAttribute out-parameters. */
#ifndef DKN_RESULT_H
#define DKN_RESULT_H

#include <stdbool.h>
#include <wchar.h>

/* Documented in docs/backends.md: 3 = access denied. */
#define DKM_STATUS_ACCESS_DENIED 3

typedef struct {
    long hresult;          /* HRESULT from ExecMethod */
    int return_value;      /* 1 = VARIANT_TRUE, 0 = VARIANT_FALSE */
    bool has_return_value;
    long status;           /* Status out-parameter */
    bool has_status;
} DkmMethodResult;

/* Status 0 with a successful HRESULT means success; ReturnValue is informational. */
bool dkm_method_succeeded(const DkmMethodResult *r);
bool dkm_status_is_access_denied(long status);

/* Always prints HRESULT, ReturnValue and Status in hex and decimal, when present. */
void dkm_method_describe(const DkmMethodResult *r, const wchar_t *attribute, wchar_t *out,
                         unsigned cap);

#endif /* DKN_RESULT_H */
