#include "selftest.h"

#include <stdio.h>
#include <string.h>

#include "backends/controller.h"
#include "model.h"
#include "restore_policy.h"
#include "settings.h"

static int failures = 0;

static void check(bool cond, const char *label)
{
    printf("  %-44s %s\n", label, cond ? "PASS" : "FAIL");
    if (!cond) {
        ++failures;
    }
}

typedef enum {
    FIELD_GLOBAL,
    FIELD_STOP,
    FIELD_START,
    FIELD_AUTO
} DkmField;

static bool get_field(const DknSettings *s, DkmField field)
{
    switch (field) {
    case FIELD_GLOBAL: return s->global_on;
    case FIELD_STOP: return s->stop_enabled;
    case FIELD_START: return s->start_enabled;
    default: return s->autostop_on;
    }
}

static bool *field_ptr(DknSettings *s, DkmField field)
{
    switch (field) {
    case FIELD_GLOBAL: return &s->global_on;
    case FIELD_STOP: return &s->stop_enabled;
    case FIELD_START: return &s->start_enabled;
    default: return &s->autostop_on;
    }
}

/* Mirror a tray toggle: change, persist, reload, verify. */
static bool toggle_and_verify(DknSettings *s, DkmField field)
{
    DknSettings reloaded;
    bool *current = field_ptr(s, field);

    *current = !*current;
    dkn_settings_save(s);
    memset(&reloaded, 0, sizeof(reloaded));
    dkn_settings_load(&reloaded);
    return get_field(&reloaded, field) == *current;
}

int dkn_selftest(const wchar_t *mode)
{
    DknSettings original;
    DknSettings s;
    DknController *controller;
    DknChargeState state;
    bool keep_limit = mode != NULL && wcscmp(mode, L"keep") == 0;
    bool global_off = mode != NULL && wcscmp(mode, L"globaloff") == 0;
    bool migrate = mode != NULL && wcscmp(mode, L"migrate") == 0;

    printf("Don't Kill Me -- headless tray selftest\n");
    dkn_settings_load(&original);
    s = original;
    controller = dkn_controller_create();
    if (controller == NULL) {
        printf("Controller unavailable\n");
        return 1;
    }

    if (migrate) {
        DknSettings old_config = original;

        old_config.start_pct = 15;
        old_config.stop_pct = 85;
        dkn_settings_save(&old_config);
        memset(&s, 0, sizeof(s));
        dkn_settings_load(&s);
        check(s.start_pct == 15, "old config loaded LevelStart=15");
        check(dkn_settings_migrate_for_backend(&s, dkn_controller_supported(controller)),
              "old config migrated for Dell backend");
        check(s.start_pct == 70 && s.stop_pct == 85, "migrated pair is 70/85");
        dkn_settings_save(&s);

        if (!dkn_controller_supported(controller)) {
            check(false, "Dell backend active for migration test");
            dkn_settings_save(&original);
            dkn_controller_destroy(controller);
            return 1;
        }
        check(dkn_controller_set_thresholds(controller, s.stop_pct, s.start_pct),
              "normalized thresholds accepted");
        check(dkn_controller_set_charge_enabled(controller, false), "migrated write succeeded");
        if (dkn_controller_read_state(controller, &state)) {
            printf("  BIOS after migration: mode=%s start=%d stop=%d\n", state.mode,
                   state.start_pct, state.stop_pct);
            check(state.start_pct == 70 && state.stop_pct == 85, "BIOS holds valid 70/85");
        }
        dkn_settings_save(&s); /* leave the migrated, valid config in place */
        printf("RESULT: %s (%d failure(s))\n", failures == 0 ? "PASS" : "FAIL", failures);
        dkn_controller_destroy(controller);
        return failures == 0 ? 0 : 1;
    }

    check(toggle_and_verify(&s, FIELD_GLOBAL), "Global On toggle persists");
    check(!s.global_on, "Global Off reached");
    check(toggle_and_verify(&s, FIELD_GLOBAL), "Global On toggle persists (back on)");
    check(s.global_on, "Global On restored");

    check(toggle_and_verify(&s, FIELD_STOP), "Level Stop toggle persists");
    check(toggle_and_verify(&s, FIELD_START), "Level Start toggle persists");
    check(toggle_and_verify(&s, FIELD_AUTO), "Auto Stop toggle persists");

    /* Level Stop 85 with a valid Dell start threshold. */
    s.stop_enabled = true;
    s.start_enabled = true;
    s.stop_pct = 85;
    s.start_pct = 70;
    dkn_settings_normalize(&s);
    dkn_settings_save(&s);

    if (!dkn_controller_supported(controller)) {
        check(false, "Dell backend active");
        dkn_controller_destroy(controller);
        dkn_settings_save(&original);
        return 1;
    }
    check(true, "Dell backend active");

    check(dkn_controller_set_thresholds(controller, 85, 70), "thresholds accepted");
    check(dkn_controller_set_charge_enabled(controller, false), "Level Stop 85 wrote BIOS");
    if (dkn_controller_read_state(controller, &state)) {
        printf("  BIOS after Level Stop 85: mode=%s start=%d stop=%d\n", state.mode,
               state.start_pct, state.stop_pct);
        check(state.start_pct == 70 && state.stop_pct == 85, "read-back matches 70/85");
    } else {
        check(false, "read-back after write");
    }

    if (global_off) {
        DknRestorePolicy policy;
        s.global_on = false;
        dkn_settings_save(&s);
        dkn_restore_policy_init(&policy, true);
        check(dkn_restore_policy_should_restore(&policy, false, false),
              "Global Off triggers restore");
        check(dkn_controller_restore(controller), "Global Off restored BIOS");
        s.global_on = original.global_on;
        dkn_settings_save(&s);
    } else if (!keep_limit) {
        check(dkn_controller_restore(controller), "restore after selftest");
    } else {
        printf("  %-44s %s\n", "restore after selftest", "SKIPPED (keep mode)");
    }
    dkn_settings_save(&original);

    printf("RESULT: %s (%d failure(s))\n", failures == 0 ? "PASS" : "FAIL", failures);
    dkn_controller_destroy(controller);
    return failures == 0 ? 0 : 1;
}
