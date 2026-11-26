/* Testable description of the SetAttribute input parameters. */
#ifndef DKN_PARAMS_H
#define DKN_PARAMS_H

#include <stdbool.h>
#include <wchar.h>

#define DKM_PARAM_COUNT 5

typedef struct {
    const wchar_t *name;
    unsigned short vt;    /* VT_I4, VT_BSTR or VT_ARRAY|VT_UI1 */
    long scalar;
    const wchar_t *text;  /* BSTR source */
    int elements;         /* SAFEARRAY element count */
    unsigned cim_type;    /* 0 = let WMI infer the CIM type */
} DkmParam;

typedef struct {
    DkmParam items[DKM_PARAM_COUNT];
    int count;
} DkmParamList;

/* A sink receives the chosen types; production uses WMI, tests use a mock. */
typedef bool (*DkmParamSink)(void *ctx, const DkmParam *param);

void dkn_params_build(DkmParamList *out, const wchar_t *name, const wchar_t *value);
bool dkn_params_apply(const DkmParamList *list, DkmParamSink sink, void *ctx);

#endif /* DKN_PARAMS_H */
