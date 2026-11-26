/* Mock-backend test for Dell SetAttribute result parsing. No WMI, no hardware. */
#include <stddef.h>
#include <stdio.h>
#include <wchar.h>

#include "../src/backends/backend.h"
#include "../src/backends/result.h"

static DkmMethodResult g_result;

static bool mock_detect(void)
{
    return true;
}

static bool mock_set_charge_inhibit(bool inhibit)
{
    (void)inhibit;
    return dkm_method_succeeded(&g_result);
}

static const DknBackend mock_backend = {
    "Mock WMI", true, mock_detect, mock_set_charge_inhibit, NULL, NULL, NULL, NULL
};

static int failures = 0;

static void check(bool cond, const char *label)
{
    printf("  %-52s %s\n", label, cond ? "PASS" : "FAIL");
    if (!cond) {
        ++failures;
    }
}

static bool contains(const wchar_t *haystack, const wchar_t *needle)
{
    return wcsstr(haystack, needle) != NULL;
}

int main(void)
{
    wchar_t text[512];

    printf("Don't Kill Me - WMI result parsing harness\n");

    /* Status 0 + ReturnValue True: success, all three codes reported. */
    g_result.hresult = 0L;
    g_result.return_value = 1;
    g_result.has_return_value = true;
    g_result.status = 0L;
    g_result.has_status = true;
    check(dkm_method_succeeded(&g_result), "Status 0 + True succeeds");
    check(mock_backend.set_charge_inhibit(false), "mock backend accepts Status 0 + True");
    dkm_method_describe(&g_result, L"CustomChargeStop", text, 512);
    check(contains(text, L"HRESULT=0x0 (0)"), "HRESULT printed in hex and decimal");
    check(contains(text, L"ReturnValue=1 (0x1)"), "ReturnValue printed in hex and decimal");
    check(contains(text, L"Status=0x0 (0)"), "Status printed in hex and decimal");
    check(!contains(text, L"password"), "success does not mention a password");

    /* ReturnValue False is informational: Status 0 still means success. */
    g_result.return_value = 0;
    check(dkm_method_succeeded(&g_result), "Status 0 + False still succeeds");
    dkm_method_describe(&g_result, L"CustomChargeStop", text, 512);
    check(contains(text, L"ReturnValue=0 (0x0)"), "False ReturnValue reported as 0");

    /* Documented access-denied code gets the password hint. */
    g_result.status = DKM_STATUS_ACCESS_DENIED;
    g_result.return_value = 1;
    check(!dkm_method_succeeded(&g_result), "nonzero Status fails");
    check(!mock_backend.set_charge_inhibit(false), "mock backend rejects nonzero Status");
    dkm_method_describe(&g_result, L"CustomChargeStop", text, 512);
    check(contains(text, L"Status=0x3 (3)"), "failure prints Status 3 in both formats");
    check(contains(text, L"password"), "Status 3 mentions possible BIOS password");

    /* Any other failure: raw codes only, no misleading password message. */
    g_result.hresult = 0x80041008L;
    g_result.status = 2L;
    dkm_method_describe(&g_result, L"CustomChargeStart", text, 512);
    check(contains(text, L"HRESULT=0x80041008"), "failure prints HRESULT in hex");
    check(contains(text, L"Status=0x2 (2)"), "failure prints Status in hex and decimal");
    check(contains(text, L"unknown failure"), "unknown failure is labelled unknown");
    check(!contains(text, L"password"), "Status 2 does not mention a password");

    g_result.has_status = false;
    dkm_method_describe(&g_result, L"CustomChargeStart", text, 512);
    check(!dkm_method_succeeded(&g_result), "missing Status fails closed");
    check(contains(text, L"Status missing"), "missing Status is reported");

    printf("\nRESULT: %s (%d failure(s))\n", failures == 0 ? "PASS" : "FAIL", failures);
    return failures == 0 ? 0 : 1;
}
