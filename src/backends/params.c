#include "params.h"

#include <string.h>
#include <windows.h>
#include <oaidl.h>

void dkn_params_build(DkmParamList *out, const wchar_t *name, const wchar_t *value)
{
    memset(out, 0, sizeof(*out));
    out->count = DKM_PARAM_COUNT;

    /* Dell's method declares uint32, but WMI accepts VT_I4 with inferred CIM type. */
    out->items[0].name = L"SecType";
    out->items[0].vt = (unsigned short)VT_I4;
    out->items[0].scalar = 0;
    out->items[0].cim_type = 0;

    out->items[1].name = L"SecHndCount";
    out->items[1].vt = (unsigned short)VT_I4;
    out->items[1].scalar = 0;
    out->items[1].cim_type = 0;

    /* Empty UInt8 SAFEARRAY - never VT_NULL or VT_EMPTY. */
    out->items[2].name = L"SecHandle";
    out->items[2].vt = (unsigned short)(VT_ARRAY | VT_UI1);
    out->items[2].elements = 0;
    out->items[2].cim_type = 0;

    out->items[3].name = L"AttributeName";
    out->items[3].vt = (unsigned short)VT_BSTR;
    out->items[3].text = name;
    out->items[3].cim_type = 0;

    out->items[4].name = L"AttributeValue";
    out->items[4].vt = (unsigned short)VT_BSTR;
    out->items[4].text = value;
    out->items[4].cim_type = 0;
}

bool dkn_params_apply(const DkmParamList *list, DkmParamSink sink, void *ctx)
{
    int i;

    if (sink == NULL) {
        return false;
    }
    for (i = 0; i < list->count; ++i) {
        if (!sink(ctx, &list->items[i])) {
            return false;
        }
    }
    return true;
}
