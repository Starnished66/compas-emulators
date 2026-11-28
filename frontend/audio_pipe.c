#define _GNU_SOURCE
#include "audio_pipe.h"

#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <spawn.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

extern char ** environ;

#define PROBE_MS 150          /* aplay that is still alive after this has opened its PCM */
#define POLL_MS 10
#define RETRY_STEP_MS 100
#define CLOSE_GRACE_MS 300
#define PIPE_BYTES 4096

typedef enum { SPAWN_OK, SPAWN_EXITED, SPAWN_FAILED } spawn_result_t;

static uint64_t now_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t) ts.tv_sec * 1000u + (uint64_t) ts.tv_nsec / 1000000u;
}

static void sleep_ms(unsigned ms) {
    struct timespec ts = { ms / 1000, (long) (ms % 1000) * 1000000L };
    nanosleep(&ts, NULL);
}

void audio_pipe_build_argv(audio_pipe_t * p) {
    snprintf(p->num[0], sizeof(p->num[0]), "%u", p->rate);
    snprintf(p->num[1], sizeof(p->num[1]), "%u", p->period_us);
    snprintf(p->num[2], sizeof(p->num[2]), "%u", p->buffer_us);
    const char * const argv[] = { "aplay", "-q", "-t", "raw", "-f", "S16_LE", "-c", "2",
                                  "-r", p->num[0], "-F", p->num[1], "-B", p->num[2],
                                  "-D", p->device, NULL };
    memcpy(p->argv, argv, sizeof(argv));
}

/* The child keeps stdout and stderr (the session log) and gets the read end as
 * stdin; every other descriptor that would survive exec (the framebuffer and
 * the grabbed input devices) is closed in it, and SIGPIPE is back to default. */
static bool spawn_child(audio_pipe_t * p, int rd) {
    posix_spawn_file_actions_t fa;
    posix_spawnattr_t attr;
    sigset_t none, pipe_sig;
    sigemptyset(&none);
    sigemptyset(&pipe_sig);
    sigaddset(&pipe_sig, SIGPIPE);
    if (posix_spawn_file_actions_init(&fa)) return false;
    if (posix_spawnattr_init(&attr)) {
        posix_spawn_file_actions_destroy(&fa);
        return false;
    }
    bool ok = !posix_spawn_file_actions_adddup2(&fa, rd, 0);
    long max = sysconf(_SC_OPEN_MAX);
    if (max < 0 || max > 1024) max = 1024;
    for (int fd = 3; ok && fd < max; fd++) {
        int flags = fcntl(fd, F_GETFD);
        if (flags >= 0 && !(flags & FD_CLOEXEC)) ok = !posix_spawn_file_actions_addclose(&fa, fd);
    }
    ok = ok && !posix_spawnattr_setsigdefault(&attr, &pipe_sig) && !posix_spawnattr_setsigmask(&attr, &none) &&
         !posix_spawnattr_setflags(&attr, POSIX_SPAWN_SETSIGDEF | POSIX_SPAWN_SETSIGMASK);
    int err = ok ? posix_spawn(&p->pid, AUDIO_PIPE_APLAY, &fa, &attr, (char * const *) p->argv, environ) : EINVAL;
    posix_spawn_file_actions_destroy(&fa);
    posix_spawnattr_destroy(&attr);
    if (err) errno = err;
    return err == 0;
}

static spawn_result_t spawn_once(audio_pipe_t * p) {
    int fds[2];
    if (pipe2(fds, O_CLOEXEC) < 0) return SPAWN_FAILED;
    /* Keep both ends above the standard descriptors so dup2 onto stdin is clean. */
    for (int i = 0; i < 2; i++) {
        int moved = fcntl(fds[i], F_DUPFD_CLOEXEC, 3);
        if (moved < 0) {
            close(fds[0]);
            close(fds[1]);
            return SPAWN_FAILED;
        }
        close(fds[i]);
        fds[i] = moved;
    }
    (void) fcntl(fds[1], F_SETPIPE_SZ, PIPE_BYTES);
    bool spawned = spawn_child(p, fds[0]);
    close(fds[0]);
    if (!spawned) {
        p->log("audio: could not start %s: %s", AUDIO_PIPE_APLAY, strerror(errno));
        close(fds[1]);
        return SPAWN_FAILED;
    }
    for (unsigned waited = 0; waited < PROBE_MS; waited += POLL_MS) {
        int status;
        if (waitpid(p->pid, &status, WNOHANG) == p->pid) {
            p->log("audio: aplay exited at once (%s %d)", WIFEXITED(status) ? "status" : "signal",
                   WIFEXITED(status) ? WEXITSTATUS(status) : WTERMSIG(status));
            p->pid = -1;
            close(fds[1]);
            return SPAWN_EXITED;
        }
        sleep_ms(POLL_MS);
    }
    p->fd = fds[1];
    return SPAWN_OK;
}

static bool connect_retry(audio_pipe_t * p) {
    uint64_t start = now_ms();
    for (;;) {
        spawn_result_t r = spawn_once(p);
        if (r == SPAWN_OK) return true;
        if (r == SPAWN_FAILED || now_ms() - start + RETRY_STEP_MS > AUDIO_PIPE_RETRY_MS) return false;
        sleep_ms(RETRY_STEP_MS);
    }
}

bool audio_pipe_open(audio_pipe_t * p) {
    struct sigaction ign;
    memset(&ign, 0, sizeof(ign));
    ign.sa_handler = SIG_IGN;
    sigaction(SIGPIPE, &ign, NULL);   /* a dead aplay must give EPIPE, not kill the game */
    p->pid = -1;
    p->fd = -1;
    p->dead = false;
    audio_pipe_build_argv(p);
    p->dead = !connect_retry(p);
    return !p->dead;
}

static bool write_all(int fd, const char * data, size_t n) {
    while (n) {
        ssize_t w = write(fd, data, n);
        if (w < 0) {
            if (errno == EINTR) continue;
            return false;
        }
        data += w;
        n -= (size_t) w;
    }
    return true;
}

void audio_pipe_close(audio_pipe_t * p) {
    if (p->fd >= 0) close(p->fd);
    p->fd = -1;
    if (p->pid > 0) {
        bool gone = false;
        for (unsigned waited = 0; !gone && waited < 2 * CLOSE_GRACE_MS; waited += POLL_MS) {
            if (waited == CLOSE_GRACE_MS) kill(p->pid, SIGTERM);
            gone = waitpid(p->pid, NULL, WNOHANG) == p->pid;
            if (!gone) sleep_ms(POLL_MS);
        }
        if (!gone) {
            kill(p->pid, SIGKILL);
            waitpid(p->pid, NULL, 0);
        }
    }
    p->pid = -1;
}

bool audio_pipe_write(audio_pipe_t * p, const int16_t * data, unsigned frames) {
    if (p->dead) return false;
    const char * bytes = (const char *) data;
    size_t n = (size_t) frames * 4;
    if (write_all(p->fd, bytes, n)) return true;
    p->log("audio: write to aplay failed (%s); restarting it", strerror(errno));
    audio_pipe_close(p);
    if (connect_retry(p) && write_all(p->fd, bytes, n)) return true;
    p->log("audio: aplay could not be restarted; giving up on this output");
    audio_pipe_close(p);
    p->dead = true;
    return false;
}
