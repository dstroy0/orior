// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// fixed_read.h: what a register contains at the probe place, read from its values over the cases. It is in C for the
// fixed mode's queries and for the check that checks them (Open 6.2).
#ifndef FIXED_READ_H
#define FIXED_READ_H

#ifdef __cplusplus
extern "C"
{
#endif

    // what a register's values over the cases show it contains at the probe place
    typedef enum
    {
        FIXED_NOTHING,
        FIXED_LANE_NUMBER,
        FIXED_RECORD,
        FIXED_INDEX,
        FIXED_CASE_WORD_0,
        FIXED_CASE_WORD_1
    } FixedType;

    // The type of the values `values`, one a case and case t on thread t, read against the host's thread number and the
    // case's words `first` and `second`. A store of 32 bits leaves the record's low word, and the read takes each value
    // at that width. The lane's number where every value is its case's number. A case word where every value is it. The
    // record where the values step 16 a case and the index where they step 32, each the low word of an address. Nothing
    // where they are 0, one constant, or fewer than two
    static inline FixedType fixed_type(const unsigned long long *values, const unsigned int *first,
                                       const unsigned int *second, unsigned int cases)
    {
        if (cases < 2u)
        {
            return FIXED_NOTHING;
        }
        int lane = 1;
        int word_0 = 1;
        int word_1 = 1;
        int record = 1;
        int index = 1;
        for (unsigned int at = 0u; at < cases; at += 1u)
        {
            // the store is 32 bits wide: the value is the low word of what the register contained
            const unsigned int value = (unsigned int)(values[at] & 0xffffffffULL);
            lane = lane && (value == at);
            word_0 = word_0 && (value == first[at]);
            word_1 = word_1 && (value == second[at]);
            if ((at + 1u) < cases)
            {
                // the step between two cases' values, at the width the store leaves them
                const unsigned int step = (unsigned int)((values[at + 1u] - values[at]) & 0xffffffffULL);
                record = record && (step == 16u);
                index = index && (step == 32u);
            }
        }
        return lane     ? FIXED_LANE_NUMBER
               : word_0 ? FIXED_CASE_WORD_0
               : word_1 ? FIXED_CASE_WORD_1
               : record ? FIXED_RECORD
               : index  ? FIXED_INDEX
                        : FIXED_NOTHING;
    }

    // the question the mode writes a type's row under, `run answers <n> <question>`, and empty where the type has no
    // fixed register
    static inline const char *fixed_type_question(FixedType type)
    {
        switch (type)
        {
        case FIXED_LANE_NUMBER:
            return "fixed lane_number";
        case FIXED_RECORD:
            return "fixed record";
        case FIXED_INDEX:
            return "fixed index";
        case FIXED_CASE_WORD_0:
            return "case word 0";
        case FIXED_CASE_WORD_1:
            return "case word 1";
        default:
            return "";
        }
    }

#ifdef __cplusplus
}
#endif

#endif
