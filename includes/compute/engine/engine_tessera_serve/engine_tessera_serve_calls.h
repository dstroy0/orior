// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// engine_tessera_serve_calls.h: the system's side of the tessera daemon, which the platform gives in
// windows/windows_tessera_serve.c and posix/posix_tessera_serve.c. The daemon listens at its endpoint, takes each peer,
// reads and writes its frames, reads its user, and runs under the service manager. On Windows the endpoint is a named
// pipe, and on Linux and macOS it is a local socket
#ifndef ENGINE_TESSERA_SERVE_CALLS_H
#define ENGINE_TESSERA_SERVE_CALLS_H

#ifdef __cplusplus
extern "C"
{
#endif

// 1 where the system lets the daemon read a peer's user only after it read data from the peer, as Windows does
#if defined(_WIN32)
#define TESSERA_PEER_USER_AFTER_READ 1
#else
#define TESSERA_PEER_USER_AFTER_READ 0
#endif

// The tag of the kind of a user's name, "uid" or "sid" with its terminator. The most bytes of the name follow it,
// the longest SID of Windows
#define TESSERA_PEER_USER_TAG 4u
#define TESSERA_PEER_USER_BYTES 68u

    // The daemon's endpoint for the life of the process, at `endpoint`, the caller's text. `frame_bytes` is the bytes
    // of one frame, which each pipe instance buffers once each way. `listening` is the pipe instance that waits,
    // or the socket that listens. `handed` is 1 where the system's service manager handed the socket. The device and
    // the inode are those of the socket file that the daemon bound. `security` is the security of each pipe instance on
    // Windows
    typedef struct
    {
        const char *endpoint;
        unsigned int frame_bytes;
        unsigned long long listening;
        int handed;
        unsigned long long endpoint_device;
        unsigned long long endpoint_inode;
        void *security;
    } TesseraServe;

    // One peer's link: its pipe instance or its socket, and its wake. Windows' wake is one event. Linux's and macOS's
    // is a pipe, its read end and its write end. `reading` is the read that Windows holds in flight
    typedef struct
    {
        unsigned long long stream;
        unsigned long long wake_read;
        unsigned long long wake_write;
        void *reading;
    } TesseraPeerLink;

    typedef enum
    {
        TESSERA_SERVE_OPENED = 0,
        // another daemon holds the lock of the state folder
        TESSERA_SERVE_LOCKED = 1,
        // the system made no security for the pipe
        TESSERA_SERVE_UNSECURED = 2,
        // the system made no first pipe instance
        TESSERA_SERVE_UNPIPED = 3,
        // the path is longer than a local socket allows
        TESSERA_SERVE_LONG = 4,
        // another daemon already answers at the path
        TESSERA_SERVE_ANSWERED = 5,
        // the socket could not be bound or could not listen
        TESSERA_SERVE_UNBOUND = 6
    } TesseraServeOpen;

    typedef enum
    {
        // a peer joined, its link and its pid given
        TESSERA_ACCEPT_PEER = 0,
        // a connection came and went, or the system did not name its process
        TESSERA_ACCEPT_DROPPED = 1,
        // the system made no next pipe instance, and the daemon takes no more peers
        TESSERA_ACCEPT_FAILED = 2
    } TesseraAccept;

    typedef enum
    {
        // the daemon's thread woke the peer's thread, which writes the frames on its ring
        TESSERA_PEER_WOKEN = 0,
        // bytes of the peer came
        TESSERA_PEER_READ = 1,
        // the peer went, or its link failed
        TESSERA_PEER_ENDED = 2
    } TesseraPeerWait;

    typedef enum
    {
        TESSERA_SERVICE_STARTING = 0,
        TESSERA_SERVICE_RUNNING = 1,
        TESSERA_SERVICE_STOPPING = 2,
        TESSERA_SERVICE_STOPPED = 3
    } TesseraServiceState;

    // The socket that the system's service manager made and handed over, into `serve`. A manager hands it once, before
    // any error closes the connections on it. Windows has none
    void tessera_serve_handed(TesseraServe *serve);

    // The daemon's endpoint opened at `endpoint`, with the lock file `lock_path` where the system locks one. Windows
    // makes the first pipe instance, which no other user may then make. Linux and macOS bind the socket, where the
    // service manager handed none
    TesseraServeOpen tessera_serve_opened(TesseraServe *serve, const char *endpoint, const char *lock_path);

    // The next peer that joins, its link into `link` and its process's number into `pid`. The call waits for it
    TesseraAccept tessera_serve_accepted(TesseraServe *serve, TesseraPeerLink *link, unsigned long long *pid);

    // The connections that wait on a socket that the service manager handed, each closed with no answer. Its client
    // gives an error, and the manager has none left to start the daemon again for
    void tessera_serve_refused(TesseraServe *serve);

    // The socket file that the daemon bound removed, where it is still the one that it bound. A daemon bound after it
    // at the same path keeps its own
    void tessera_serve_closed(const TesseraServe *serve);

    // The user of the peer's process: the tag of the kind of its name into `tag`, and the name into `name`, `*bytes`
    // long. Windows acts as the pipe's client only long enough to read the user of its token. A daemon that cannot
    // return to its own user ends, as it would else act for the next peer with that user's rights. 1, or 0 where the
    // user does not read
    int tessera_peer_user(const TesseraPeerLink *link, char tag[TESSERA_PEER_USER_TAG],
                          unsigned char name[TESSERA_PEER_USER_BYTES], unsigned int *bytes);

    // the reads of the peer's thread begun: 1, or 0 where the system gave no event for them
    int tessera_peer_reading_begun(TesseraPeerLink *link);

    // The wait of the peer's thread for bytes of the peer or for a wake. A read fills `bytes`, `capacity` at most, with
    // their count in `*moved`. The same `bytes` and `capacity` come to each call until a read ends, as Windows reads
    // into them while the call waits
    TesseraPeerWait tessera_peer_waited(TesseraPeerLink *link, unsigned char *bytes, unsigned int capacity,
                                        unsigned int *moved);

    // the reads of the peer's thread ended, and a read in flight given up
    void tessera_peer_reading_ended(TesseraPeerLink *link);

    // The `size` bytes of `bytes` written whole to the peer: 1, or 0 where the link failed
    int tessera_peer_written(const TesseraPeerLink *link, const unsigned char *bytes, unsigned int size);

    // the peer's thread woken
    void tessera_peer_woken(const TesseraPeerLink *link);

    // the peer's link and its wake closed
    void tessera_peer_closed(const TesseraPeerLink *link);

    // The daemon run under the system's service manager as the service `name`: `run` with `count` words of `arguments`,
    // and `stop` on the manager's stop. The answer is the exit code of the process. It is -1 where the system has no
    // such manager, and the caller then runs the daemon itself
    int tessera_service_dispatched(char *name, int count, char **arguments, int (*run)(int count, char **arguments),
                                   void (*stop)(void));

    // The service manager told the daemon's state. A stop that jobs hold moves its count on with each beat of
    // `beat_microseconds`, and the manager waits two beats for the next. No call does anything where the daemon runs by
    // hand, or where the system has no such manager
    void tessera_service_told(TesseraServiceState state, unsigned long long beat_microseconds);

#ifdef __cplusplus
}
#endif

#endif
