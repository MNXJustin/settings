// SPDX-License-Identifier: GPL-3.0-or-later
// pam_raye_pin through real PAM stacks (pam_start_confdir) and a fake
// raye-signind. Two stacks per service:
//  - result: the module, then pam_deny standing in for pam_unix, so a
//    PAM_IGNORE shows as PAM_AUTH_ERR and a PIN sign-in as PAM_SUCCESS;
//  - probe: the module, then probe.so where pam_kwallet5 sits, which writes
//    what PAM_AUTHTOK holds there (PAM wipes it when pam_authenticate ends).
//   tst_pam_raye_pin <pam_raye_pin.so> <probe.so>   (absolute paths)
#include <security/pam_appl.h>

#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static const char *module, *probe;
static char dir[] = "/tmp/tst-raye-pin-XXXXXX";
static char sock[256], resultdir[256], probedir[256], seen[256], record[256];
static int failures;

#define CHECK(cond, what) do { if (!(cond)) { printf("FAIL: %s (line %d)\n", what, __LINE__); failures++; } \
                               else printf("PASS: %s\n", what); } while (0)

static int conv(int n, const struct pam_message **msg, struct pam_response **resp, void *data)
{
    struct pam_response *r = calloc((size_t)n, sizeof *r);
    for (int i = 0; i < n; i++)
        if (msg[i]->msg_style == PAM_PROMPT_ECHO_OFF)
            r[i].resp = strdup((const char *)data);
    *resp = r;
    return PAM_SUCCESS;
}

// a fake raye-signind: `reply` to every connection (NULL: silent), the
// last request read kept in `seen`
static pid_t serve(const char *reply)
{
    unlink(sock);
    int fd = socket(AF_UNIX, SOCK_STREAM, 0);
    struct sockaddr_un a = {.sun_family = AF_UNIX};
    strcpy(a.sun_path, sock);
    if (bind(fd, (struct sockaddr *)&a, sizeof a) != 0 || listen(fd, 4) != 0)
        exit(2);
    pid_t pid = fork();
    if (pid == 0) {
        for (;;) {
            int c = accept(fd, NULL, NULL);
            char buf[512] = {0};
            ssize_t r = read(c, buf, sizeof buf - 1);
            FILE *f = fopen(seen, "w");
            if (f && r > 0)
                fwrite(buf, 1, (size_t)r, f);
            if (f)
                fclose(f);
            if (!reply)
                sleep(30);
            (void)!write(c, reply, strlen(reply));
            close(c);
        }
    }
    close(fd);
    return pid;
}

static void stop(pid_t pid)
{
    kill(pid, SIGKILL);
    waitpid(pid, NULL, 0);
    unlink(sock);
}

static int authenticate(const char *confdir, const char *service, const char *typed)
{
    struct pam_conv c = {conv, (void *)typed};
    pam_handle_t *h = NULL;
    if (pam_start_confdir(service, "ana", &c, confdir, &h) != PAM_SUCCESS)
        return -1;
    int rc = pam_authenticate(h, 0);
    pam_end(h, rc);
    return rc;
}

// one typed text against one service: the result, what the next module
// sees, and whether the service was asked at all
struct outcome { int rc; char next[64]; int asked; };

static struct outcome attempt(const char *reply, int with_service, const char *service, const char *typed)
{
    struct outcome o = {0, "", 0};
    pid_t p = with_service ? serve(reply) : 0;
    unlink(seen);
    o.rc = authenticate(resultdir, service, typed);
    unlink(record);
    authenticate(probedir, service, typed);
    FILE *f = fopen(record, "r");
    if (f) {
        size_t r = fread(o.next, 1, sizeof o.next - 1, f);
        o.next[r] = 0;
        fclose(f);
    }
    o.asked = access(seen, F_OK) == 0;
    if (p)
        stop(p);
    return o;
}

static void write_stacks(const char *service)
{
    char path[300];
    snprintf(path, sizeof path, "%s/%s", resultdir, service);
    FILE *f = fopen(path, "w");
    fprintf(f, "auth [success=done default=ignore] %s socket=%s\nauth required pam_deny.so\n", module, sock);
    fclose(f);
    snprintf(path, sizeof path, "%s/%s", probedir, service);
    f = fopen(path, "w");
    fprintf(f, "auth optional %s socket=%s\nauth required %s record=%s\n", module, sock, probe, record);
    fclose(f);
}

int main(int argc, char **argv)
{
    if (argc < 3 || argv[1][0] != '/' || argv[2][0] != '/') {
        fprintf(stderr, "usage: tst_pam_raye_pin /abs/pam_raye_pin.so /abs/probe.so\n");
        return 2;
    }
    module = argv[1];
    probe = argv[2];
    if (!mkdtemp(dir))
        return 2;
    snprintf(sock, sizeof sock, "%s/s", dir);
    snprintf(seen, sizeof seen, "%s/seen", dir);
    snprintf(record, sizeof record, "%s/record", dir);
    snprintf(resultdir, sizeof resultdir, "%s/result", dir);
    snprintf(probedir, sizeof probedir, "%s/probe", dir);
    mkdir(resultdir, 0700);
    mkdir(probedir, 0700);
    write_stacks("sddm");
    write_stacks("kde");
    write_stacks("sudo");
    const char *yes = "{\"ok\": true}\n";
    struct outcome o;

    o = attempt(yes, 1, "sddm", "482916");
    CHECK(o.rc == PAM_SUCCESS, "the right PIN signs in at sddm");
    CHECK(strcmp(o.next, "-") == 0, "after a PIN sign-in the next module (pam_kwallet5) finds no password");
    FILE *f = fopen(seen, "r");
    char req[512] = {0};
    if (f) {
        (void)!fread(req, 1, sizeof req - 1, f);
        fclose(f);
    }
    CHECK(strcmp(req, "{\"op\": \"verify-pin\", \"user\": \"ana\", \"pin\": \"482916\"}\n") == 0,
          "the request is the line raye-signind reads");

    o = attempt(yes, 1, "kde", "482916");
    CHECK(o.rc == PAM_SUCCESS, "the right PIN unlocks the lock screen");

    o = attempt("{\"ok\": false}\n", 1, "sddm", "482917");
    CHECK(o.rc == PAM_AUTH_ERR, "a wrong PIN goes on to the password check");
    CHECK(strcmp(o.next, "482917") == 0, "a wrong PIN stays in PAM_AUTHTOK for pam_unix");

    o = attempt(yes, 1, "sudo", "482916");
    CHECK(o.rc == PAM_AUTH_ERR && !o.asked, "sudo never takes a PIN and never asks the service");
    CHECK(strcmp(o.next, "-") == 0, "for sudo the module does not even read the text (pam_unix asks itself)");

    o = attempt(yes, 1, "sddm", "correct horse");
    CHECK(o.rc == PAM_AUTH_ERR && !o.asked, "a password is never sent to the service");
    CHECK(strcmp(o.next, "correct horse") == 0, "a password stays for pam_unix");
    o = attempt(yes, 1, "sddm", "123");
    CHECK(o.rc == PAM_AUTH_ERR && !o.asked, "too short is not a PIN");

    const char *odd[] = {"{\"ok\": true, \"x\": 1}\n", "{\"ok\":true}\n", "{\"ok\": \"true\"}\n", "", "{\"ok\": true}"};
    for (unsigned i = 0; i < sizeof odd / sizeof *odd; i++) {
        o = attempt(odd[i], 1, "sddm", "482916");
        CHECK(o.rc == PAM_AUTH_ERR && strcmp(o.next, "482916") == 0, "only the exact yes counts");
    }

    o = attempt(yes, 0, "sddm", "482916");
    CHECK(o.rc == PAM_AUTH_ERR && strcmp(o.next, "482916") == 0, "no service: the password check still runs");

    time_t t0 = time(NULL);
    o = attempt(NULL, 1, "sddm", "482916");
    CHECK(o.rc == PAM_AUTH_ERR, "a silent service is a no");
    CHECK(time(NULL) - t0 <= 14, "and both stacks give up within the timeout");

    printf("Totals: %d failed\n", failures);
    return failures ? 1 : 0;
}
