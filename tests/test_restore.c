/* Hardware-free simulation of the restore-on-Off / restore-on-exit path. */
#include <stddef.h>
#include <stdio.h>

#include "../src/backends/backend.h"
#include "../src/backends/controller.h"
#include "../src/restore_policy.h"

static int restore_calls = 0;

static bool mock_detect(void)
{
    return true;
}

static bool mock_inhibit(bool inhibit)
{
    (void)inhibit;
    return true;
}

static bool mock_restore(void)
{
    ++restore_calls;
    return true;
}

static const DknBackend mock_backend = {
    "Mock Dell", true, mock_detect, mock_inhibit, NULL, mock_restore, NULL, NULL
};

static int failures = 0;

static void check(bool cond, const char *label)
{
    printf("  %-46s %s\n", label, cond ? "PASS" : "FAIL");
    if (!cond) {
        ++failures;
    }
}

int main(void)
{
    DknRestorePolicy policy;
    DknController *controller = dkn_controller_create_with_backend(&mock_backend);

    printf("Don't Kill Me - restore-on-exit harness\n");
    if (controller == NULL) {
        check(false, "controller created with mock backend");
        return 1;
    }

    dkn_restore_policy_init(&policy, true);
    check(!dkn_restore_policy_should_restore(&policy, true, false), "ON: no restore");

    check(dkn_restore_policy_should_restore(&policy, false, false), "Global Off: restore once");
    check(dkn_controller_restore(controller), "controller restore reports success");
    check(restore_calls == 1, "mock backend restore called exactly once");
    check(!dkn_restore_policy_should_restore(&policy, false, false),
          "still Off: no duplicate restore");

    check(!dkn_restore_policy_should_restore(&policy, true, false),
          "transition to ON: no restore");
    check(!dkn_restore_policy_should_restore(&policy, true, false), "ON again: no restore");
    check(dkn_restore_policy_should_restore(&policy, false, false), "second Off: restore again");
    check(!dkn_restore_policy_should_restore(&policy, false, false),
          "second Off repeated: no duplicate restore");

    check(!dkn_restore_policy_on_exit(false), "default exit: no restore (option off)");
    check(dkn_restore_policy_on_exit(true), "opted-in exit: restore");
    check(dkn_restore_policy_on_exit_changed(true), "changed run restores on exit");
    check(!dkn_restore_policy_on_exit_changed(false), "unchanged run keeps BIOS");
    check(restore_calls == 1, "exit decisions do not call the mock directly");

    dkn_controller_destroy(controller);
    printf("\nRESULT: %s (%d failure(s))\n", failures == 0 ? "PASS" : "FAIL", failures);
    return failures == 0 ? 0 : 1;
}
