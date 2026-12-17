// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// remote_ssh.h: the ssh of the remote mode's near end, in this process, with no program of ssh. It reaches the far
// host over TCP, and it runs one command there on a channel. The channel's bytes are the transport of the link.
//
// The client offers one of each algorithm: the key exchange curve25519-sha256, the host key ssh-ed25519, and the
// cipher chacha20-poly1305@openssh.com. The host key must match the host's ssh-ed25519 line in known_hosts. The client
// signs in with an ssh-ed25519 key of OpenSSH's format that no passphrase locks. Each step does the work that waits,
// and no call waits on the network. Either end can start a new exchange of keys, and the session goes on through it
// (remote_ssh.c)
#ifndef REMOTE_SSH_H
#define REMOTE_SSH_H
#include "remote.h"

typedef struct CliRemoteSshCfg CliRemoteSshCfg;

// The bytes that each buffer holds, and the most bytes of a packet. Then come the window that the client gives the
// channel, and the most bytes of the channel's data in one packet
#define CLI_SSH_BUFFER (256u << 10u)
#define CLI_SSH_PACKET_MAX 35000u
#define CLI_SSH_WINDOW CLI_SSH_BUFFER
#define CLI_SSH_DATA_MAX 32768u
// The milliseconds that the client has to open its channel. Then come the bytes and the milliseconds after which the
// client starts a new exchange of keys
#define CLI_SSH_OPEN_MS 30000ULL
#define CLI_SSH_REKEY_BYTES (1ULL << 30u)
#define CLI_SSH_REKEY_MS 3600000ULL

// The states of the client: none, its connection under way, and the exchange of the versions and of the keys. Then
// come the sign-in, the channel under way, the channel open, the end, and the failure with why
#define CLI_SSH_NONE 0u
#define CLI_SSH_CONNECTING 1u
#define CLI_SSH_VERSION 2u
#define CLI_SSH_KEYS 3u
#define CLI_SSH_SIGN_IN 4u
#define CLI_SSH_CHANNEL 5u
#define CLI_SSH_OPEN 6u
#define CLI_SSH_ENDED 7u
#define CLI_SSH_FAILED 8u

// One client. It holds what it reaches and signs in as, its keys, its buffers and the state of its channel.
//
// A new exchange of keys runs within the session, as RFC 4253 states it in section 9. The server starts one with its
// offer, and the client starts one after `rekey_bytes` bytes or CLI_SSH_REKEY_MS with the same keys. The keys of the
// exchange wait in `next_out` and `next_in`, and each way takes its new keys at its own NEWKEYS. From the client's
// offer to its NEWKEYS, `exchanging` is 1 and the client sends only the messages of the exchange. The answers that it
// owes then wait in `owed_requests` and `owed_channel`
typedef struct
{
    char host[256];
    unsigned int port;
    char user[64];
    char command[512];
    unsigned char seed[32];
    unsigned char public_key[32];
    unsigned char host_key[32];
    unsigned long long stream;
    int streamed;
    unsigned int state;
    unsigned long long begun_ms;
    char why[512];
    unsigned char in[CLI_SSH_BUFFER];
    unsigned long long in_size;
    unsigned char out[CLI_SSH_BUFFER];
    unsigned long long out_size;
    unsigned long long out_sent;
    char server_version[256];
    unsigned long long server_version_size;
    unsigned char client_offer[512];
    unsigned long long client_offer_size;
    unsigned char server_offer[4096];
    unsigned long long server_offer_size;
    unsigned char exchange_secret[32];
    unsigned char exchange_public[32];
    unsigned char session_id[32];
    unsigned char key_out[64];
    unsigned char key_in[64];
    unsigned char next_out[64];
    unsigned char next_in[64];
    int sealed_out;
    int sealed_in;
    unsigned int exchanges;
    int offered;
    int exchanging;
    unsigned long long keys_bytes;
    unsigned long long keys_ms;
    unsigned long long rekey_bytes;
    unsigned long long now_ms;
    unsigned int owed_requests;
    unsigned int owed_channel;
    unsigned int number_out;
    unsigned int number_in;
    unsigned int far_channel;
    unsigned long long far_window;
    unsigned long long far_packet;
    unsigned long long taken_since_window;
    unsigned char data[CLI_SSH_BUFFER];
    unsigned long long data_size;
    unsigned long long data_taken;
    int far_ended;
    char errors[1024];
    unsigned long long errors_size;
} CliRemoteSsh;

// The client begun toward `host` and `port` as `user`, to run `command` there. It starts a new exchange of keys after
// `rekey_bytes` bytes, or CLI_SSH_REKEY_BYTES where that is 0. It signs in with the key at `key_path`,
// and it takes the host key of `host` from `known_hosts_path`. 1, or 0 with why given
int cli_remote_ssh_begun(const CliRemoteSshCfg *args);
// One step of the client at `now_ms`: 1 where it did work, else 0
int cli_remote_ssh_step(const CliRemoteSshCfg *args);
// the transport of the client's channel into `transport_out`, for the link
void cli_remote_ssh_transport(const CliRemoteSshCfg *args);
// the client ended: its channel and its connection closed
void cli_remote_ssh_ended(const CliRemoteSshCfg *args);
// The default paths of the reader's key and known hosts, in the folder .ssh of the reader's home. Each out path holds
// CLI_PATH_MAX_LEN bytes. 1, or 0 where the system names no home
int cli_remote_ssh_paths(const CliRemoteSshCfg *args);

struct CliRemoteSshCfg
{
    CliRemoteSsh *ssh;
    const char *host;
    unsigned int port;
    const char *user;
    const char *command;
    unsigned long long rekey_bytes;
    const char *key_path;
    const char *known_hosts_path;
    char *key_path_out;
    char *known_hosts_path_out;
    unsigned long long now_ms;
    CliRemoteTransport *transport_out;
    VerbaLinea *err_msg;
};

typedef struct
{
    int (*begun)(const CliRemoteSshCfg *args);
    int (*step)(const CliRemoteSshCfg *args);
    void (*transport)(const CliRemoteSshCfg *args);
    void (*ended)(const CliRemoteSshCfg *args);
    int (*paths)(const CliRemoteSshCfg *args);
} CliRemoteSshNs;
EMBED_TABLE_LAYOUT(CliRemoteSshNs, begun, step, transport, ended, paths);
EMBED_TABLE_STORAGE CliRemoteSshNs cli_remote_ssh EMBED_UNUSED = {
    .begun = cli_remote_ssh_begun,
    .step = cli_remote_ssh_step,
    .transport = cli_remote_ssh_transport,
    .ended = cli_remote_ssh_ended,
    .paths = cli_remote_ssh_paths,
};

#endif
