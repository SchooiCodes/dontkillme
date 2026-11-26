/*
 * Dell charge control through the documented Dell BIOS WMI provider.
 *
 * Evidence and exact namespaces/methods are recorded in docs/backends.md.
 * Nothing in this file guesses an IOCTL, ACPI method or registry charge key.
 * The only registry access below reads the SMBIOS manufacturer for safety.
 */
#define COBJMACROS 1

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <windows.h>
#include <objbase.h>
#include <wbemidl.h>
#include <oleauto.h>

#include "backend.h"
#include "params.h"
#include "result.h"
#include "../settings.h"

/* Well-known WMI GUIDs (wbemuuid.h is not shipped by every MinGW install). */
static const GUID k_clsid_wbem_locator = {
    0x4590F811, 0x1D3A, 0x11D0, {0x89, 0x1F, 0x00, 0xAA, 0x00, 0x4B, 0x2E, 0x24}
};
static const GUID k_iid_iwbem_locator = {
    0xDC12A687, 0x737F, 0x11CF, {0x88, 0x4D, 0x00, 0xAA, 0x00, 0x4B, 0x2E, 0x24}
};

#define DKM_WBEM_NAMESPACE L"ROOT\\DCIM\\SYSMAN\\BIOSATTRIBUTES"
#define DKM_MODE_ATTR L"PrimaryBattChargeCfg"
#define DKM_START_ATTR L"CustomChargeStart"
#define DKM_STOP_ATTR L"CustomChargeStop"
#define DKM_INTERFACE_CLASS L"BIOSAttributeInterface"

/* Dell-documented ranges; the app's 20..100 rule is applied before these. */
#define DELL_START_MIN 50
#define DELL_START_MAX 95
#define DELL_STOP_MIN 55
#define DELL_STOP_MAX 100
#define DELL_MIN_GAP 5

typedef struct {
    IWbemLocator *locator;
    IWbemServices *services;
    bool com_init;
    long hr_coinit;
    long hr_create;
    long hr_connect;
    long hr_blanket;
} DkmWmi;

static void wmi_disconnect(DkmWmi *w);

typedef struct {
    bool saved;
    WCHAR mode[64];
    int start;
    int stop;
} DellBackup;

static int g_start = 15;
static int g_stop = 85;
static DkmMethodResult g_last_result;

typedef struct {
    char text[4096];
} DkmDiag;

static void diag_add(DkmDiag *d, const char *format, ...)
{
    va_list args;
    size_t len = strlen(d->text);
    int written;

    if (len + 1u >= sizeof(d->text)) {
        return;
    }
    va_start(args, format);
    written = vsnprintf(d->text + len, sizeof(d->text) - len, format, args);
    va_end(args);
    if (written < 0) {
        d->text[len] = '\0';
    }
}

static void diag_flush(const DkmDiag *d)
{
    printf("%s", d->text);
    fflush(stdout);
}

/* Diagnostics go to stdout so `2>&1` and plain stdout capture both work. */
static void report_error(const wchar_t *message)
{
    OutputDebugStringW(message);
    printf("Dell backend: %ls\n", message);
    fflush(stdout);
}

static bool is_dell_machine(void)
{
    HKEY key = NULL;
    WCHAR manufacturer[128] = {0};
    DWORD size = sizeof(manufacturer);
    bool result = false;

    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"HARDWARE\\DESCRIPTION\\System\\BIOS", 0,
                      KEY_READ, &key) != ERROR_SUCCESS) {
        return false;
    }
    if (RegQueryValueExW(key, L"SystemManufacturer", NULL, NULL, (BYTE *)manufacturer,
                         &size) == ERROR_SUCCESS) {
        result = _wcsicmp(manufacturer, L"Dell Inc.") == 0;
    }
    RegCloseKey(key);
    return result;
}

static bool wmi_connect(DkmWmi *w)
{
    BSTR ns;
    HRESULT hr;

    memset(w, 0, sizeof(*w));
    hr = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    w->hr_coinit = (long)hr;
    if (SUCCEEDED(hr)) {
        w->com_init = true;
    } else if (hr != RPC_E_CHANGED_MODE) {
        return false;
    }

    /* WbemLocator is registered as InprocServer32 (wbemprox.dll), not a local server. */
    hr = CoCreateInstance(&k_clsid_wbem_locator, NULL, CLSCTX_INPROC_SERVER,
                          &k_iid_iwbem_locator, (void **)&w->locator);
    w->hr_create = (long)hr;
    if (FAILED(hr) || w->locator == NULL) {
        wmi_disconnect(w);
        return false;
    }

    ns = SysAllocString(DKM_WBEM_NAMESPACE);
    if (ns == NULL) {
        wmi_disconnect(w);
        return false;
    }
    hr = IWbemLocator_ConnectServer(w->locator, ns, NULL, NULL, NULL, 0x80L, NULL, NULL,
                                    &w->services);
    w->hr_connect = (long)hr;
    SysFreeString(ns);
    if (FAILED(hr) || w->services == NULL) {
        wmi_disconnect(w);
        return false;
    }

    hr = CoSetProxyBlanket((IUnknown *)w->services, 10, 0, NULL, 3, 3, NULL, 0);
    w->hr_blanket = (long)hr;
    return true;
}

static void wmi_disconnect(DkmWmi *w)
{
    if (w->services != NULL) {
        IWbemServices_Release(w->services);
        w->services = NULL;
    }
    if (w->locator != NULL) {
        IWbemLocator_Release(w->locator);
        w->locator = NULL;
    }
    if (w->com_init) {
        CoUninitialize();
        w->com_init = false;
    }
}

static bool variant_to_text(VARIANT *v, wchar_t *out, unsigned cap)
{
    if (V_VT(v) == VT_BSTR && V_BSTR(v) != NULL) {
        (void)_snwprintf(out, cap, L"%s", V_BSTR(v));
        return true;
    }
    if (V_VT(v) == VT_I4) {
        (void)_snwprintf(out, cap, L"%ld", (long)V_I4(v));
        return true;
    }
    if (V_VT(v) == VT_UI4) {
        (void)_snwprintf(out, cap, L"%lu", (unsigned long)V_UI4(v));
        return true;
    }
    return false;
}

/* Read one BIOS attribute by trying both classes Dell publishes it under. */
static bool wmi_read_attr(DkmWmi *w, const wchar_t *name, wchar_t *value, unsigned cap,
                          int *lower, int *upper)
{
    static const wchar_t *const classes[] = {L"IntegerAttribute", L"EnumerationAttribute"};
    size_t i;

    if (lower != NULL) {
        *lower = 0;
    }
    if (upper != NULL) {
        *upper = 0;
    }

    for (i = 0u; i < sizeof(classes) / sizeof(classes[0]); ++i) {
        wchar_t query[160];
        BSTR language;
        BSTR query_bstr;
        IEnumWbemClassObject *enumerator = NULL;
        bool found = false;

        (void)_snwprintf(query, 160, L"SELECT * FROM %s", classes[i]);
        language = SysAllocString(L"WQL");
        query_bstr = SysAllocString(query);
        if (language == NULL || query_bstr == NULL) {
            if (language != NULL) {
                SysFreeString(language);
            }
            if (query_bstr != NULL) {
                SysFreeString(query_bstr);
            }
            return false;
        }

        if (SUCCEEDED(IWbemServices_ExecQuery(w->services, language, query_bstr,
                                              0x20L | 0x10L, NULL, &enumerator)) &&
            enumerator != NULL) {
            IWbemClassObject *object = NULL;
            ULONG returned = 0u;
            while (SUCCEEDED(IEnumWbemClassObject_Next(enumerator, 0xFFFFFFFFL, 1, &object,
                                                        &returned)) &&
                   object != NULL) {
                VARIANT v_name, v_value;
                VariantInit(&v_name);
                VariantInit(&v_value);
                if (SUCCEEDED(IWbemClassObject_Get(object, L"AttributeName", 0, &v_name,
                                                    NULL, NULL)) &&
                    V_VT(&v_name) == VT_BSTR && V_BSTR(&v_name) != NULL &&
                    wcscmp(V_BSTR(&v_name), name) == 0) {
                    if (SUCCEEDED(IWbemClassObject_Get(object, L"CurrentValue", 0, &v_value,
                                                        NULL, NULL)) &&
                        variant_to_text(&v_value, value, cap)) {
                        found = true;
                        if (lower != NULL || upper != NULL) {
                            VARIANT v_lower, v_upper;
                            VariantInit(&v_lower);
                            VariantInit(&v_upper);
                            if (lower != NULL &&
                                SUCCEEDED(IWbemClassObject_Get(object, L"LowerBound", 0,
                                                               &v_lower, NULL, NULL))) {
                                if (V_VT(&v_lower) == VT_I4) {
                                    *lower = (int)V_I4(&v_lower);
                                } else if (V_VT(&v_lower) == VT_UI4) {
                                    *lower = (int)V_UI4(&v_lower);
                                }
                            }
                            if (upper != NULL &&
                                SUCCEEDED(IWbemClassObject_Get(object, L"UpperBound", 0,
                                                               &v_upper, NULL, NULL))) {
                                if (V_VT(&v_upper) == VT_I4) {
                                    *upper = (int)V_I4(&v_upper);
                                } else if (V_VT(&v_upper) == VT_UI4) {
                                    *upper = (int)V_UI4(&v_upper);
                                }
                            }
                            VariantClear(&v_lower);
                            VariantClear(&v_upper);
                        }
                    }
                }
                VariantClear(&v_name);
                VariantClear(&v_value);
                IWbemClassObject_Release(object);
                object = NULL;
                if (found) {
                    break;
                }
            }
            IEnumWbemClassObject_Release(enumerator);
        }

        SysFreeString(language);
        SysFreeString(query_bstr);
        if (found) {
            return true;
        }
    }
    return false;
}

static bool wmi_has_set_method(DkmWmi *w)
{
    BSTR path = SysAllocString(DKM_INTERFACE_CLASS);
    IWbemClassObject *class_object = NULL;
    IWbemClassObject *in_signature = NULL;
    bool ok = false;

    if (path == NULL) {
        return false;
    }
    if (SUCCEEDED(IWbemServices_GetObject(w->services, path, 0, NULL, &class_object, NULL)) &&
        class_object != NULL) {
        ok = SUCCEEDED(IWbemClassObject_GetMethod(class_object, L"SetAttribute", 0,
                                                   &in_signature, NULL)) &&
             in_signature != NULL;
    }
    if (in_signature != NULL) {
        IWbemClassObject_Release(in_signature);
    }
    if (class_object != NULL) {
        IWbemClassObject_Release(class_object);
    }
    SysFreeString(path);
    return ok;
}

typedef struct {
    IWbemClassObject *object;
    DkmDiag *diag;
    const char **failed_step;
    char failed_label[64];
} DkmParamContext;

/* Build the VARIANT described by the spec and Put it into the method instance. */
static bool param_sink(void *ctx, const DkmParam *param)
{
    DkmParamContext *c = (DkmParamContext *)ctx;
    VARIANT v;
    HRESULT hr;

    VariantInit(&v);
    if (param->vt == VT_I4) {
        V_VT(&v) = VT_I4;
        V_I4(&v) = param->scalar;
    } else if (param->vt == VT_BSTR) {
        V_VT(&v) = VT_BSTR;
        V_BSTR(&v) = SysAllocString(param->text);
        if (V_BSTR(&v) == NULL) {
            return false;
        }
    } else if (param->vt == (VT_ARRAY | VT_UI1)) {
        SAFEARRAYBOUND bound;
        bound.lLbound = 0;
        bound.cElements = (ULONG)param->elements;
        V_VT(&v) = (unsigned short)(VT_ARRAY | VT_UI1);
        V_ARRAY(&v) = SafeArrayCreate(VT_UI1, 1, &bound);
        if (V_ARRAY(&v) == NULL) {
            return false;
        }
    } else {
        diag_add(c->diag, "Put(%ls): unsupported VARIANT type 0x%x\n", param->name,
                 (unsigned)param->vt);
        return false;
    }

    hr = IWbemClassObject_Put(c->object, param->name, 0, &v, (CIMTYPE)param->cim_type);
    diag_add(c->diag, "Put(%ls): vt=0x%x cim_type=0x%x HRESULT=0x%08lx (%ld)\n",
             param->name, (unsigned)param->vt, param->cim_type, (unsigned long)hr, (long)hr);

    /* A type mismatch on the handle can require the explicit array CIM type. */
    if (FAILED(hr) && hr == (HRESULT)0x80041005L && param->cim_type == 0u &&
        wcscmp(param->name, L"SecHandle") == 0) {
        CIMTYPE array_type = (CIMTYPE)(CIM_UINT8 | CIM_FLAG_ARRAY);
        hr = IWbemClassObject_Put(c->object, param->name, 0, &v, array_type);
        diag_add(c->diag,
                 "Put(SecHandle retry CIM_UINT8|CIM_FLAG_ARRAY): HRESULT=0x%08lx (%ld)\n",
                 (unsigned long)hr, (long)hr);
    }

    VariantClear(&v);
    if (FAILED(hr)) {
        (void)snprintf(c->failed_label, sizeof(c->failed_label), "Put(%ls)", param->name);
        *c->failed_step = c->failed_label;
        return false;
    }
    return true;
}

/* Invoke-CimMethod -InputObject in PowerShell executes on the *instance* path. */
static bool get_interface_instance_path(DkmWmi *w, BSTR *out_path, DkmDiag *diag)
{
    BSTR language = SysAllocString(L"WQL");
    BSTR query = SysAllocString(L"SELECT * FROM BIOSAttributeInterface");
    IEnumWbemClassObject *enumerator = NULL;
    IWbemClassObject *object = NULL;
    ULONG returned = 0u;
    VARIANT v_path;
    HRESULT hr;
    bool ok = false;

    VariantInit(&v_path);
    hr = IWbemServices_ExecQuery(w->services, language, query, 0x20L | 0x10L, NULL,
                                 &enumerator);
    diag_add(diag, "ExecQuery(BIOSAttributeInterface): HRESULT=0x%08lx (%ld)\n",
             (unsigned long)hr, (long)hr);
    if (FAILED(hr) || enumerator == NULL) {
        return false;
    }

    hr = IEnumWbemClassObject_Next(enumerator, 0xFFFFFFFFL, 1, &object, &returned);
    diag_add(diag, "Enum.Next(instance): HRESULT=0x%08lx (%ld) returned=%lu\n",
             (unsigned long)hr, (long)hr, (unsigned long)returned);
    if (FAILED(hr) || object == NULL || returned == 0u) {
        IEnumWbemClassObject_Release(enumerator);
        return false;
    }

    hr = IWbemClassObject_Get(object, L"__PATH", 0, &v_path, NULL, NULL);
    diag_add(diag, "Get(__PATH): HRESULT=0x%08lx (%ld)\n", (unsigned long)hr, (long)hr);
    if (SUCCEEDED(hr) && V_VT(&v_path) == VT_BSTR && V_BSTR(&v_path) != NULL) {
        *out_path = SysAllocString(V_BSTR(&v_path));
        ok = (*out_path != NULL);
    } else {
        diag_add(diag, "Get(__PATH) did not return a BSTR\n");
    }

    VariantClear(&v_path);
    IWbemClassObject_Release(object);
    IEnumWbemClassObject_Release(enumerator);
    if (language != NULL) {
        SysFreeString(language);
    }
    if (query != NULL) {
        SysFreeString(query);
    }
    return ok;
}

/* One SetAttribute call. Every step's HRESULT is printed on failure. */
static bool wmi_set_attr(DkmWmi *w, const wchar_t *name, const wchar_t *value)
{
    BSTR path = NULL;
    BSTR method_name = SysAllocString(L"SetAttribute");
    BSTR class_path = SysAllocString(DKM_INTERFACE_CLASS);
    IWbemClassObject *class_object = NULL;
    IWbemClassObject *in_signature = NULL;
    IWbemClassObject *in_params = NULL;
    IWbemClassObject *out_params = NULL;
    DkmMethodResult result;
    DkmDiag diag;
    VARIANT status;
    VARIANT v_return;
    wchar_t message[512];
    const char *failed_step = "initialization";
    HRESULT hr;
    bool ok = false;

    memset(&result, 0, sizeof(result));
    result.status = -1;
    memset(&diag, 0, sizeof(diag));

    if (method_name == NULL || class_path == NULL) {
        failed_step = "SysAllocString(method/class name)";
        goto cleanup;
    }

    if (!get_interface_instance_path(w, &path, &diag)) {
        failed_step = "instance __PATH query";
        goto cleanup;
    }

    hr = IWbemServices_GetObject(w->services, class_path, 0, NULL, &class_object, NULL);
    diag_add(&diag, "GetObject(BIOSAttributeInterface class): HRESULT=0x%08lx (%ld)\n",
             (unsigned long)hr, (long)hr);
    if (FAILED(hr) || class_object == NULL) {
        failed_step = "GetObject(class)";
        goto cleanup;
    }

    hr = IWbemClassObject_GetMethod(class_object, L"SetAttribute", 0, &in_signature, NULL);
    diag_add(&diag, "GetMethod(SetAttribute): HRESULT=0x%08lx (%ld)\n", (unsigned long)hr,
             (long)hr);
    if (FAILED(hr) || in_signature == NULL) {
        failed_step = "GetMethod(SetAttribute)";
        goto cleanup;
    }

    hr = IWbemClassObject_SpawnInstance(in_signature, 0, &in_params);
    diag_add(&diag, "SpawnInstance(in params): HRESULT=0x%08lx (%ld)\n", (unsigned long)hr,
             (long)hr);
    if (FAILED(hr) || in_params == NULL) {
        failed_step = "SpawnInstance";
        goto cleanup;
    }

    {
        DkmParamList params;
        DkmParamContext param_ctx;

        dkn_params_build(&params, name, value);
        param_ctx.object = in_params;
        param_ctx.diag = &diag;
        param_ctx.failed_step = &failed_step;
        param_ctx.failed_label[0] = '\0';
        if (!dkn_params_apply(&params, param_sink, &param_ctx)) {
            goto cleanup;
        }
    }

    hr = IWbemServices_ExecMethod(w->services, path, method_name, 0, NULL, in_params,
                                  &out_params, NULL);
    result.hresult = (long)hr;
    diag_add(&diag, "ExecMethod: HRESULT=0x%08lx (%ld)\n", (unsigned long)hr, (long)hr);
    if (FAILED(hr)) {
        failed_step = "ExecMethod";
    }

    if (out_params != NULL) {
        hr = IWbemClassObject_Get(out_params, L"Status", 0, &status, NULL, NULL);
        diag_add(&diag, "Get(Status): HRESULT=0x%08lx (%ld)\n", (unsigned long)hr, (long)hr);
        if (SUCCEEDED(hr)) {
            if (V_VT(&status) == VT_I4) {
                result.status = V_I4(&status);
                result.has_status = true;
            } else if (V_VT(&status) == VT_UI4) {
                result.status = (long)V_UI4(&status);
                result.has_status = true;
            }
        }
        VariantClear(&status);

        /* ReturnValue is a VT_BOOL, not an error code. */
        hr = IWbemClassObject_Get(out_params, L"ReturnValue", 0, &v_return, NULL, NULL);
        diag_add(&diag, "Get(ReturnValue): HRESULT=0x%08lx (%ld)\n", (unsigned long)hr,
                 (long)hr);
        if (SUCCEEDED(hr) && V_VT(&v_return) == VT_BOOL) {
            result.return_value = (V_BOOL(&v_return) != 0) ? 1 : 0;
            result.has_return_value = true;
        }
        VariantClear(&v_return);
    } else {
        diag_add(&diag, "ExecMethod returned no out-parameters\n");
    }

    ok = dkm_method_succeeded(&result);
    if (!ok) {
        failed_step = "result parsing";
    }

cleanup:
    if (out_params != NULL) {
        IWbemClassObject_Release(out_params);
    }
    if (in_params != NULL) {
        IWbemClassObject_Release(in_params);
    }
    if (in_signature != NULL) {
        IWbemClassObject_Release(in_signature);
    }
    if (class_object != NULL) {
        IWbemClassObject_Release(class_object);
    }
    SysFreeString(class_path);
    SysFreeString(method_name);
    if (path != NULL) {
        SysFreeString(path);
    }

    g_last_result = result;
    if (!ok) {
        dkm_method_describe(&result, name, message, 512);
        diag_add(&diag, "Target=%ls Value=%ls\n", name, value);
        diag_add(&diag, "RESULT: %ls\n", message);
        diag_add(&diag, "FAILED_STEP=%s\n", failed_step);
        diag_flush(&diag);
    }
    return ok;
}

static bool parse_percent(const wchar_t *text, int *out)
{
    wchar_t *end = NULL;
    long value;

    if (text == NULL || text[0] == L'\0') {
        return false;
    }
    value = wcstol(text, &end, 10);
    if (end == text || *end != L'\0' || value < 0 || value > 100) {
        return false;
    }
    *out = (int)value;
    return true;
}

static bool read_state_with(DkmWmi *w, DknChargeState *out)
{
    wchar_t mode[64] = {0};
    wchar_t start[32] = {0};
    wchar_t stop[32] = {0};

    memset(out, 0, sizeof(*out));
    if (!wmi_read_attr(w, DKM_MODE_ATTR, mode, 64, NULL, NULL) ||
        !wmi_read_attr(w, DKM_START_ATTR, start, 32, NULL, NULL) ||
        !wmi_read_attr(w, DKM_STOP_ATTR, stop, 32, NULL, NULL)) {
        return false;
    }
    (void)WideCharToMultiByte(CP_UTF8, 0, mode, -1, out->mode, sizeof(out->mode), NULL, NULL);
    return parse_percent(start, &out->start_pct) && parse_percent(stop, &out->stop_pct);
}

static bool dell_read_state(DknChargeState *out)
{
    DkmWmi w;
    bool ok;

    if (!wmi_connect(&w)) {
        return false;
    }
    ok = read_state_with(&w, out);
    wmi_disconnect(&w);
    return ok;
}

static bool dell_detect(void)
{
    DkmWmi w;
    DknChargeState state;
    bool ok;

    if (!is_dell_machine()) {
        return false;
    }
    if (!wmi_connect(&w)) {
        return false;
    }
    ok = wmi_has_set_method(&w) && read_state_with(&w, &state);
    wmi_disconnect(&w);
    return ok;
}

static bool load_backup(DellBackup *b)
{
    WCHAR path[MAX_PATH];
    WCHAR saved[16] = {0};
    WCHAR mode[64] = {0};

    memset(b, 0, sizeof(*b));
    if (!dkn_data_path(path, MAX_PATH, L"config.ini")) {
        return false;
    }
    (void)GetPrivateProfileStringW(L"DellBackup", L"Saved", L"0", saved, 16, path);
    if (wcscmp(saved, L"1") != 0) {
        return false;
    }
    (void)GetPrivateProfileStringW(L"DellBackup", L"Mode", L"Standard", mode, 64, path);
    b->saved = true;
    wcsncpy(b->mode, mode, 63);
    b->start = GetPrivateProfileIntW(L"DellBackup", L"Start", 50, path);
    b->stop = GetPrivateProfileIntW(L"DellBackup", L"Stop", 80, path);
    return true;
}

static void write_backup(const DellBackup *b)
{
    WCHAR path[MAX_PATH];
    WCHAR value[32];

    if (!dkn_data_path(path, MAX_PATH, L"config.ini")) {
        return;
    }
    (void)WritePrivateProfileStringW(L"DellBackup", L"Saved", L"1", path);
    (void)WritePrivateProfileStringW(L"DellBackup", L"Mode", b->mode, path);
    (void)_snwprintf(value, 32, L"%d", b->start);
    (void)WritePrivateProfileStringW(L"DellBackup", L"Start", value, path);
    (void)_snwprintf(value, 32, L"%d", b->stop);
    (void)WritePrivateProfileStringW(L"DellBackup", L"Stop", value, path);
}

/* Write thresholds in an order that never violates the 5% gap. */
static bool verify_state(DkmWmi *w, int expected_start, int expected_stop,
                         const wchar_t *expected_mode);

static bool write_and_verify(DkmWmi *w, const wchar_t *attribute, int value,
                             int expected_start, int expected_stop)
{
    WCHAR text[16];

    (void)_snwprintf(text, 16, L"%d", value);
    if (!wmi_set_attr(w, attribute, text)) {
        return false;
    }
    /* Fail loudly if firmware did not accept the written value. */
    return verify_state(w, expected_start, expected_stop, NULL);
}

static bool gap_is_valid(int start, int stop)
{
    if (stop - start >= 5 && start >= 20 && stop <= 100) {
        return true;
    }
    report_error(L"Refusing a write that would break the 5-point threshold gap");
    return false;
}

/* Keep stop-start >= 5 after every individual firmware write. */
static bool write_thresholds(DkmWmi *w, int old_start, int new_start, int old_stop, int new_stop)
{
    int current_start = old_start;
    int current_stop = old_stop;

    if (new_start <= old_start) {
        /* Raising the stop last: lowering start first keeps a safe gap. */
        if (new_start != old_start) {
            if (!gap_is_valid(new_start, current_stop) ||
                !write_and_verify(w, DKM_START_ATTR, new_start, new_start, current_stop)) {
                return false;
            }
            current_start = new_start;
        }
        if (new_stop != old_stop) {
            if (!gap_is_valid(current_start, new_stop) ||
                !write_and_verify(w, DKM_STOP_ATTR, new_stop, current_start, new_stop)) {
                return false;
            }
            current_stop = new_stop;
        }
    } else {
        /* Raising start first could close the gap: raise stop first instead. */
        if (new_stop != old_stop) {
            if (!gap_is_valid(current_start, new_stop) ||
                !write_and_verify(w, DKM_STOP_ATTR, new_stop, current_start, new_stop)) {
                return false;
            }
            current_stop = new_stop;
        }
        if (new_start != old_start) {
            if (!gap_is_valid(new_start, current_stop) ||
                !write_and_verify(w, DKM_START_ATTR, new_start, new_start, current_stop)) {
                return false;
            }
            current_start = new_start;
        }
    }
    (void)current_start;
    (void)current_stop;
    return true;
}

static bool verify_state(DkmWmi *w, int expected_start, int expected_stop,
                         const wchar_t *expected_mode)
{
    DknChargeState state;
    WCHAR mode_wide[64] = {0};

    if (!read_state_with(w, &state)) {
        report_error(L"Could not read back charge settings after write");
        return false;
    }
    if (state.start_pct != expected_start || state.stop_pct != expected_stop) {
        wchar_t message[192];
        (void)_snwprintf(message, 192,
                         L"Charge threshold read-back mismatch: got %d/%d, expected %d/%d",
                         state.start_pct, state.stop_pct, expected_start, expected_stop);
        report_error(message);
        return false;
    }
    if (expected_mode != NULL) {
        (void)MultiByteToWideChar(CP_UTF8, 0, state.mode, -1, mode_wide, 64);
        if (wcscmp(mode_wide, expected_mode) != 0) {
            wchar_t message[192];
            (void)_snwprintf(message, 192,
                             L"Charge mode read-back mismatch: got %s, expected %s", mode_wide,
                             expected_mode);
            report_error(message);
            return false;
        }
    }
    return true;
}

static void clamp_for_dell(int *start, int *stop)
{
    if (*start < DELL_START_MIN) {
        *start = DELL_START_MIN;
    }
    if (*start > DELL_START_MAX) {
        *start = DELL_START_MAX;
    }
    if (*stop < DELL_STOP_MIN) {
        *stop = DELL_STOP_MIN;
    }
    if (*stop > DELL_STOP_MAX) {
        *stop = DELL_STOP_MAX;
    }
    if (*stop - *start < DELL_MIN_GAP) {
        if (*start + DELL_MIN_GAP <= DELL_STOP_MAX) {
            *stop = *start + DELL_MIN_GAP;
        } else {
            *start = *stop - DELL_MIN_GAP;
        }
    }
}

/* Apply the stored thresholds and switch the BIOS into Custom mode. */
static bool apply_limits(void)
{
    DkmWmi w;
    DknChargeState current;
    DellBackup backup;
    int start = g_start;
    int stop = g_stop;
    bool ok;

    clamp_for_dell(&start, &stop);
    if (start < 20 || start > 100 || stop < 20 || stop > 100 || start >= stop) {
        report_error(L"Refusing invalid charge thresholds");
        return false;
    }
    if (!wmi_connect(&w)) {
        return false;
    }

    ok = read_state_with(&w, &current);
    if (ok) {
        memset(&backup, 0, sizeof(backup));
        if (!load_backup(&backup)) {
            WCHAR mode_wide[64] = {0};
            (void)MultiByteToWideChar(CP_UTF8, 0, current.mode, -1, mode_wide, 64);
            backup.saved = true;
            wcsncpy(backup.mode, mode_wide, 63);
            backup.start = current.start_pct;
            backup.stop = current.stop_pct;
            write_backup(&backup);
        }
        ok = write_thresholds(&w, current.start_pct, start, current.stop_pct, stop);
        /* Avoid a needless NVRAM write when the BIOS is already in Custom mode. */
        if (ok && strcmp(current.mode, "Custom") != 0) {
            ok = wmi_set_attr(&w, DKM_MODE_ATTR, L"Custom");
        }
        if (ok) {
            ok = verify_state(&w, start, stop, L"Custom");
        }
    }
    wmi_disconnect(&w);
    return ok;
}

static bool dell_set_thresholds(int stop_pct, int start_pct)
{
    /* Hard safety rule before Dell's own documented ranges are applied. */
    if (stop_pct < 20 || stop_pct > 100 || start_pct < 20 || start_pct > 100 ||
        start_pct >= stop_pct) {
        report_error(L"Refusing thresholds outside 20..100 or with start >= stop");
        return false;
    }
    g_start = start_pct;
    g_stop = stop_pct;
    return true;
}

static bool dell_restore_original(void)
{
    DkmWmi w;
    DellBackup backup;
    DknChargeState current;
    bool ok;

    if (!load_backup(&backup)) {
        return true;
    }
    clamp_for_dell(&backup.start, &backup.stop);
    if (!wmi_connect(&w)) {
        return false;
    }
    ok = read_state_with(&w, &current);
    if (ok) {
        WCHAR current_mode[64] = {0};
        (void)MultiByteToWideChar(CP_UTF8, 0, current.mode, -1, current_mode, 64);

        /* Already restored: a repeat is a true no-op, no NVRAM writes. */
        if (current.start_pct == backup.start && current.stop_pct == backup.stop &&
            wcscmp(current_mode, backup.mode) == 0) {
            wmi_disconnect(&w);
            return true;
        }
        ok = write_thresholds(&w, current.start_pct, backup.start, current.stop_pct,
                              backup.stop);
        if (ok && wcscmp(current_mode, backup.mode) != 0) {
            ok = wmi_set_attr(&w, DKM_MODE_ATTR, backup.mode);
        }
        if (ok) {
            ok = verify_state(&w, backup.start, backup.stop, backup.mode);
        }
    }
    wmi_disconnect(&w);
    /* Keep the backup: uninstall may need it after later test writes. */
    return ok;
}

static bool dell_set_charge_inhibit(bool inhibit)
{
    if (inhibit) {
        return apply_limits();
    }
    return dell_restore_original();
}

void dkn_dell_diagnose(char *out, unsigned cap)
{
    DkmWmi w;
    wchar_t mode[64] = {0};
    wchar_t start[32] = {0};
    wchar_t stop[32] = {0};
    bool connected;
    bool method;
    bool mode_ok = false;
    bool start_ok = false;
    bool stop_ok = false;
    HKEY key = NULL;
    WCHAR manufacturer[128] = {0};
    DWORD size = sizeof(manufacturer);

    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"HARDWARE\\DESCRIPTION\\System\\BIOS", 0,
                      KEY_READ, &key) == ERROR_SUCCESS) {
        (void)RegQueryValueExW(key, L"SystemManufacturer", NULL, NULL, (BYTE *)manufacturer,
                               &size);
        RegCloseKey(key);
    }

    connected = wmi_connect(&w);
    if (connected) {
        method = wmi_has_set_method(&w);
        mode_ok = wmi_read_attr(&w, DKM_MODE_ATTR, mode, 64, NULL, NULL);
        start_ok = wmi_read_attr(&w, DKM_START_ATTR, start, 32, NULL, NULL);
        stop_ok = wmi_read_attr(&w, DKM_STOP_ATTR, stop, 32, NULL, NULL);
        wmi_disconnect(&w);
    } else {
        method = false;
    }

    (void)snprintf(out, cap,
                   "manufacturer=[%ls] coinit=0x%lx create=0x%lx connect=0x%lx blanket=0x%lx "
                   "connected=%d set_method=%d mode=%d[%ls] start=%d[%ls] stop=%d[%ls]",
                   manufacturer, (unsigned long)w.hr_coinit, (unsigned long)w.hr_create,
                   (unsigned long)w.hr_connect, (unsigned long)w.hr_blanket,
                   connected ? 1 : 0, method ? 1 : 0, mode_ok ? 1 : 0, mode, start_ok ? 1 : 0,
                   start, stop_ok ? 1 : 0, stop);
}

static bool dell_last_codes(char *buf, unsigned cap)
{
    (void)snprintf(buf, cap,
                   "HRESULT=0x%08lx (%ld) ReturnValue=%d Status=0x%08lx (%ld)",
                   (unsigned long)g_last_result.hresult, g_last_result.hresult,
                   g_last_result.return_value, (unsigned long)g_last_result.status,
                   g_last_result.status);
    return true;
}

const DknBackend dkn_dell_wmi_backend = {
    "Dell WMI (BIOS attributes)",
    true,
    dell_detect,
    dell_set_charge_inhibit,
    dell_set_thresholds,
    dell_restore_original,
    dell_read_state,
    dell_last_codes
};
