#ifndef SIGNAL_H
#define SIGNAL_H

#ifdef __cplusplus
extern "C" {
#endif

typedef void (*SignalHandler)(int signal);

#define SIG_DFL ((SignalHandler)0)
#define SIG_IGN ((SignalHandler)1)

#define SIGABRT 1

int raise(int signal);

#ifdef __cplusplus
}
#endif

#endif
