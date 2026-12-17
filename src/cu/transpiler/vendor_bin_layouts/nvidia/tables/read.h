// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// read.h: the vendor's instruction set read. It gives each CLASS with its opcode and its fields by name, each a run of
// bits or several. Also its constant-bank operand where it contains one.
#ifndef TABLES_READ_H
#define TABLES_READ_H

#include "embed_types.h"

#ifdef __cplusplus
extern "C"
{
#endif

#define TABLES_NAME 48u
// the room of the name of a list, which passes the room of other names: the vendor names a list with up to 97 bytes,
// `MODE_128dp256bit_4dp256bit_..._4x32dp128bit`
#define TABLES_LIST_NAME 128u
#define TABLES_FIELD_RUNS 4u
// the room of the operand of a field and its terminator: the longest operand of the vendor's tables runs to 290 bytes,
// on sm_90
#define TABLES_FIELD_OPERAND 320u
// the room of the choices of a size list: the vendor's atomic operations list nine
#define TABLES_SIZES 16u
// the room of the text of a condition and its terminator: the longest condition of the vendor's tables runs to 2078
// bytes, on sm_90
#define TABLES_CONDITION_TEXT 2112u
#define TABLES_QUALIFIERS 16u
#define TABLES_ROW_VALUES 8u
#define TABLES_REFUSED 1024u
#define TABLES_FORMAT_OPERANDS 32u
// the room of the expression of a class's MASK_INSTR_PREDICATE and its terminator: the longest runs to 57 bytes, on
// sm_86
#define TABLES_MASK_TEXT 128u
// the room of a class's FORMAT text without its `$( ... )$` groups and its terminator: the longest runs to 473 bytes,
// on sm_86
#define TABLES_FORMAT_TEXT 768u

    // One slash operand of the FORMAT of a class after its opcode, `/SEM("WEAK"):sem`. It has the list that names its
    // choices and its default, empty where the FORMAT gives none. It also has the operand that the ENCODING writes it
    // from
    typedef struct
    {
        char list[TABLES_LIST_NAME];
        char standing[TABLES_NAME];
        char operand[TABLES_NAME];
    } TablesQualifier;

    // one choice of a list of the REGISTERS part, `"CONSTANT"=0`: the list, the name of the choice and its value
    typedef struct
    {
        char list[TABLES_LIST_NAME];
        char name[TABLES_NAME];
        unsigned long long value;
    } TablesChoice;

    // One row of a table of the TABLES part, `0 0 0 -> 4`. It has the table, the values of the row in their order, and
    // the value that the row gives
    typedef struct
    {
        char table[TABLES_NAME];
        unsigned long long value[TABLES_ROW_VALUES];
        unsigned int values;
        unsigned long long result;
    } TablesRow;

    // one run of bits of a field, `first` the low bit and `last` the high, of the 128
    typedef struct
    {
        unsigned int first;
        unsigned int last;
    } TablesBits;

    // one field of the ENCODING of a class, `BITS_<n>_<hi>_<lo>..._<name>=<operand>`. It has its runs in the order that
    // the line gives them, the high run first, and what goes in it. That is an operand of the FORMAT by name, or a
    // value that the class fixes, `*7`
    typedef struct
    {
        char name[TABLES_NAME];
        char operand[TABLES_FIELD_OPERAND];
        unsigned int runs;
        TablesBits run[TABLES_FIELD_RUNS];
        unsigned int width;
        int fixed;
        unsigned long long value;
        // The count of low bits of the operand that the field drops. `ConstBankAddress2(Sb_bank,Sb_addr)` writes
        // `Sb_addr` shifted right by 2. The operand is the value of the field shifted left by it
        unsigned int shift;
    } TablesField;

    // one CLASS: its name, its opcode as OPCODES gives it, and its fields. Where the FORMAT holds a `C:` operand, it
    // has the bank and offset fields of its constant-bank operand by name, empty where the FORMAT holds none. It has
    // the width in bits of the offset operand as the FORMAT gives it, `SImm(17)`, with its sign bit counted, 0 where
    // the FORMAT gives none
    typedef struct
    {
        char name[TABLES_NAME + 16u];
        unsigned long long opcode;
        // the fields of the class, one run of the fields of the set, and their count
        const TablesField *field;
        unsigned int fields;
        char bank[TABLES_NAME];
        char offset[TABLES_NAME];
        unsigned int offset_bits;
        // the size operand where the FORMAT holds one, `/SZ_U8_S8_U16_S16_32_64("32"):sz`. It has its name, and the
        // bytes that each value of its field reads, in the order that the FORMAT lists the choices. It is empty where
        // the FORMAT holds none
        char size[TABLES_NAME];
        unsigned int sizes;
        unsigned int size_bytes[TABLES_SIZES];
        // the size operand's list as the FORMAT names it, `SZ_U8_S8_U16_S16_32_64`, which a condition's constant
        // names a choice under, `SZ_U8_S8_U16_S16_32_64@"64"`; empty where the class contains no size operand
        char size_list[TABLES_LIST_NAME];
        // the CONDITIONS of the class on its registers and on its encoding. The first holds this place in the
        // conditions of the set, and the count follows it
        unsigned int condition_first;
        unsigned int conditions;
        // The bits of the encoding that the class does not use, which a legal encoding holds at zero. They are the
        // low word and the high word of the mask that the ENCODING names, `!imad__RRR_RRR_unused`, and that name. The
        // name is empty and the words are zero where the ENCODING names no mask
        char unused[TABLES_NAME + 24u];
        unsigned long long unused_low;
        unsigned long long unused_high;
        // the slash operands of the FORMAT after the opcode, in the order of the FORMAT
        TablesQualifier qualifier[TABLES_QUALIFIERS];
        unsigned int qualifiers;
        // Every operand of the FORMAT that names its list, `Register:Rd` or `UImm(3/0x7):src_rel_sb`, in the order of
        // the FORMAT. Its default is the text in the parentheses after the list. That is the text after the slash, a
        // quoted name with its quotes, or a bare name. It is empty where they give a width alone or are not there
        TablesQualifier format_operand[TABLES_FORMAT_OPERANDS];
        unsigned int format_operands;
        // The name of the last OPCODES line, `IMAD`, and the name that PROPERTIES gives the class,
        // `SIDL_NAMES@IMAD_Imm_Rc`, past its `@`. The second is empty where PROPERTIES gives none
        char mnemonic[TABLES_NAME];
        char sidl[TABLES_NAME];
        // The expression of PREDICATES `MASK_INSTR_PREDICATE`, with no `;`. The vendor prints no line for an encoding
        // where the expression is true. It is empty where the class gives none. The steps of the expression are a run
        // of the steps of the set, from `mask_step_first`. `mask_steps` is 0 where the class gives no mask
        char mask[TABLES_MASK_TEXT];
        unsigned int mask_step_first;
        unsigned int mask_steps;
        // the FORMAT text past `FORMAT `, its lines joined by a space and its `$( ... )$` groups left out
        char format[TABLES_FORMAT_TEXT];
        // 1 where the head is `ALTERNATE CLASS`. The vendor reads such a class from assembly text, and its
        // disassembler does not print an encoding by it
        int alternate;
    } TablesClass;

    // One condition of a class. It is an expression over the operands of the class that is true for a legal encoding.
    // The reader stores it as the text gives it, with no closing colon. `encoding` is 0 where the condition is on the
    // registers, under OOR_REG_ERROR or MISALIGNED_REG_ERROR. It is 1 where the condition is on the encoding, under
    // ILLEGAL_INSTR_ENCODING_ERROR or ILLEGAL_INSTR_ENCODING_SASS_ONLY_ERROR. The steps of the condition are a run of
    // the steps of the set, from `step_first`
    typedef struct
    {
        char text[TABLES_CONDITION_TEXT];
        int encoding;
        unsigned int step_first;
        unsigned int steps;
    } TablesClassCondition;

    // One step of a condition or a mask, which the reader compiles once from its text. The steps of an expression run
    // in order over a stack of values, and the last leaves the value of the expression.
    //
    // A step pushes a value: a number, a field of the encoding, or a value that a row of a table gives. Or it takes
    // values off the stack and pushes the value of an operation on them. `field` is the field that the step reads.
    // The first `length` bytes of the operand of the field name the table of a row, and `place` is the place of the
    // value in the row. The reader does not judge an expression where a step reads a row that the table does not hold
    typedef struct
    {
        unsigned int kind;
        unsigned int place;
        long long number;
        const TablesField *field;
        size_t length;
    } TablesStep;

    // An operand that the caller gives for an encoding of a class, and its value. The name is the operand's name in
    // the FORMAT, `Rd`, or the name of its modifier, `Pg@not`
    typedef struct
    {
        const char *operand;
        unsigned long long value;
    } TablesGiven;

    // The opcode of one class that has an opcode field. It has the field, the opcode that OPCODES gives, and the place
    // of the class in its set. `layout_end` is the place after the last entry whose field has the same runs
    typedef struct
    {
        const TablesField *field;
        unsigned long long value;
        unsigned int place;
        unsigned int layout_end;
    } TablesOpcode;

    // The classes of an instruction set. Then the choices of each list that an operand of a class names, in the order
    // of the list and the value. Then the rows of each table that a field of a class writes through. They are in the
    // order of the table and the value that the row gives. Choices of one value, and rows that give one value, keep
    // the order of the text. Where the reader refused the text, the line that passed a bound is in `refused`.
    //
    // Then the conditions on the registers of every class and the fields of every class, each in the order of the
    // text. The conditions of one class are one run, and so are its fields.
    //
    // Then the opcodes of the classes with an opcode field. They are in the order of the runs of the field, then the
    // opcode, then the place of the class. Last are the steps of every condition and every mask, compiled once from
    // their text. The steps of one condition or one mask are one run
    typedef struct TablesSetTag
    {
        TablesClass *class_;
        unsigned int count;
        unsigned int room;
        TablesChoice *choice;
        unsigned int choices;
        TablesRow *row;
        unsigned int rows;
        char refused[TABLES_REFUSED];
        TablesClassCondition *condition;
        unsigned int conditions;
        TablesField *field;
        unsigned int fields;
        TablesOpcode *opcode;
        unsigned int opcodes;
        TablesStep *step;
        unsigned int steps;
    } TablesSet;

    // Every CLASS of the instruction set `text`, `size` long, read into `set`. The set also gets the choices and the
    // rows that its operands and fields need. It gets the conditions of each class on its registers, and the opcodes
    // of its classes. The return is 1, or 0 where there was no memory or where a part of the text passed a bound.
    //
    // The parts are a name, a row, a field, a condition and the operands of a FORMAT. A field whose width is not the
    // width of its runs also passes a bound. A part past a bound puts its line in `set->refused`, and the set holds
    // what the reader read before. The opcodes of a refused text are those of the classes that the set holds
    int tables_set_read(TablesSet *set, const unsigned char *text, size_t size);

    void tables_set_freed(TablesSet *set);

    // The class of `set` named `name`, or NULL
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
    // tables_class_legal. It is 0 otherwise, with `low` and `high` as they were. Where `failed` is not NULL, it then
    // points at the name of the field that took no value or the text of the condition that failed
    int tables_class_encoded(const TablesSet *set, const TablesClass *class_, const TablesGiven *given,
                             unsigned int givens, unsigned long long *low, unsigned long long *high,
                             const char **failed);

    // The field of `class_` named `name`, or NULL
    const TablesField *tables_field_named(const TablesClass *class_, const char *name);

    // The field of `class_` written from the FORMAT's operand `operand`, the first where several are, or NULL
    const TablesField *tables_field_by_operand(const TablesClass *class_, const char *operand);

    // The value of `field` read off the encoding `low` and `high`, its runs taken high to low
    unsigned long long tables_field_read(const TablesField *field, unsigned long long low, unsigned long long high);

    // `value` written into `field` of the encoding `low` and `high`, its runs taken high to low
    void tables_field_write(const TablesField *field, unsigned long long *low, unsigned long long *high,
                            unsigned long long value);

    // The first class of `set` whose opcode field, read off the encoding `low` and `high`, is its opcode; NULL
    // where none is. The call reads the opcode once for each layout of the opcode fields, then searches the opcodes of
    // the set
    const TablesClass *tables_class_of(const TablesSet *set, unsigned long long low, unsigned long long high);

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
    // `failed` where `failed` is not NULL.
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

    // The judgment of an encoding by the tables. `class_` is the class that tables_encoding_judged keeps, and NULL
    // where no class reads it. `broken` holds the TABLES_RULE_ bits that the encoding breaks under that
    // class, and is 0 where it breaks none. REGISTER and ENCODING are in it only where the caller judges by one of
    // them. `unjudged` counts the conditions of the class that the reader cannot judge. `failed` is the name of the
    // first field or the text of the first condition that broke a rule, or NULL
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
                               size_t room);

    // The qualifiers of the encoding `low` and `high` of `class_`, each `.<name>`, in the order of the FORMAT, into
    // `text`, sized for `room`. A qualifier is the name of the value of its slash operand. The return is the count of
    // qualifiers written.
    //
    // The value comes from the field of the operand. Or it comes from the first row, in the order of the text, of the
    // table that a field writes the operand through. Where no field gives it and the operand has no default, it is the
    // value of the one choice of its list. A slash operand writes nothing where its value has no name or is its
    // default. It also writes nothing where none of these gives its value
    unsigned int tables_class_qualified(const TablesSet *set, const TablesClass *class_, unsigned long long low,
                                        unsigned long long high, char *text, size_t room);

    // The name of the value of the slash operand `qualifier` of `class_` in the encoding `low` and `high`, as
    // tables_class_qualified gives it. NULL where the value has no name, is its default, or where nothing gives it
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

    // The name of the value `value` in the list `list`, the last of its names in the order of the text. NULL where the
    // list names no choice of the value
    const char *tables_choice_name(const TablesSet *set, const char *list, unsigned long long value);

    // The value of the choice of the list `list` named by the `length` bytes at `name`, through `value`. 1, or 0 where
    // the list names no such choice
    int tables_choice_valued(const TablesSet *set, const char *list, const char *name, size_t length,
                             unsigned long long *value);

    // The rows of the table named by the `length` bytes at `table`, one run in the order of their results, through
    // `first`. The return is their count, 0 where the set holds no row of the table
    unsigned int tables_rows_of(const TablesSet *set, const char *table, size_t length, const TablesRow **first);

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
                                          char *text, size_t room);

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
