// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// seed.c: the seeds that the vendor's instruction set gives where a listing of its compiler writes none (seed.h)
#include "seed.h"

int tables_wide_parameter_seeded(const TablesSet *set, unsigned long long *low, unsigned long long *high,
                                 const char **failed)
{
    const TablesClass *const class_ = tables_class_named(set, TABLES_SEED_PARAMETER_CLASS);
    if (class_ == EMBED_NULL)
    {
        if (failed != EMBED_NULL)
        {
            *failed = TABLES_SEED_PARAMETER_CLASS;
        }
        return 0;
    }
    // the value of the size field is the place of its choice in the list, and the list gives the bytes of each
    unsigned int size = 0u;
    while ((size < class_->sizes) && (class_->size_bytes[size] != TABLES_SEED_PARAMETER_BYTES))
    {
        size += 1u;
    }
    if (size == class_->sizes)
    {
        if (failed != EMBED_NULL)
        {
            *failed = TABLES_SEED_PARAMETER_CLASS;
        }
        return 0;
    }
    const TablesGiven given[3] = {{"Rd", TABLES_SEED_PARAMETER_REGISTER},
                                  {class_->size, (unsigned long long)size},
                                  {class_->offset, TABLES_SEED_PARAMETER_PLACE}};
    return tables_class_encoded(set, class_, given, 3u, low, high, failed);
}
