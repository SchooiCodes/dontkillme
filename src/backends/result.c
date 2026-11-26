#include "result.h"

#include <stdio.h>
#include <wchar.h>

bool dkm_method_succeeded(const DkmMethodResult *r)
{
    return r != NULL && r->hresult >= 0L && r->has_status && r->status == 0L;
}

bool dkm_status_is_access_denied(long status)
{
    return status == DKM_STATUS_ACCESS_DENIED;
}

static void append_text(wchar_t *buf, unsigned cap, const wchar_t *text)
{
    size_t len = wcslen(buf);
    size_t i = 0;
    while (text[i] != L'\0' && len + i + 1u < cap) {
        buf[len + i] = text[i];
        ++i;
    }
    buf[len + i] = L'\0';
}

void dkm_method_describe(const DkmMethodResult *r, const wchar_t *attribute, wchar_t *out,
                         unsigned cap)
{
    if (r == NULL || out == NULL || cap == 0u) {
        return;
    }

    (void)_snwprintf(out, cap,
                     L"SetAttribute(%s): HRESULT=0x%lx (%ld) "
                     L"ReturnValue=%d (0x%x) Status=0x%lx (%ld)",
                     attribute, (unsigned long)r->hresult, r->hresult,
                     r->has_return_value ? r->return_value : -1,
                     r->has_return_value ? (unsigned)r->return_value : 0xFFFFFFFFu,
                     (unsigned long)r->status, r->status);

    if (!r->has_status) {
        append_text(out, cap, L"; Status missing");
    } else if (!dkm_method_succeeded(r)) {
        if (dkm_status_is_access_denied(r->status)) {
            append_text(out, cap,
                        L"; documented access-denied code: possible BIOS administrator "
                        L"password");
        } else {
            append_text(out, cap, L"; unknown failure (raw codes above)");
        }
    }
}
