// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// read.h: the vendor's instruction set read. It gives each CLASS with its opcode and its fields by name, each a run of
// bits or several. Also its constant-bank operand where it contains one.
#ifndef TABLES_READ_H
#define TABLES_READ_H

#include "../../../../../../includes/compute/transpiler/transpiler_read/transpiler_read_calls.h"
#include "embed_types.h"

#ifdef __cplusplus
extern "C"
{
#endif

    // An operand that the caller gives for an encoding of a class, and its value. The name is the operand's name in
    // the FORMAT, `Rd`, or the name of its modifier, `Pg@not`
    typedef struct
    {
        const char *operand;
        unsigned long long value;
    } TablesGiven;

    void tables_set_freed(TablesSet *set);

    // The class of `set` named `name`, or EMBED_NULL
    const TablesClass *tables_class_named(const TablesSet *set, const char *name);

    // The encoding of `class_` of `set`, with the operands `given`, `givens` of them, into `low` and `high`.
    //
    // Each field takes a value. The opcode field takes the opcode, and a fixed field its value. A field fixed at an
    // operand, `*Ra`, and a field of an operand take the value of the operand. A call of a table takes the result of
    // the row that holds the values of the arguments.
    //
    // An operand takes the value that the caller gives. Where the caller gives none, a modifier takes 0, and
    // any other operand takes the default of the FORMAT. That is a number, or the choice of its list that the default
    // names. The offset of a constant operand drops the low bits that its field does not store.
    //
    // The return is 1 where every field takes a value inside its bits and the encoding is legal by
    // tables_class_legal. It is 0 otherwise, with `low` and `high` as they were. Where `failed` is not EMBED_NULL, it
    // then points at the name of the field that took no value or the text of the condition that failed
    int tables_class_encoded(const TablesSet *set, const TablesClass *class_, const TablesGiven *given,
                             unsigned int givens, unsigned long long *low, unsigned long long *high,
                             const char **failed);

    // The field of `class_` named `name`, or EMBED_NULL
    const TablesField *tables_field_named(const TablesClass *class_, const char *name);

    // The field of `class_` written from the FORMAT's operand `operand`, the first where several are, or EMBED_NULL
    const TablesField *tables_field_by_operand(const TablesClass *class_, const char *operand);

    // The value of `field` read off the encoding `low` and `high`, its runs taken high to low
    unsigned long long tables_field_read(const TablesField *field, unsigned long long low, unsigned long long high);

    // `value` written into `field` of the encoding `low` and `high`, its runs taken high to low
    void tables_field_write(const TablesField *field, unsigned long long *low, unsigned long long *high,
                            unsigned long long value);

    // The bytes a read of `class_` takes in the encoding `low` and `high`: the choice its size operand's field stores,
    // as the FORMAT lists the choices. Four where the class names no size operand or the field stores a choice past
    // the list
    unsigned int tables_class_bytes(const TablesClass *class_, unsigned long long low, unsigned long long high);

    // The byte offset into the constant bank that the encoding `low` and `high` of `class_` reads. It is the value of
    // the offset field, scaled by the bits that the field leaves below the operand magnitude. The operand is `SImm(n)`
    // with its sign
    unsigned long long tables_class_offset(const TablesClass *class_, unsigned long long low, unsigned long long high);

    // Whether the encoding `low` and `high` meets every register condition of `class_` in `set`. The return is 1 where
    // each is true, or is one that this reader cannot judge. It is 0 where one fails, with the text of that one through
    // `failed` where `failed` is not EMBED_NULL.
    //
    // The reader judges a condition over the fields of the class by operand. It also uses the own constants of the
    // registers: RZ, R<n>, URZ, UR<n>, PT and UPT. It also uses the register counts %MAX_REG_COUNT and
    // %MAX_UNIFORM_REG_COUNT, and the choices of the size operand under its list. It does not judge one that names a
    // thing outside these
    int tables_class_legal(const TablesSet *set, const TablesClass *class_, unsigned long long low,
                           unsigned long long high, const char **failed);
    // The rules of the tables that an encoding can break under a class, one bit each. UNUSED: the encoding holds a 1
    // in a bit that the class does not use. FIXED: a field that the class fixes at a number, `=0`, holds another.
    // STARRED: a field that the class writes with a star and an operand, `=*hilo` or `=*Ra`, holds another value.
    // CHOICE: a field holds a value that the list of its operand does not name.
    //
    // ROW: a field written through a table holds a value that no row of the table gives. REGISTER and ENCODING: a
    // condition on the registers or on the encoding is false. NO_CLASS: the opcode of no class reads the encoding.
    // DEFAULT: a field that the class writes with a star and a number, `=*7`, holds another
#define TABLES_RULE_UNUSED 0x01u
#define TABLES_RULE_FIXED 0x02u
#define TABLES_RULE_STARRED 0x04u
#define TABLES_RULE_CHOICE 0x08u
#define TABLES_RULE_ROW 0x10u
#define TABLES_RULE_REGISTER 0x20u
#define TABLES_RULE_ENCODING 0x40u
#define TABLES_RULE_NO_CLASS 0x80u
#define TABLES_RULE_DEFAULT 0x100u

// every rule above
#define TABLES_RULES_EVERY 0x1ffu

    // The judgment of an encoding by the tables. `class_` is the class that tables_encoding_judged keeps, and
    // EMBED_NULL where no class reads it. `broken` holds the TABLES_RULE_ bits that the encoding breaks under that
    // class, and is 0 where it breaks none. REGISTER and ENCODING are in it only where the caller judges by one of
    // them. `unjudged` counts the conditions of the class that the reader cannot judge. `failed` is the name of the
    // first field or the text of the first condition that broke a rule, or EMBED_NULL
    typedef struct
    {
        const TablesClass *class_;
        unsigned int broken;
        unsigned int unjudged;
        const char *failed;
    } TablesJudgment;

    // The encoding `low` and `high` judged by every class of `set` whose opcode reads it, into `judgment`. The rules
    // `rules` make an encoding illegal. The call keeps the class that the vendor's disassembler reads it by. That is
    // the first class in the text that breaks none of `rules`, and the vendor reads no encoding by an alternate class.
    // Where each class breaks one, the call keeps the class that breaks the fewest of them, and then the fewest of the
    // other rules. The call judges the conditions only where `rules` holds REGISTER or ENCODING
    void tables_encoding_judged(const TablesSet *set, unsigned long long low, unsigned long long high,
                                unsigned int rules, TablesJudgment *judgment);

    // The values of the run of `width` bits from bit `first` that tables_encoding_judged reads legal under `rules`.
    // The other bits are those of the encoding `low` and `high`. Bit `v` of the return holds 1 where the encoding with
    // `v` in the run is legal. The run is at most 6 bits wide, and its values fit the 64 bits of the return. The call
    // judges once each field that the value does not change
    unsigned long long tables_values_legal(const TablesSet *set, unsigned long long low, unsigned long long high,
                                           unsigned int first, unsigned int width, unsigned int rules);

    // The encoding `low` and `high` judged by `class_` alone under every rule, into `judgment`. 1, or 0 where the
    // opcode of the class does not read the encoding
    int tables_class_judged(const TablesSet *set, const TablesClass *class_, unsigned long long low,
                            unsigned long long high, TablesJudgment *judgment);

    // The encoding `low` and `high`, described in one line into `text`, sized for `room`. It has the name of its class,
    // or `-` where the opcode of no class reads it. Where the class reads the constant bank, it has the bank, the byte
    // offset and the bytes read. The return is 1 where a class reads it, 0 where none does
    int tables_class_described(const TablesSet *set, unsigned long long low, unsigned long long high, char *text,
                               embed_word room);

    // The name of the value of the slash operand `qualifier` of `class_` in the encoding `low` and `high`, as
    // tables_class_qualified gives it. EMBED_NULL where the value has no name, is its default, or where nothing gives
    // it
    const char *tables_qualifier_named(const TablesSet *set, const TablesClass *class_,
                                       const TablesQualifier *qualifier, unsigned long long low,
                                       unsigned long long high);

    // The value of the operand `operand` of `class_` in the encoding `low` and `high`, `Ra` or `Pg@not`, through
    // `value`. A field of the operand gives it, or the first row of the table that a field writes the operand through.
    // 1, or 0 where neither gives it
    int tables_operand_read(const TablesSet *set, const TablesClass *class_, const char *operand,
                            unsigned long long low, unsigned long long high, unsigned long long *value);

    // A list while its lines give its choices: its name, and the value of the next choice that gives no value of its
    // own
    typedef struct
    {
        char list[TABLES_LIST_NAME];
        unsigned long long next;
    } TablesChoicesOpen;

    // The choices that `text` gives to the list `open->list`, with a comma between two choices (choices.c). A choice is
    // a name in quotes or a name with no quotes, `"CONSTANT"` or `PF1.5`. A range after a name, `SR(0..255)`, names a
    // choice for each index. A value after `=` or `*=` is a number or a range of the same count, `=(24..27)`. A choice
    // with no value takes the value after the choice before it.
    //
    // The call counts them into `set->choices`, and writes
    // them into `set->choice` where `fill` is 1. `*more` is 1 where the text ends before the `;` that closes the list.
    // The return is 1, or 0 where a choice does not read or a name passes its bound
    int tables_choices_given(TablesSet *set, const char *text, TablesChoicesOpen *open, int fill, int *more);

    // The choices of the list `list` of `set`, one run in the order of their values, through `first`. The return is
    // their count, 0 where the set holds no choice of the list
    unsigned int tables_choices_of(const TablesSet *set, const char *list, const TablesChoice **first);

    // The name of the value `value` in the list `list`, the last of its names in the order of the text. EMBED_NULL
    // where the list names no choice of the value
    const char *tables_choice_name(const TablesSet *set, const char *list, unsigned long long value);

    // The value of the choice of the list `list` named by the `length` bytes at `name`, through `value`. 1, or 0 where
    // the list names no such choice
    int tables_choice_valued(const TablesSet *set, const char *list, const char *name, embed_word length,
                             unsigned long long *value);

    // The rows of the table named by the `length` bytes at `table`, one run in the order of their results, through
    // `first`. The return is their count, 0 where the set holds no row of the table
    unsigned int tables_rows_of(const TablesSet *set, const char *table, embed_word length, const TablesRow **first);

    // 1 where the MASK_INSTR_PREDICATE of `class_` is true for the encoding `low` and `high`. The vendor then prints no
    // line for it. 0 where the class gives no mask, the mask is false, or the reader cannot judge it
    int tables_class_masked(const TablesSet *set, const TablesClass *class_, unsigned long long low,
                            unsigned long long high);

    // the rules of the tables that the vendor's disassembler stops at: FIXED, STARRED, ROW and NO_CLASS
#define TABLES_PRINT_RULES (TABLES_RULE_FIXED | TABLES_RULE_STARRED | TABLES_RULE_ROW | TABLES_RULE_NO_CLASS)

    // What the vendor's disassembler gives for an encoding: a line of text, no line, or a stop at an illegal
    // instruction. PAST is a refusal: the line needs more than the room that the caller gives
    typedef enum
    {
        TABLES_PRINTED_TEXT = 0,
        TABLES_PRINTED_SILENT = 1,
        TABLES_PRINTED_ILLEGAL = 2,
        TABLES_PRINTED_PAST = 3
    } TablesPrinted;

    // The encoding `low` and `high` printed into `text`, sized for `room`, as the vendor's disassembler prints it.
    //
    // The encoding is illegal where it breaks a rule of TABLES_PRINT_RULES under every class that reads it. It is
    // silent where the mask of its class is true. Else `text` holds its line. That is the guard, the operation with
    // its qualifiers, and the operands of the FORMAT in their order. `text` is empty where the encoding is illegal or
    // silent.
    //
    // The return is PAST where the line does not fit in `room`, and `text` then holds no whole line
    TablesPrinted tables_encoding_printed(const TablesSet *set, unsigned long long low, unsigned long long high,
                                          char *text, embed_word room);

    // The encoding `variant` of the class at `place` of `set` for the known-answer check, into `low` and `high`. The
    // tables give each field its value. A field of an operand takes a value that `variant` and `place` fix.
    //
    // The return is 1 where the encoding is legal under TABLES_PRINT_RULES. The judgment can read it as an earlier
    // class of the same opcode, and the check then holds that choice too. The return is 2 where the encoding is
    // illegal, and the check then holds the stop. It is 0 where the class has no opcode field
    int tables_known_answer_encoded(const TablesSet *set, unsigned int place, unsigned int variant,
                                    unsigned long long *low, unsigned long long *high);

#ifdef __cplusplus
}
#endif

#endif
