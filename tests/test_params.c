/* Mock sink: verify the VARIANT types chosen for every SetAttribute parameter. */
#include <stdio.h>
#include <string.h>
#include <wchar.h>
#include <windows.h>
#include <oaidl.h>

#include "../src/backends/params.h"

typedef struct {
    wchar_t names[DKM_PARAM_COUNT][64];
    unsigned short vts[DKM_PARAM_COUNT];
    long scalars[DKM_PARAM_COUNT];
    int elements[DKM_PARAM_COUNT];
    unsigned cims[DKM_PARAM_COUNT];
    const wchar_t *texts[DKM_PARAM_COUNT];
    int count;
} MockContext;

static bool mock_sink(void *ctx, const DkmParam *param)
{
    MockContext *mock = (MockContext *)ctx;
    int i = mock->count;

    if (i >= DKM_PARAM_COUNT) {
        return false;
    }
    (void)wcsncpy(mock->names[i], param->name, 63);
    mock->vts[i] = param->vt;
    mock->scalars[i] = param->scalar;
    mock->elements[i] = param->elements;
    mock->cims[i] = param->cim_type;
    mock->texts[i] = param->text;
    ++mock->count;
    return true;
}

static bool fail_on_second_sink(void *ctx, const DkmParam *param)
{
    MockContext *mock = (MockContext *)ctx;
    (void)param;
    return ++mock->count < 2;
}

static int failures = 0;

static void check(bool cond, const char *label)
{
    printf("  %-54s %s\n", label, cond ? "PASS" : "FAIL");
    if (!cond) {
        ++failures;
    }
}

int main(void)
{
    DkmParamList params;
    MockContext mock;

    printf("Don't Kill Me - SetAttribute parameter type harness\n");
    memset(&mock, 0, sizeof(mock));
    dkn_params_build(&params, L"CustomChargeStop", L"80");

    check(params.count == DKM_PARAM_COUNT, "five parameters are described");
    check(dkn_params_apply(&params, mock_sink, &mock), "all parameters applied to mock");
    check(mock.count == DKM_PARAM_COUNT, "mock sink called five times");

    check(wcscmp(mock.names[0], L"SecType") == 0 && mock.vts[0] == VT_I4 &&
              mock.scalars[0] == 0 && mock.cims[0] == 0,
          "SecType is VT_I4 zero with inferred CIM type");
    check(wcscmp(mock.names[1], L"SecHndCount") == 0 && mock.vts[1] == VT_I4 &&
              mock.scalars[1] == 0 && mock.cims[1] == 0,
          "SecHndCount is VT_I4 zero with inferred CIM type");
    check(wcscmp(mock.names[2], L"SecHandle") == 0 &&
              mock.vts[2] == (VT_ARRAY | VT_UI1) && mock.elements[2] == 0 &&
              mock.cims[2] == 0,
          "SecHandle is empty VT_ARRAY|VT_UI1 SAFEARRAY");
    check(wcscmp(mock.names[3], L"AttributeName") == 0 && mock.vts[3] == VT_BSTR &&
              mock.texts[3] != NULL && wcscmp(mock.texts[3], L"CustomChargeStop") == 0,
          "AttributeName is VT_BSTR");
    check(wcscmp(mock.names[4], L"AttributeValue") == 0 && mock.vts[4] == VT_BSTR &&
              mock.texts[4] != NULL && wcscmp(mock.texts[4], L"80") == 0,
          "AttributeValue is VT_BSTR string");

    check(mock.vts[0] != VT_UI4 && mock.vts[1] != VT_UI4, "no VT_UI4 parameters remain");
    check(mock.vts[2] != VT_EMPTY && mock.vts[2] != VT_NULL,
          "handle is neither VT_EMPTY nor VT_NULL");

    memset(&mock, 0, sizeof(mock));
    check(!dkn_params_apply(&params, fail_on_second_sink, &mock),
          "sink failure stops parameter application");

    printf("\nRESULT: %s (%d failure(s))\n", failures == 0 ? "PASS" : "FAIL", failures);
    return failures == 0 ? 0 : 1;
}
