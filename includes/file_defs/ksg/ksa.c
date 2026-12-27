// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// ksa.c: the table of the schemes of the approvals of a seal, and an approval made and verified, as ksa.h lays them
// out. Each scheme signs KSA_CONTEXT and then the seal's trailer
#include "ksa.h"
#include "../../platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

#include "../../codecs/ed25519/ed25519.h"

_Static_assert(ED25519_SEED_BYTES <= KSA_SECRET_MAX, "an Ed25519 seed fits a ksa secret");
_Static_assert(ED25519_PUBLIC_BYTES <= KSA_KEY_MAX, "an Ed25519 public key fits a ksa key");
_Static_assert(ED25519_SIGNATURE_BYTES <= KSA_SIGNATURE_MAX, "an Ed25519 signature fits a ksa signature");

// the bytes a scheme signs: KSA_CONTEXT, then the seal's trailer
#define KSA_MESSAGE_BYTES ((EMBED_SIZEOF(KSA_CONTEXT) - 1u) + KSG_TRAILER_BYTES)

static void ksa_ed25519_public_of(const unsigned char *secret, unsigned char *key)
{
    ed25519_public_of(secret, key);
}

static void ksa_ed25519_signed(const unsigned char *secret, const unsigned char *key, const void *message,
                               embed_word bytes, unsigned char *signature)
{
    ed25519_signed(secret, key, message, bytes, signature);
}

static int ksa_ed25519_verify(const unsigned char *key, const void *message, embed_word bytes,
                              const unsigned char *signature)
{
    return ed25519_verify(key, message, bytes, signature);
}

// the schemes that make an approval, one row each
static const KsaScheme s_schemes[] = {
    {{'E', 'D', '2', '5'},
     "ed25519",
     ED25519_SEED_BYTES,
     ED25519_PUBLIC_BYTES,
     ED25519_SIGNATURE_BYTES,
     ksa_ed25519_public_of,
     ksa_ed25519_signed,
     ksa_ed25519_verify},
};

#define KSA_SCHEMES (EMBED_SIZEOF(s_schemes) / EMBED_SIZEOF(s_schemes[0]))

// the message a scheme signs for the seal whose trailer is `trailer`, into `message`
static void ksa_message(const unsigned char *trailer, unsigned char *message)
{
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = message, .src = KSA_CONTEXT, .bytes = EMBED_SIZEOF(KSA_CONTEXT) - 1u);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = message + (EMBED_SIZEOF(KSA_CONTEXT) - 1u), .src = trailer,
               .bytes = KSG_TRAILER_BYTES);
}

const KsaScheme *ksa_scheme_named(const char *name)
{
    for (unsigned int at = 0u; at < KSA_SCHEMES; at += 1u)
    {
        if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_schemes[at].name, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = name, .ci = EMBED_FALSE))
        {
            return &s_schemes[at];
        }
    }
    return EMBED_NULL;
}

const KsaScheme *ksa_scheme_tagged(const char *tag)
{
    for (unsigned int at = 0u; at < KSA_SCHEMES; at += 1u)
    {
        if (EMBED_CALL(memor.cmp, MemoriaCfg, .src = s_schemes[at].tag, .other = tag, .bytes = KSA_TAG_BYTES) == 0)
        {
            return &s_schemes[at];
        }
    }
    return EMBED_NULL;
}

const char *ksa_scheme_names(void)
{
    static char s_names[256];
    embed_word used = 0u;
    for (unsigned int at = 0u; at < KSA_SCHEMES; at += 1u)
    {
        const embed_word length =
            EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = s_schemes[at].name, .cap = PLATFORM_TEXT_TO_TERMINATOR);
        if ((used + length + 2u) > EMBED_SIZEOF(s_names))
        {
            break;
        }
        if (used > 0u)
        {
            s_names[used] = ' ';
            used += 1u;
        }
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_names + used, .src = s_schemes[at].name, .bytes = length);
        used += length;
    }
    s_names[used] = '\0';
    return s_names;
}

void ksa_approved(const KsaScheme *scheme, const unsigned char *secret, const unsigned char *trailer,
                  KsaApproval *approval)
{
    unsigned char message[KSA_MESSAGE_BYTES];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = approval, .bytes = EMBED_SIZEOF(*approval), .val = 0);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = approval->tag, .src = scheme->tag, .bytes = KSA_TAG_BYTES);
    approval->key_bytes = scheme->key_bytes;
    approval->signature_bytes = scheme->signature_bytes;
    scheme->public_of(secret, approval->key);
    ksa_message(trailer, message);
    scheme->signed_with(secret, approval->key, message, EMBED_SIZEOF(message), approval->signature);
}

int ksa_verify(const KsaApproval *approval, const unsigned char *trailer)
{
    const KsaScheme *const scheme = ksa_scheme_tagged(approval->tag);
    if ((scheme == EMBED_NULL) || (approval->key_bytes != scheme->key_bytes) ||
        (approval->signature_bytes != scheme->signature_bytes))
    {
        return 0;
    }
    unsigned char message[KSA_MESSAGE_BYTES];
    ksa_message(trailer, message);
    return scheme->verify(approval->key, message, EMBED_SIZEOF(message), approval->signature);
}
