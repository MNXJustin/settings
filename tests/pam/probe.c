// SPDX-License-Identifier: GPL-3.0-or-later
// A PAM module for tests only: sits where pam_kwallet5 sits (after the PIN
// module) and writes what PAM_AUTHTOK holds there to record=FILE ("-" when
// nothing). Never installed.
#define PAM_SM_AUTH
#include <security/pam_modules.h>

#include <stdio.h>
#include <string.h>

PAM_EXTERN int pam_sm_authenticate(pam_handle_t *pamh, int flags, int argc, const char **argv)
{
    (void)flags;
    const char *file = NULL;
    for (int i = 0; i < argc; i++)
        if (strncmp(argv[i], "record=", 7) == 0)
            file = argv[i] + 7;
    const void *tok = NULL;
    pam_get_item(pamh, PAM_AUTHTOK, &tok);
    FILE *f = file ? fopen(file, "w") : NULL;
    if (f) {
        fputs(tok ? (const char *)tok : "-", f);
        fclose(f);
    }
    return PAM_SUCCESS;
}

PAM_EXTERN int pam_sm_setcred(pam_handle_t *pamh, int flags, int argc, const char **argv)
{
    (void)pamh, (void)flags, (void)argc, (void)argv;
    return PAM_IGNORE;
}
