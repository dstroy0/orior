// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// ksg_approvals.c: the approvals of the ksg program, as ksa.h lays them out. The keys of an approver come from the
// randomness of the system, as k-files. The secret is safe from each reader but its owner. The program approves a seal
// and puts the approval in the list beside it through `<file>.ksa.part`. It makes the list durable and puts it in its
// place whole. It checks each approval in a list against its seal, and finds the approvers that a check needs among
// the valid ones

// POSIX 2008 gives O_CLOEXEC, which C11 alone hides. The setting comes before the first header, as each header reads it
#if !defined(_WIN32)
#endif
#include "../../platform/platform.h"
#include "endian/endian.h"
#include "ksg_tool.h"
#include "memoria_operor/memoria_operor.h"

#if defined(_WIN32)
#define NOMINMAX
#include <windows.h>

#include <bcrypt.h>
#else
#include "../../platform/posix/posix_kernel.h"
#endif

// The approvals of one seal as the list beside it contains them
typedef struct
{
    unsigned long long count;
    KsaApproval approval[KSA_APPROVALS_MAX];
} KsgList;

static KsgList s_list;

// the k-file head of `type` into `head`
static void ksg_head_of(const char *type, unsigned char *head)
{
    ksg_head(head);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = head + 8u, .src = type, .bytes = 4u);
}

// `size` bytes of the system's randomness into `bytes`: 1, or 0 where it gave none
static int ksg_random(unsigned char *bytes, unsigned long long size)
{
#if defined(_WIN32)
    // a seed is a few dozen bytes, which a ULONG counts
    return BCryptGenRandom(EMBED_NULL, bytes, (ULONG)size, BCRYPT_USE_SYSTEM_PREFERRED_RNG) == 0;
#else
    const int source = kernel_open("/dev/urandom", KERNEL_O_RDONLY | KERNEL_O_CLOEXEC, 0u);
    if (source < 0)
    {
        return 0;
    }
    unsigned long long got = 0ULL;
    while (got < size)
    {
        const kernel_ssize read_now = kernel_read(source, bytes + got, (embed_word)(size - got));
        if (read_now <= 0)
        {
            (void)kernel_close(source);
            return 0;
        }
        // a count read is positive here
        got += (unsigned long long)read_now;
    }
    return kernel_close(source) == 0;
#endif
}

// `count` pieces written as the file `path` through `<path>.part`, made durable and put in its place. Where `secret`
// is 1, the call protects the file from every reader but its owner. The answer is 1, or 0 where the write failed
static int ksg_written(const char *path, const unsigned char *const *pieces, const unsigned long long *sizes,
                       unsigned int count, int secret)
{
    static char s_part[KSG_PATH_MAX_LEN];
    if (!ksg_path_with(path, ".part", s_part))
    {
        return 0;
    }
    const long long file = platform_file_made(s_part);
    if (file < 0)
    {
        return 0;
    }
#if !defined(_WIN32)
    int whole = !secret || (kernel_chmod(s_part, KERNEL_S_IRUSR | KERNEL_S_IWUSR) == 0);
#else
    (void)secret;
    int whole = 1;
#endif
    for (unsigned int at = 0u; whole && (at < count); at += 1u)
    {
        whole = platform_file_put(file, pieces[at], sizes[at]);
    }
    whole = platform_file_closed(file) && whole && platform_file_placed(s_part, path);
    if (!whole)
    {
        (void)platform_file_removed(s_part);
    }
    return whole;
}

// a key k-file of `type` read into its scheme and its bytes, `bytes` of them max: the scheme, or EMBED_NULL with why
// reported
static const KsaScheme *ksg_key_read(const char *path, const char *type, int secret, unsigned char *bytes)
{
    unsigned char head[KREP_HEAD_BYTES];
    unsigned char stored_head[KREP_HEAD_BYTES];
    char tag[KSA_TAG_BYTES];
    ksg_head_of(type, head);
    PlatformFile *const file = platform_file_open(path, "rb");
    const int opened =
        (file != EMBED_NULL) &&
        (platform_file_read_items(stored_head, 1u, EMBED_SIZEOF(stored_head), file) == EMBED_SIZEOF(stored_head)) &&
        (EMBED_CALL(memor.cmp, MemoriaCfg, .src = stored_head, .other = head, .bytes = EMBED_SIZEOF(head)) == 0) &&
        (platform_file_read_items(tag, 1u, EMBED_SIZEOF(tag), file) == EMBED_SIZEOF(tag));
    const KsaScheme *const scheme = opened ? ksa_scheme_tagged(tag) : EMBED_NULL;
    const unsigned int count = (scheme == EMBED_NULL) ? 0u : (secret ? scheme->secret_bytes : scheme->key_bytes);
    const int read = (scheme != EMBED_NULL) && (platform_file_read_items(bytes, 1u, count, file) == count);
    if (file != EMBED_NULL)
    {
        (void)platform_file_close(file);
    }
    if (!read)
    {
        ksg_print(path);
        ksg_print(secret ? ": no secret key of a known scheme\n" : ": no public key of a known scheme\n");
        return EMBED_NULL;
    }
    return scheme;
}

int ksg_keys_made(const char *name, const char *secret_path, const char *public_path)
{
    const KsaScheme *const scheme = ksa_scheme_named(name);
    if (scheme == EMBED_NULL)
    {
        ksg_print(name);
        ksg_print(" is no scheme; the schemes are: ");
        ksg_print(ksa_scheme_names());
        ksg_print("\n");
        return 0;
    }
    unsigned char secret[KSA_SECRET_MAX];
    unsigned char key[KSA_KEY_MAX];
    if (!ksg_random(secret, scheme->secret_bytes))
    {
        ksg_print("the system gave no randomness for the key\n");
        return 0;
    }
    scheme->public_of(secret, key);
    unsigned char secret_head[KREP_HEAD_BYTES];
    unsigned char public_head[KREP_HEAD_BYTES];
    ksg_head_of(KSA_SECRET_TYPE, secret_head);
    ksg_head_of(KSA_PUBLIC_TYPE, public_head);
    const unsigned char *const secret_pieces[3] = {secret_head, (const unsigned char *)scheme->tag, secret};
    const unsigned long long secret_sizes[3] = {KREP_HEAD_BYTES, KSA_TAG_BYTES, scheme->secret_bytes};
    const unsigned char *const public_pieces[3] = {public_head, (const unsigned char *)scheme->tag, key};
    const unsigned long long public_sizes[3] = {KREP_HEAD_BYTES, KSA_TAG_BYTES, scheme->key_bytes};
    const int made = ksg_written(secret_path, secret_pieces, secret_sizes, 3u, 1) &&
                     ksg_written(public_path, public_pieces, public_sizes, 3u, 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = secret, .bytes = EMBED_SIZEOF(secret), .val = 0);
    if (!made)
    {
        ksg_print("the keys could not be written\n");
        return 0;
    }
    ksg_print(scheme->name);
    ksg_print(" keys made, the public key ");
    ksg_print_hex(key, scheme->key_bytes);
    ksg_print("\n");
    return 1;
}

int ksg_public_read(const char *public_path, KsaApproval *key)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = key, .bytes = EMBED_SIZEOF(*key), .val = 0);
    const KsaScheme *const scheme = ksg_key_read(public_path, KSA_PUBLIC_TYPE, 0, key->key);
    if (scheme == EMBED_NULL)
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = key->tag, .src = scheme->tag, .bytes = KSA_TAG_BYTES);
    key->key_bytes = scheme->key_bytes;
    return 1;
}

// the list beside `path` read into s_list, none where there is no list: 1, or 0 where one is there and not whole
static int ksg_list_read(const char *path)
{
    static char s_listed[KSG_PATH_MAX_LEN];
    s_list.count = 0ULL;
    PlatformFile *const file =
        ksg_path_with(path, KSA_SUFFIX, s_listed) ? platform_file_open(s_listed, "rb") : EMBED_NULL;
    if (file == EMBED_NULL)
    {
        return 1;
    }
    unsigned char head[KREP_HEAD_BYTES];
    unsigned char stored_head[KREP_HEAD_BYTES];
    unsigned char word[8];
    ksg_head_of(KSA_TYPE, head);
    int whole =
        (platform_file_read_items(stored_head, 1u, EMBED_SIZEOF(stored_head), file) == EMBED_SIZEOF(stored_head)) &&
        (EMBED_CALL(memor.cmp, MemoriaCfg, .src = stored_head, .other = head, .bytes = EMBED_SIZEOF(head)) == 0) &&
        (platform_file_read_items(word, 1u, EMBED_SIZEOF(word), file) == EMBED_SIZEOF(word));
    const unsigned long long count =
        whole ? EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = word, .width = MMGR_ENDIAN_64) : 0ULL;
    whole = whole && (count <= KSA_APPROVALS_MAX);
    for (unsigned long long at = 0ULL; whole && (at < count); at += 1ULL)
    {
        KsaApproval *const approval = &s_list.approval[at];
        unsigned char sizes[16];
        whole = (platform_file_read_items(approval->tag, 1u, KSA_TAG_BYTES, file) == KSA_TAG_BYTES) &&
                (platform_file_read_items(sizes, 1u, EMBED_SIZEOF(sizes), file) == EMBED_SIZEOF(sizes));
        const unsigned long long key_bytes =
            whole ? EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = sizes, .width = MMGR_ENDIAN_64) : 0ULL;
        const unsigned long long signature_bytes =
            whole ? EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = sizes + 8u, .width = MMGR_ENDIAN_64) : 0ULL;
        whole =
            whole && (key_bytes <= KSA_KEY_MAX) && (signature_bytes <= KSA_SIGNATURE_MAX) &&
            (platform_file_read_items(approval->key, 1u, (embed_word)key_bytes, file) == key_bytes) &&
            (platform_file_read_items(approval->signature, 1u, (embed_word)signature_bytes, file) == signature_bytes);
        // the checks just above bound each count at max KSA_KEY_MAX or KSA_SIGNATURE_MAX
        approval->key_bytes = (unsigned int)key_bytes;
        approval->signature_bytes = (unsigned int)signature_bytes;
    }
    (void)platform_file_close(file);
    s_list.count = whole ? count : 0ULL;
    return whole;
}

// s_list written as the list beside `path`: 1, or 0 where it was not
static int ksg_list_written(const char *path)
{
    static char s_listed[KSG_PATH_MAX_LEN];
    static unsigned char
        s_bytes[KREP_HEAD_BYTES + 8u + (KSA_APPROVALS_MAX * (KSA_TAG_BYTES + 16u + KSA_KEY_MAX + KSA_SIGNATURE_MAX))];
    if (!ksg_path_with(path, KSA_SUFFIX, s_listed))
    {
        return 0;
    }
    unsigned long long at = 0ULL;
    ksg_head_of(KSA_TYPE, s_bytes);
    at += KREP_HEAD_BYTES;
    (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = s_bytes + at, .val = s_list.count, .width = MMGR_ENDIAN_64);
    at += 8u;
    for (unsigned long long one = 0ULL; one < s_list.count; one += 1ULL)
    {
        const KsaApproval *const approval = &s_list.approval[one];
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_bytes + at, .src = approval->tag, .bytes = KSA_TAG_BYTES);
        at += KSA_TAG_BYTES;
        (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = s_bytes + at, .val = approval->key_bytes,
                         .width = MMGR_ENDIAN_64);
        (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = s_bytes + at + 8u, .val = approval->signature_bytes,
                         .width = MMGR_ENDIAN_64);
        at += 16u;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_bytes + at, .src = approval->key, .bytes = approval->key_bytes);
        at += approval->key_bytes;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_bytes + at, .src = approval->signature,
                   .bytes = approval->signature_bytes);
        at += approval->signature_bytes;
    }
    const unsigned char *const pieces[1] = {s_bytes};
    const unsigned long long sizes[1] = {at};
    return ksg_written(s_listed, pieces, sizes, 1u, 0);
}

// whether two approvals are by the same key
static int ksg_same_key(const KsaApproval *one, const KsaApproval *other)
{
    return (EMBED_CALL(memor.cmp, MemoriaCfg, .src = one->tag, .other = other->tag, .bytes = KSA_TAG_BYTES) == 0) &&
           (one->key_bytes == other->key_bytes) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = one->key, .other = other->key, .bytes = one->key_bytes) == 0);
}

int ksg_approval_added(const char *secret_path, const char *path, const unsigned char *trailer)
{
    unsigned char secret[KSA_SECRET_MAX];
    const KsaScheme *const scheme = ksg_key_read(secret_path, KSA_SECRET_TYPE, 1, secret);
    if (scheme == EMBED_NULL)
    {
        return 0;
    }
    KsaApproval approval;
    ksa_approved(scheme, secret, trailer, &approval);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = secret, .bytes = EMBED_SIZEOF(secret), .val = 0);
    if (!ksg_list_read(path))
    {
        ksg_print(path);
        ksg_print(": the list of approvals beside it is not whole\n");
        return 0;
    }
    unsigned long long at = 0ULL;
    while ((at < s_list.count) && !ksg_same_key(&s_list.approval[at], &approval))
    {
        at += 1ULL;
    }
    if (at == KSA_APPROVALS_MAX)
    {
        ksg_print(path);
        ksg_print(": its list contains ");
        ksg_print_number(KSA_APPROVALS_MAX);
        ksg_print(" approvals already\n");
        return 0;
    }
    s_list.approval[at] = approval;
    s_list.count += (at == s_list.count) ? 1ULL : 0ULL;
    if (!ksg_list_written(path))
    {
        ksg_print(path);
        ksg_print(": its list of approvals could not be written\n");
        return 0;
    }
    ksg_print("  approved by ");
    ksg_print(scheme->name);
    ksg_print(" ");
    ksg_print_hex(approval.key, approval.key_bytes);
    ksg_print("\n");
    return 1;
}

int ksg_approvals_checked(const char *path, const unsigned char *trailer, const KsaApproval *required,
                          unsigned int count)
{
    static int s_verified[KSA_APPROVALS_MAX];
    if (!ksg_list_read(path))
    {
        ksg_print("  the list of approvals beside it is not whole\n");
        return 0;
    }
    int whole = 1;
    for (unsigned long long at = 0ULL; at < s_list.count; at += 1ULL)
    {
        const KsaApproval *const approval = &s_list.approval[at];
        const KsaScheme *const scheme = ksa_scheme_tagged(approval->tag);
        s_verified[at] = (scheme != EMBED_NULL) && ksa_verify(approval, trailer);
        whole = whole && ((scheme == EMBED_NULL) || s_verified[at]);
        ksg_print("  approved by ");
        ksg_print((scheme != EMBED_NULL) ? scheme->name : "a scheme not known");
        ksg_print(" ");
        ksg_print_hex(approval->key, approval->key_bytes);
        ksg_print((scheme == EMBED_NULL) ? ": not verified\n" : (s_verified[at] ? ": valid\n" : ": not valid\n"));
        ksg_print_flush();
    }
    for (unsigned int one = 0u; one < count; one += 1u)
    {
        unsigned long long at = 0ULL;
        while ((at < s_list.count) && !(s_verified[at] && ksg_same_key(&s_list.approval[at], &required[one])))
        {
            at += 1ULL;
        }
        if (at == s_list.count)
        {
            whole = 0;
            ksg_print("  no approval is valid by the approver ");
            ksg_print_hex(required[one].key, required[one].key_bytes);
            ksg_print("\n");
            ksg_print_flush();
        }
    }
    if (s_list.count == 0ULL)
    {
        ksg_print("  no approvals\n");
    }
    return whole;
}
