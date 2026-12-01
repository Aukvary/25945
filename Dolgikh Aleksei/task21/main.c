#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <termios.h>
#include <unistd.h>

static struct termios orig_termios;

static void reset_terminal_mode(void) {
    tcsetattr(STDIN_FILENO, TCSANOW, &orig_termios);
}

int main(void) {
    sigset_t signals;
    unsigned long long count = 0;

    if (isatty(STDIN_FILENO)) {
        if (tcgetattr(STDIN_FILENO, &orig_termios) == 0) {
            struct termios raw = orig_termios;
            raw.c_lflag &= ~0001000;
            if (tcsetattr(STDIN_FILENO, TCSANOW, &raw) == 0) {
                atexit(reset_terminal_mode);
            }
        }
    }

    sigemptyset(&signals);
    sigaddset(&signals, SIGINT);
    sigaddset(&signals, SIGQUIT);
    if (sigprocmask(SIG_BLOCK, &signals, NULL) == -1) {
        perror("sigprocmask");
        return EXIT_FAILURE;
    }
    printf(
        "PID: %ld. Ctrl-C: beep. Ctrl-\\: print count and exit.\n",
        (long)getpid()
    );
    fflush(stdout);

    for (;;) {
        int number = sigwaitinfo(&signals, NULL);

        if (number == -1) {
            if (errno == EINTR)
                continue;
            perror("sigwaitinfo");
            return EXIT_FAILURE;
        }
        if (number == SIGQUIT) {
            printf("\nBeeps: %llu\n", count);
            break;
        }
        putchar('\a');
        fflush(stdout);
        ++count;
    }
    return EXIT_SUCCESS;
}
