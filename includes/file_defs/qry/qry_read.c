// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// qry_read.c: a .qry's records read where they lie, each checked against its CRC
#include "qry_read.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

#include "../../codecs/crc/crc_key.h"

static const unsigned long long s_crc_table[256] = CRC_KEY_TABLE;

unsigned long long qry_record_crc(const unsigned char *bytes, unsigned long long size)
{
    unsigned long long crc = ~0ULL;
    for (unsigned long long at = 0ULL; at < size; at += 1ULL)
    {
        crc = s_crc_table[(crc ^ bytes[at]) & 0xffULL] ^ (crc >> 8u);
    }
    return ~crc;
}

int qry_record_read(const unsigned char *bytes, unsigned long long size, unsigned long long *at,
                    const QryRecord **record)
{
    QryRecord head;
    if ((*at > size) || ((size - *at) < EMBED_SIZEOF(head)))
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &head, .src = bytes + *at, .bytes = EMBED_SIZEOF(head));
    const unsigned long long whole = QRY_RECORD_BYTES(head.name_length, head.blob_length);
    if ((head.name_length == 0u) || (head.name_length > QRY_NAME_MAX_LEN) || (head.blob_length > size) ||
        (whole > (size - *at)))
    {
        return 0;
    }
    unsigned long long stored_crc = 0ULL;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &stored_crc, .src = bytes + *at + whole - 8ULL,
               .bytes = EMBED_SIZEOF(stored_crc));
    if (qry_record_crc(bytes + *at, whole - 8ULL) != stored_crc)
    {
        return 0;
    }
    *record = (const QryRecord *)(bytes + *at);
    *at += whole;
    return 1;
}

int qry_name_file(const char *name, unsigned int length)
{
    return (length != 0u) && (name[0] != '/') && (name[0] != QRY_ADDED) && (name[0] != QRY_HANDED) &&
           (name[0] != QRY_LET_GO) &&
           (EMBED_CALL(memor.chr, MemoriaCfg, .src = name, .bytes = length, .val = '/') != EMBED_NULL) &&
           (EMBED_CALL(memor.chr, MemoriaCfg, .src = name, .bytes = length, .val = ':') == EMBED_NULL) &&
           (EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = name, .cap = length, .other = "..",
                       .other_cap = EMBED_SIZEOF(".."), .ci = EMBED_FALSE) == EMBED_NULL);
}

int qry_record_file(const QryRecord *record, const char **file, unsigned int *length)
{
    const char *const name = QRY_RECORD_NAME(record);
    const int marked = (record->name_length >= 2u) && ((name[0] == QRY_HANDED) || (name[0] == QRY_ADDED));
    *file = marked ? (name + 1) : name;
    *length = marked ? (record->name_length - 1u) : record->name_length;
    return qry_name_file(*file, *length);
}
