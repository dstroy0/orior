// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// digest.h: SHA-256, as FIPS 180-4 sets it out, which `sha256sum` gives on a machine that gets the files. A file's
// digest here and there shows whether the two contain the same bytes. SHA-1, MD5 and PBKDF2 are the ones that a
// database's sign-in requires: MySQL's password scramble, PostgreSQL's md5 password and its SCRAM-SHA-256 (digest.c)
#ifndef DIGEST_H
#define DIGEST_H
#include "../program/command_line/command_line_base.h"
#include "embed_dispatch_layout.h"

typedef struct DigestPasswordCfg DigestPasswordCfg;
typedef struct DigestKeyCfg DigestKeyCfg;
typedef struct DigestTextCfg DigestTextCfg;
typedef struct DigestBytesCfg DigestBytesCfg;
typedef struct DigestBytesSizeCfg DigestBytesSizeCfg;
typedef struct DigestShaCfg DigestShaCfg;
typedef struct DigestCfg DigestCfg;

// A SHA-256 taken over pieces as they come: the state, the bytes of the block not yet whole, and the count taken
typedef struct
{
    unsigned int state[8];
    unsigned char block[64];
    unsigned int buffered;
    unsigned long long total;
} Sha256;

void sha256_begin(const DigestCfg *args);
void sha256_alloc(const DigestShaCfg *args);
void sha256_end(const DigestCfg *args);
// the SHA-256 of `size` bytes, its 32 bytes, and as the 64 lowercase hex digits `sha256sum` writes
void sha256_bytes(const DigestBytesSizeCfg *args);
void sha256_text(const DigestBytesCfg *args);
// the HMAC of `message` with `key`, by SHA-256, as RFC 2104 sets it out, its 32 bytes and in lowercase hex: the
// signature Jupyter's messages carry
void hmac_sha256_bytes(const DigestKeyCfg *args);
void hmac_sha256_text(const DigestTextCfg *args);
// the first 32 bytes PBKDF2 derives from `password` and `salt` in `rounds`, by HMAC-SHA-256, as RFC 8018 sets it out:
// SCRAM's salted password
void pbkdf2_sha256(const DigestPasswordCfg *args);
// the SHA-1 of `size` bytes, its 20 bytes; the MD5 of them, as RFC 1321 sets it out, in lowercase hex
void sha1_bytes(const DigestBytesSizeCfg *args);
void md5_text(const DigestBytesCfg *args);

struct DigestPasswordCfg
{
    const void *password;
    unsigned long long password_size;
    const void *salt;
    unsigned long long salt_size;
    unsigned int rounds;
    unsigned char *derived;
};

struct DigestKeyCfg
{
    const void *key;
    unsigned long long key_size;
    const void *message;
    unsigned long long message_size;
    unsigned char *signed_digest;
};

struct DigestTextCfg
{
    VerbaLinea *text;
    const void *key;
    unsigned long long key_size;
    const void *message;
    unsigned long long message_size;
};

struct DigestBytesCfg
{
    const void *bytes;
    unsigned long long size;
    VerbaLinea *text;
};

struct DigestBytesSizeCfg
{
    const void *bytes;
    unsigned long long size;
    unsigned char *digest;
};

struct DigestShaCfg
{
    Sha256 *sha;
    const void *bytes;
    unsigned long long size;
};

struct DigestCfg
{
    Sha256 *sha;
    unsigned char *digest;
};

typedef struct
{
    void (*sha256_begin)(const DigestCfg *args);
    void (*sha256_end)(const DigestCfg *args);
} DigestNs;
EMBED_TABLE_LAYOUT(DigestNs, sha256_begin, sha256_end);
EMBED_TABLE_STORAGE DigestNs text_digest EMBED_UNUSED = {
    .sha256_begin = sha256_begin,
    .sha256_end = sha256_end,
};

typedef struct
{
    void (*sha256_alloc)(const DigestShaCfg *args);
} DigestShaNs;
EMBED_TABLE_LAYOUT(DigestShaNs, sha256_alloc);
EMBED_TABLE_STORAGE DigestShaNs digest_sha EMBED_UNUSED = {
    .sha256_alloc = sha256_alloc,
};

typedef struct
{
    void (*sha256_bytes)(const DigestBytesSizeCfg *args);
    void (*sha1_bytes)(const DigestBytesSizeCfg *args);
} DigestBytesSizeNs;
EMBED_TABLE_LAYOUT(DigestBytesSizeNs, sha256_bytes, sha1_bytes);
EMBED_TABLE_STORAGE DigestBytesSizeNs digest_bytes_size EMBED_UNUSED = {
    .sha256_bytes = sha256_bytes,
    .sha1_bytes = sha1_bytes,
};

typedef struct
{
    void (*sha256_text)(const DigestBytesCfg *args);
    void (*md5_text)(const DigestBytesCfg *args);
} DigestBytesNs;
EMBED_TABLE_LAYOUT(DigestBytesNs, sha256_text, md5_text);
EMBED_TABLE_STORAGE DigestBytesNs digest_bytes EMBED_UNUSED = {
    .sha256_text = sha256_text,
    .md5_text = md5_text,
};

typedef struct
{
    void (*hmac_sha256_bytes)(const DigestKeyCfg *args);
} DigestKeyNs;
EMBED_TABLE_LAYOUT(DigestKeyNs, hmac_sha256_bytes);
EMBED_TABLE_STORAGE DigestKeyNs digest_key EMBED_UNUSED = {
    .hmac_sha256_bytes = hmac_sha256_bytes,
};

typedef struct
{
    void (*hmac_sha256_text)(const DigestTextCfg *args);
} DigestTextNs;
EMBED_TABLE_LAYOUT(DigestTextNs, hmac_sha256_text);
EMBED_TABLE_STORAGE DigestTextNs digest_text EMBED_UNUSED = {
    .hmac_sha256_text = hmac_sha256_text,
};

typedef struct
{
    void (*pbkdf2_sha256)(const DigestPasswordCfg *args);
} DigestPasswordNs;
EMBED_TABLE_LAYOUT(DigestPasswordNs, pbkdf2_sha256);
EMBED_TABLE_STORAGE DigestPasswordNs digest_password EMBED_UNUSED = {
    .pbkdf2_sha256 = pbkdf2_sha256,
};

#endif
