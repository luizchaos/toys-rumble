#include <signal.h>
#include <stdlib.h>

#define SIGNAL_COUNT 7

static SignalHandler handlers[SIGNAL_COUNT];

int raise(int signal) {
    SignalHandler handler;
    if (signal < 1 || signal > SIGNAL_COUNT) {
        return -1;
    }
    handler = handlers[signal - 1];
    if (handler != SIG_IGN) {
        handlers[signal - 1] = SIG_DFL;
    }
    if (handler == SIG_IGN || (handler == SIG_DFL && signal == SIGABRT)) {
        return 0;
    }
    if (handler == SIG_DFL) {
        exit(0);
    }
    (*handler)(signal);
    return 0;
}
