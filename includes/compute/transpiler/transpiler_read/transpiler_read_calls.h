// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// transpiler_read_calls.h: the part of read.h that the platform and the shared headers under includes/ use.
// The engine includes it too
#ifndef TRANSPILER_READ_CALLS_H
#define TRANSPILER_READ_CALLS_H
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
        embed_word length;
    } TablesStep;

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
    int tables_set_read(TablesSet *set, const unsigned char *text, embed_word size);

    // The first class of `set` whose opcode field, read off the encoding `low` and `high`, is its opcode; EMBED_NULL
    // where none is. The call reads the opcode once for each layout of the opcode fields, then searches the opcodes of
    // the set
    const TablesClass *tables_class_of(const TablesSet *set, unsigned long long low, unsigned long long high);

    // The qualifiers of the encoding `low` and `high` of `class_`, each `.<name>`, in the order of the FORMAT, into
    // `text`, sized for `room`. A qualifier is the name of the value of its slash operand. The return is the count of
    // qualifiers written.
    //
    // The value comes from the field of the operand. Or it comes from the first row, in the order of the text, of the
    // table that a field writes the operand through. Where no field gives it and the operand has no default, it is the
    // value of the one choice of its list. A slash operand writes nothing where its value has no name or is its
    // default. It also writes nothing where none of these gives its value
    unsigned int tables_class_qualified(const TablesSet *set, const TablesClass *class_, unsigned long long low,
                                        unsigned long long high, char *text, embed_word room);

#ifdef __cplusplus
}
#endif

#endif
