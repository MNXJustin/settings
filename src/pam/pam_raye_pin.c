// SPDX-License-Identifier: GPL-3.0-or-later
// pam_raye_pin: the Raye PIN on the sign-in screen (sddm) and the lock
// screen (kde), asked before pam_unix (pam-configs/raye-pin).
//
// It takes the text typed in the one password field. When that text looks
// like a PIN, it asks raye-signind (/run/raye-signin/socket, which counts
// the tries) whether it is the person's PIN. Yes: PAM_SUCCESS, and the
// typed text is taken out of PAM_AUTHTOK, so pam_kwallet5 never turns a
// PIN into the wallet's password (the wallet stays closed until the
// password is typed once). Anything else, including every error, is
// PAM_IGNORE: PAM goes on and pam_unix checks the same text as the password.
#define PAM_SM_AUTH
#include <security/pam_ext.h>
#include <security/pam_modules.h>

#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <sys/un.h>
#include <syslog.h>
#include <unistd.h>

#define DEFAULT_SOCKET "/run/raye-signin/socket"
#define TIMEOUT_SECONDS 5

static int allowed_service(const char *service)
{
    return service && (strcmp(service, "sddm") == 0 || strcmp(service, "kde") == 0);
}

// the names raye-signind accepts: [a-z_][a-z0-9_-]{0,31}
static int good_name(const char *user)
{
    size_t n = user ? strlen(user) : 0;
    if (n == 0 || n > 32 || !((user[0] >= 'a' && user[0] <= 'z') || user[0] == '_'))
        return 0;
    for (size_t i = 1; i < n; i++) {
        char c = user[i];
        if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '-'))
            return 0;
    }
    return 1;
}

static int pin_shaped(const char *text)
{
    size_t n = text ? strlen(text) : 0;
    if (n < 4 || n > 12)
        return 0;
    for (size_t i = 0; i < n; i++) {
        if (text[i] < '0' || text[i] > '9')
            return 0;
    }
    return 1;
}

static int write_all(int fd, const char *data, size_t n)
{
    while (n > 0) {
        ssize_t w = write(fd, data, n);
        if (w < 0 && errno == EINTR)
            continue;
        if (w <= 0)
            return -1;
        data += w;
        n -= (size_t)w;
    }
    return 0;
}

// 1 when raye-signind says {"ok": true}, 0 otherwise
static int pin_is_right(const char *path, const char *user, const char *pin)
{
    struct sockaddr_un addr;
    if (strlen(path) >= sizeof(addr.sun_path))
        return 0;
    int fd = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (fd < 0)
        return 0;
    struct timeval tv = {TIMEOUT_SECONDS, 0};
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
    setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof tv);
    memset(&addr, 0, sizeof addr);
    addr.sun_family = AF_UNIX;
    strcpy(addr.sun_path, path);
    char request[160];
    char answer[64];
    size_t got = 0;
    int ok = 0;
    // the name and the PIN were checked: no character needs escaping
    int n = snprintf(request, sizeof request, "{\"op\": \"verify-pin\", \"user\": \"%s\", \"pin\": \"%s\"}\n", user, pin);
    if (n > 0 && (size_t)n < sizeof request && connect(fd, (struct sockaddr *)&addr, sizeof addr) == 0
        && write_all(fd, request, (size_t)n) == 0) {
        while (got < sizeof answer - 1) {
            ssize_t r = read(fd, answer + got, sizeof answer - 1 - got);
            if (r < 0 && errno == EINTR)
                continue;
            if (r <= 0)
                break;
            got += (size_t)r;
            if (memchr(answer, '\n', got))
                break;
        }
        answer[got] = '\0';
        ok = strcmp(answer, "{\"ok\": true}\n") == 0;
    }
    explicit_bzero(request, sizeof request);
    close(fd);
    return ok;
}

PAM_EXTERN int pam_sm_authenticate(pam_handle_t *pamh, int flags, int argc, const char **argv)
{
    (void)flags;
    const char *path = DEFAULT_SOCKET;
    for (int i = 0; i < argc; i++) {
        if (strncmp(argv[i], "socket=", 7) == 0)
            path = argv[i] + 7;
    }
    const void *service = NULL;
    if (pam_get_item(pamh, PAM_SERVICE, &service) != PAM_SUCCESS || !allowed_service(service))
        return PAM_IGNORE;
    const char *user = NULL;
    if (pam_get_user(pamh, &user, NULL) != PAM_SUCCESS || !good_name(user))
        return PAM_IGNORE;
    const char *typed = NULL;
    if (pam_get_authtok(pamh, PAM_AUTHTOK, &typed, NULL) != PAM_SUCCESS || !pin_shaped(typed))
        return PAM_IGNORE;
    if (!pin_is_right(path, user, typed))
        return PAM_IGNORE;
    // signed in with the PIN: nothing after this may take it as the password
    if (pam_set_item(pamh, PAM_AUTHTOK, NULL) != PAM_SUCCESS) {
        pam_syslog(pamh, LOG_ERR, "could not clear the PIN; not signing in with it");
        return PAM_IGNORE;
    }
    return PAM_SUCCESS;
}

PAM_EXTERN int pam_sm_setcred(pam_handle_t *pamh, int flags, int argc, const char **argv)
{
    (void)pamh;
    (void)flags;
    (void)argc;
    (void)argv;
    return PAM_IGNORE;
}
