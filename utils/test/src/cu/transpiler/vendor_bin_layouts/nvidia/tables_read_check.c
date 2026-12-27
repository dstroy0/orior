// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// tables_read_check.c: the vendor's instruction set read: its classes, their opcodes and fields, the class an
// encoding belongs to, and the qualifiers that an encoding writes
//
//   classes     The reader reads every CLASS of the text with its name and its opcode. The opcode is the leading
//               bits that the OPCODES line gives. An ALTERNATE CLASS is a class of its own.
//
//   fields      A field is its runs of bits high to low and the operand that goes in it. A value that the class
//               fixes reads as such. A field of two runs reads and writes across both.
//
//   constant    A FORMAT with a `C:` operand names its bank and offset fields. A FORMAT with none names none.
//
//   class of    An encoding belongs to the first class whose opcode field reads as its opcode. It belongs to none
//               where no opcode field does.
//
//   opcodes     The set keeps the opcode of each class with an opcode field. Classes can lay out their opcodes in
//               other bits, and two classes can have one opcode. The class of an encoding is then the first in the
//               text.
//
//   qualifiers  The reader reads the slash operands of a FORMAT after its opcode, with their lists, defaults and
//               operands. An encoding writes the name of each value that is not the default. The value comes from
//               the field of the operand or from the first row of a table. Else the one choice of its list gives it.
//
//   refused     A name past its bound refuses the text, with the line in `refused`. The set then keeps no choice
//               and no row.
//
//   encoded     The reader builds an encoding of a class from its fields. A field takes the opcode, its fixed value,
//               a given operand, or the default that the FORMAT gives the operand. It can also take the row of a table
//               that the field writes through. The vendor's LDC of R6 from c[0x0][0x160] encodes as nvdisasm reads
//               it. These refuse the encoding: an operand with no value, a value past its field, a call with no row
//               and an illegal register. The refusal names the field or the condition.
//
//   seeded      The seed of a wide parameter is that LDC, and a set without its class gives no seed.
//
//     tables_read_check
#include "../../../../../../../includes/platform/platform.h"
#include "../../../../../../../src/cu/transpiler/vendor_bin_layouts/nvidia/tables/read.h"
#include "../../../../../../../src/cu/transpiler/vendor_bin_layouts/nvidia/tables/seed.h"

#include "cellularum_laboro/cellularum_laboro.h"

static unsigned int s_checks = 0u;
static unsigned int s_failed = 0u;

static void check_that(int passed, const char *what)
{
    s_checks += 1u;
    if (passed == 0)
    {
        s_failed += 1u;
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  FAILED: ");
            mmgr_line_put(output_line, what);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }
}

// The vendor's text: the choice lists and the tables before the classes, then three classes. The classes are a move of
// an immediate, a load off the constant bank and a global load with its qualifiers. The global load writes three of
// its qualifiers through one field and the rows of a table, as the vendor's LDG does
static const char s_text[] =
    "ARCHITECTURE \"Test\"\n"
    "\n"
    "REGISTERS\n"
    "E \"noe\"=0 , \"E\"=1;\n"
    "SEM \"CONSTANT\"=0 , \"WEAK\"=1 , \"STRONG\"=2 , \"MMIO\"=3;\n"
    "SCO \"nosco\"=0 , \"CTA\"=1 , \"SM\"=2 , \"VC\"=3 , \"GPU\"=4 , \"SYS\"=5;\n"
    "PRIVATE \"noprivate\" , \"PRIVATE\";\n"
    "SZ_U8_S8_U16_S16_32_64 \"U8\"=0 , \"S8\"=1 , \"U16\"=2 , \"S16\"=3 , \"_32\"=4 , \"32\"=4 , \"_64\"=5 , "
    "\"64\"=5 , \"INVALID6\"=6 , \"INVALID7\"=7;\n"
    "WIDEONLY \"WIDE\"=1;\n"
    "DUAL \"nodual\"=0 , \"DUAL\"=1;\n"
    "UnaryInv noINV, INV;\n"
    "\n"
    "TABLES\n"
    "\n"
    "TABLES_opex_1\n"
    "0 0 -> 0\n"
    "0 1 -> 1\n"
    ";\n"
    "\n"
    "TABLES_mem_1\n"
    "0 0 0 -> 4\n"
    "2 2 1 -> 4\n"
    "1 0 0 -> 0\n"
    "2 2 0 -> 5\n"
    "0 0 1 -> 6\n"
    ";\n"
    "\n"
    "CLASS \"mov__RI\"\n"
    "FORMAT PREDICATE @[!]Predicate(PT):Pg Opcode\n"
    "Register:Rd\n"
    "','UImm(32)*:Sb\n"
    "$( { '?' USCHED_INFO(\"DRAIN\"):usched_info } )$;\n"
    "\n"
    "CONDITIONS\n"
    "\n"
    "OOR_REG_ERROR\n"
    " (((Rd)==`Register@RZ)||((Rd)<=(%MAX_REG_COUNT-1))) :\n"
    " \"Register Rd is out of range\"\n"
    "\n"
    "OPCODES\n"
    "        MOVint_pipe =  0b100000000010;\n"
    "        MOV =  0b100000000010;\n"
    "\n"
    "ENCODING\n"
    "!mov__RI_unused;\n"
    "BITS_3_14_12_Pg = Pg;\n"
    "BITS_13_91_91_11_0_opcode=Opcode;\n"
    "BITS_8_23_16_Rd=Rd;\n"
    "BITS_32_63_32_Ra_offset=Sb;\n"
    "BITS_3_115_113_src_rel_sb=*7;\n"
    "BITS_8_124_122_109_105_opex=TABLES_opex_1(batch_t,usched_info);\n"
    "\n"
    "\n"
    "CLASS \"ldc__RaRZ\"\n"
    "FORMAT PREDICATE @[!]Predicate(PT):Pg Opcode /SZ_U8_S8_U16_S16_32_64(\"32\"):sz\n"
    "Register:Rd\n"
    "','C:Sa[UImm(5/0*):Sa_bank]*   [ZeroRegister(\"RZ\"):Ra + SImm(17/0)*:Ra_offset]\n"
    "$( { '&' REQ:req '=' BITSET(6/0x0000):req_bit_set } )$;\n"
    "\n"
    "CONDITIONS\n"
    "\n"
    "OOR_REG_ERROR\n"
    " (((sz == `SZ_U8_S8_U16_S16_32_64@\"64\"))) -> "
    "(((((Rd)==`Register@RZ)||(((Rd)<=(%MAX_REG_COUNT-2))&&((Rd)!=`Register@R254))))) :\n"
    " \"Register Rd is out of range\"\n"
    "\n"
    "MISALIGNED_REG_ERROR\n"
    " (((sz == `SZ_U8_S8_U16_S16_32_64@\"64\"))) -> (((((Rd)+((Rd)==`Register@RZ)) % 2) == 0)) :\n"
    " \"Register Rd is misaligned\"\n"
    "\n"
    "ILLEGAL_INSTR_ENCODING_ERROR\n"
    " (%SHADER_TYPE == $ST_UNKNOWN) || ((Rd) == `Register@RZ) :\n"
    " \"Not a register condition\"\n"
    "\n"
    "OPCODES\n"
    "        LDC =  0b101110000010;\n"
    "\n"
    "ENCODING\n"
    "BITS_13_91_91_11_0_opcode=Opcode;\n"
    "BITS_8_23_16_Rd=Rd;\n"
    "BITS_5_58_54_Sc_bank,BITS_14_53_40_Sc_addr=ConstBankAddress2(Sa_bank,Ra_offset);\n"
    "BITS_3_75_73_sz=sz;\n"
    "\n"
    "\n"
    "CLASS \"ldg__R\"\n"
    "FORMAT PREDICATE @[!]Predicate(PT):Pg Opcode /E(\"noe\"):e /SZ_U8_S8_U16_S16_32_64(\"32\"):sz "
    "/SEM(\"WEAK\"):sem /SCO(\"nosco\"):sco /PRIVATE(\"noprivate\"):private /WIDEONLY:wide\n"
    "Register:Rd\n"
    "',' [ NonZeroRegister:Ra + SImm(24/0)*:Ra_offset ];\n"
    "\n"
    "OPCODES\n"
    "        LDG =  0b100110000001;\n"
    "\n"
    "ENCODING\n"
    "BITS_13_91_91_11_0_opcode=Opcode;\n"
    "BITS_8_23_16_Rd=Rd;\n"
    "BITS_1_72_72_e=e;\n"
    "BITS_3_75_73_sz=sz;\n"
    "BITS_4_80_77_mem=TABLES_mem_1(sem,sco,private);\n"
    "BITS_1_90_90_wide=wide;\n"
    "\n"
    "ALTERNATE CLASS \"ldg_alternate__R\"\n"
    "FORMAT PREDICATE @[!]Predicate(PT):Pg Opcode /E(\"noe\"):e /WIDEONLY:wide\n"
    "Register:Rd;\n"
    "\n"
    "OPCODES\n"
    "        LDG =  0b100110000011;\n"
    "\n"
    "ENCODING\n"
    "BITS_13_91_91_11_0_opcode=Opcode;\n"
    "BITS_1_72_72_e=e;\n"
    "\n";

// a class whose default of a qualifier passes the bound of a name
static const char s_past_bound[] =
    "CLASS \"ldg__R\"\n"
    "FORMAT PREDICATE @[!]Predicate(PT):Pg Opcode /E(\"noe_and_more_letters_than_the_bound_of_a_name_holds\"):e\n"
    "Register:Rd;\n"
    "\n";

// a list that a class names, with a choice that passes the bound of a name, after a list that the reader keeps
static const char s_list_past_bound[] =
    "REGISTERS\n"
    "E \"noe\"=0 , \"E\"=1;\n"
    "SEM \"CONSTANT\"=0 , \"choice_with_more_letters_than_the_bound_of_a_name_holds\"=1;\n"
    "\n"
    "CLASS \"ldg__R\"\n"
    "FORMAT PREDICATE @[!]Predicate(PT):Pg Opcode /E(\"noe\"):e /SEM(\"CONSTANT\"):sem\n"
    "Register:Rd;\n"
    "\n";

// A class with the size list of the vendor's atomic operations, nine choices. Its field Sb writes from an operand of
// 117 bytes, as sm_86 gives it, and a field of no bits writes nothing
static const char s_wide_class[] =
    "CLASS \"atom__R\"\n"
    "FORMAT PREDICATE @[!]Predicate(PT):Pg Opcode /SZ_U32_32_S32_U64_64_S64_F32FTZRN_F16x2RN_F64RN(\"U32\"):sz\n"
    "Register:Rd;\n"
    "\n"
    "OPCODES\n"
    "        ATOM =  0b100110001010;\n"
    "\n"
    "ENCODING\n"
    "BITS_13_91_91_11_0_opcode=Opcode;\n"
    "BITS_4_76_73_sz=sz;\n"
    "BITS_16_47_32_Sb=Sb1 convertFloatType(ofmt == `OFMT@E8M7_V2 || ofmt == `OFMT@BF16_V2, E8M7Imm, ofmt == "
    "`OFMT@E6M9_V2, E6M9Imm, F16Imm);\n"
    "BITS_0_Sb=Sb;\n"
    "\n";

// the head of a class and the line of its opcode, before an ENCODING
#define PAST_CLASS_HEAD                                                                                                \
    "CLASS \"mov__R\"\n"                                                                                               \
    "FORMAT PREDICATE @[!]Predicate(PT):Pg Opcode\n"                                                                   \
    "Register:Rd;\n"                                                                                                   \
    "\n"                                                                                                               \
    "OPCODES\n"                                                                                                        \
    "        MOV =  0b100000000010;\n"                                                                                 \
    "\n"                                                                                                               \
    "ENCODING\n"

// ten terms of an operand, 110 bytes
#define PAST_OPERAND_TERMS                                                                                             \
    "((Rd)!=1)&&((Rd)!=2)&&((Rd)!=3)&&((Rd)!=4)&&((Rd)!=5)&&((Rd)!=6)&&((Rd)!=7)&&((Rd)!=8)&&((Rd)!=9)&&((Rd)!=0)&&"

// texts that pass a bound of the reader, each with the head of the line that it refuses
static const struct
{
    const char *text;
    const char *line;
    const char *what;
} s_refused[] = {
    {PAST_CLASS_HEAD "BITS_8_23_16_Rd=" PAST_OPERAND_TERMS PAST_OPERAND_TERMS PAST_OPERAND_TERMS "Rd;\n\n",
     "BITS_8_23_16_Rd=", "refused: a field operand past the bound of its text refuses the text, with its line"},
    {"CLASS \"class_with_a_name_of_more_letters_than_the_bound_of_the_name_of_a_class\"\n\n", "CLASS ",
     "refused: a class name past its bound refuses the text, with its line"},
    {PAST_CLASS_HEAD "BITS_5_10_10_8_8_6_6_4_4_2_2_Rd=Rd;\n\n", "BITS_5_10_10",
     "refused: a field of five runs refuses the text, with its line"},
    {PAST_CLASS_HEAD "BITS_9_23_16_Rd=Rd;\n\n", "BITS_9_23_16",
     "refused: a field whose width is not the width of its runs refuses the text, with its line"},
    {PAST_CLASS_HEAD "BITS_8_23_16_field_with_a_name_of_more_letters_than_its_bound=Rd;\n\n", "BITS_8_23_16_field",
     "refused: a field name past its bound refuses the text, with its line"},
    {"CLASS \"ldc__R\"\n"
     "FORMAT PREDICATE @[!]Predicate(PT):Pg Opcode\n"
     "Register:Rd\n"
     "','C:Sa[UImm(5/0*):bank_operand_with_more_letters_than_the_bound_of_a_name]*   [ZeroRegister(\"RZ\"):Ra]\n"
     "\n",
     "','C:Sa", "refused: a bank operand past the bound of a name refuses the text, with its line"},
    {"CLASS \"ldc__R\"\n"
     "FORMAT PREDICATE @[!]Predicate(PT):Pg Opcode "
     "/SZ_U8_S8(\"U8\"):size_operand_with_more_letters_than_the_bound_of_a_name\n"
     "\n",
     "FORMAT PREDICATE", "refused: a size operand past the bound of a name refuses the text, with its line"},
    {"CLASS \"ldc__R\"\n"
     "FORMAT PREDICATE @[!]Predicate(PT):Pg Opcode "
     "/SZ_U8_S8_U16_S16_32_64_U8_S8_U16_S16_32_64_U8_S8_U16_S16_32(\"U8\"):sz\n"
     "\n",
     "FORMAT PREDICATE", "refused: a size list of more choices than its room refuses the text, with its line"},
};

// a condition on the registers that holds where Rd is not `number_`, and its message
#define PAST_CONDITION(number_) " ((Rd)!=" number_ ") :\n \"Register Rd is " number_ "\"\n"

// A class with 17 conditions on the registers. The texture class of the vendor has 200 of them on sm_86
static const char s_conditions_many[] =
    "CLASS \"mov__R\"\n"
    "FORMAT PREDICATE @[!]Predicate(PT):Pg Opcode\n"
    "Register:Rd;\n"
    "\n"
    "CONDITIONS\n"
    "\n"
    "OOR_REG_ERROR\n" PAST_CONDITION("1") PAST_CONDITION("2") PAST_CONDITION("3") PAST_CONDITION("4")
        PAST_CONDITION("5") PAST_CONDITION("6") PAST_CONDITION("7") PAST_CONDITION("8") PAST_CONDITION("9")
            PAST_CONDITION("10") PAST_CONDITION("11") PAST_CONDITION("12") PAST_CONDITION("13") PAST_CONDITION("14")
                PAST_CONDITION("15") PAST_CONDITION("16") PAST_CONDITION("17") "\n"
                                                                               "OPCODES\n"
                                                                               "        MOV =  0b100000000010;\n"
                                                                               "\n"
                                                                               "ENCODING\n"
                                                                               "BITS_13_91_91_11_0_opcode=Opcode;\n"
                                                                               "BITS_8_23_16_Rd=Rd;\n"
                                                                               "\n";

// ten terms of a condition, 110 bytes
#define PAST_TEN_TERMS                                                                                                 \
    "((Rd)!=1)&&((Rd)!=2)&&((Rd)!=3)&&((Rd)!=4)&&((Rd)!=5)&&((Rd)!=6)&&((Rd)!=7)&&((Rd)!=8)&&((Rd)!=9)&&((Rd)!=0)&&"

// a hundred terms of a condition, 1100 bytes
#define PAST_HUNDRED_TERMS                                                                                             \
    PAST_TEN_TERMS PAST_TEN_TERMS PAST_TEN_TERMS PAST_TEN_TERMS PAST_TEN_TERMS PAST_TEN_TERMS PAST_TEN_TERMS           \
        PAST_TEN_TERMS PAST_TEN_TERMS PAST_TEN_TERMS

// a class with one condition on the registers past the bound of the text of a condition, 2210 bytes
static const char s_condition_text_past_bound[] = "CLASS \"mov__R\"\n"
                                                  "FORMAT PREDICATE @[!]Predicate(PT):Pg Opcode\n"
                                                  "Register:Rd;\n"
                                                  "\n"
                                                  "CONDITIONS\n"
                                                  "\n"
                                                  "OOR_REG_ERROR\n"
                                                  " " PAST_HUNDRED_TERMS PAST_HUNDRED_TERMS "((Rd)!=RZ) :\n"
                                                  " \"Register Rd is out of range\"\n"
                                                  "\n";

// ten choices of a register list, from R<tens_>0 to R<tens_>9, each at the value of its number
#define ENCODED_TEN_REGISTERS(tens_)                                                                                   \
    "\"R" tens_ "0\"=" tens_ "0 , \"R" tens_ "1\"=" tens_ "1 , \"R" tens_ "2\"=" tens_ "2 , \"R" tens_ "3\"=" tens_    \
    "3 , \"R" tens_ "4\"=" tens_ "4 , \"R" tens_ "5\"=" tens_ "5 , \"R" tens_ "6\"=" tens_ "6 , \"R" tens_             \
    "7\"=" tens_ "7 , \"R" tens_ "8\"=" tens_ "8 , \"R" tens_ "9\"=" tens_ "9 , "

// the name of the longest list of the vendor's tables, 97 bytes, which this fixture gives to the list of `ad`
#define ENCODED_LONG_LIST                                                                                              \
    "MODE_128dp256bit_4dp256bit_128dp128bit_2x64dp128bit_lw02_lw13_2x64dp128bit_lw01_lw23_4x32dp128bit"

// The vendor's LDC of a register from the constant bank, with the address register at RZ. The text also holds the lists
// and the tables that its FORMAT and ENCODING name. One list takes a line for each choice, as the vendor writes
// USCHED_INFO. One table stands indented, as the vendor writes VarLatOperandEnc, and one table no field names. The
// list of RZ is one line of more than 1024 bytes with RZ last, as the vendor writes its register lists. The list of
// `ad` has the longest name of the vendor's tables
static const char s_encoded_text[] =
    "REGISTERS\n"
    "Predicate \"P0\"=0 , \"P1\"=1 , \"PT\"=7;\n"
    "ZeroRegister " ENCODED_TEN_REGISTERS("10") ENCODED_TEN_REGISTERS("11") ENCODED_TEN_REGISTERS("12")
        ENCODED_TEN_REGISTERS("13") ENCODED_TEN_REGISTERS("14") ENCODED_TEN_REGISTERS("15") ENCODED_TEN_REGISTERS(
            "16") ENCODED_TEN_REGISTERS("17") ENCODED_TEN_REGISTERS("18") ENCODED_TEN_REGISTERS("19")
            ENCODED_TEN_REGISTERS("20") ENCODED_TEN_REGISTERS(
                "21") "\"RZ\"=255;\n"
                      "SZ_U8_S8_U16_S16_32_64 \"U8\"=0 , \"S8\"=1 , \"U16\"=2 , \"S16\"=3 , \"_32\"=4 , \"32\"=4 , "
                      "\"_64\"=5 , "
                      "\"64\"=5;\n" ENCODED_LONG_LIST " \"IA\"=0 , \"IL\"=1;\n"
                      "BATCH_T \"NOP\"=0 , \"BATCH_START\"=1;\n"
                      "PM_PRED \"PMN\"=0 , \"PM1\"=1;\n"
                      "USCHED_INFO\n"
                      "    OFF_DECK_DRAIN=0,\n"
                      "    DRAIN *= 0,\n"
                      "    W1EG=1,\n"
                      "    trans1=17;\n"
                      "\n"
                      "TABLES\n"
                      "\n"
                      "    VarLatOperandEnc\n"
                      "         0 -> 0\n"
                      "         1 -> 1\n"
                      "         2 -> 2\n"
                      "         3 -> 3\n"
                      "         4 -> 4\n"
                      "         5 -> 5\n"
                      "         6 -> 6\n"
                      "         7 -> 7\n"
                      "         0xffff -> 7\n"
                      "         ;\n"
                      "\n"
                      "TABLES_opex_0\n"
                      "0 0 -> 0\n"
                      "0 1 -> 1\n"
                      "1 1 -> 33\n"
                      ";\n"
                      "\n"
                      "TABLES_named_by_no_field\n"
                      "0 -> 1\n"
                      ";\n"
                      "\n"
                      "CLASS \"ldc__RaRZ\"\n"
                      "FORMAT PREDICATE @[!]Predicate(PT):Pg Opcode /SZ_U8_S8_U16_S16_32_64(\"32\"):sz "
                      "/" ENCODED_LONG_LIST "(\"IA\"):ad\n"
                      "Register:Rd\n"
                      "','C:Sa[UImm(5/0*):Sa_bank]*   [ZeroRegister(\"RZ\"):Ra + SImm(17/0)*:Ra_offset]\n"
                      "$( { '&' REQ:req '=' BITSET(6/0x0000):req_bit_set } )$\n"
                      "$( { '&' RD:rd '=' UImm(3/0x7):src_rel_sb } )$\n"
                      "$( { '&' WR:wr '=' UImm(3/0x7):dst_wr_sb } )$\n"
                      "$( { '?' USCHED_INFO(\"DRAIN\"):usched_info } )$\n"
                      "$( { '?' BATCH_T(\"NOP\"):batch_t } )$\n"
                      "$( { '?' PM_PRED(\"PMN\"):pm_pred } )$;\n"
                      "\n"
                      "CONDITIONS\n"
                      "\n"
                      "MISALIGNED_REG_ERROR\n"
                      " (((sz == `SZ_U8_S8_U16_S16_32_64@\"64\"))) -> (((((Rd)+((Rd)==`Register@RZ)) % 2) == 0)) :\n"
                      " \"Register incorrectly aligned\"\n"
                      "\n"
                      "OPCODES\n"
                      "        LDC =  0b101110000010;\n"
                      "\n"
                      "ENCODING\n"
                      "!ldc__RaRZ_unused;\n"
                      "BITS_3_14_12_Pg = Pg;\n"
                      "BITS_1_15_15_Pg_not = Pg@not;\n"
                      "BITS_13_91_91_11_0_opcode=Opcode;\n"
                      "BITS_3_75_73_sz=sz;\n"
                      "BITS_2_79_78_stride=ad;\n"
                      "BITS_8_23_16_Rd=Rd;\n"
                      "BITS_8_31_24_Ra=*Ra;\n"
                      "BITS_5_58_54_Sc_bank,BITS_16_53_38_Ra_offset =  ConstBankAddress0(Sa_bank,Ra_offset);\n"
                      "BITS_6_121_116_req_bit_set=req_bit_set;\n"
                      "BITS_3_115_113_src_rel_sb=VarLatOperandEnc(src_rel_sb);\n"
                      "BITS_3_112_110_dst_wr_sb=VarLatOperandEnc(dst_wr_sb);\n"
                      "BITS_2_103_102_pm_pred=pm_pred;\n"
                      "BITS_8_124_122_109_105_opex=TABLES_opex_0(batch_t,usched_info);\n"
                      "\n";

// Four classes. The first lays out its opcode in bits 23 to 20, and the second and the third in bit 91 and bits 11 to
// 0. The second and the third have one opcode. The fourth has no opcode field
static const char s_opcode_layouts[] = "CLASS \"high__R\"\n"
                                       "OPCODES\n"
                                       "        HIGH =  0b0011;\n"
                                       "\n"
                                       "ENCODING\n"
                                       "BITS_4_23_20_opcode=Opcode;\n"
                                       "\n"
                                       "CLASS \"first__R\"\n"
                                       "OPCODES\n"
                                       "        FIRST =  0b101;\n"
                                       "\n"
                                       "ENCODING\n"
                                       "BITS_13_91_91_11_0_opcode=Opcode;\n"
                                       "\n"
                                       "CLASS \"second__R\"\n"
                                       "OPCODES\n"
                                       "        SECOND =  0b101;\n"
                                       "\n"
                                       "ENCODING\n"
                                       "BITS_13_91_91_11_0_opcode=Opcode;\n"
                                       "\n"
                                       "CLASS \"none__R\"\n"
                                       "OPCODES\n"
                                       "        NONE =  0b101;\n"
                                       "\n"
                                       "ENCODING\n"
                                       "BITS_3_14_12_Pg=Pg;\n"
                                       "\n";

// the class of an encoding where the classes lay out their opcodes in two ways, and where two classes have one opcode
static void opcodes_checked(void)
{
    TablesSet set = {EMBED_NULL, 0u, 0u,         EMBED_NULL, 0u,         EMBED_NULL, 0u,         {0},
                     EMBED_NULL, 0u, EMBED_NULL, 0u,         EMBED_NULL, 0u,         EMBED_NULL, 0u};
    const int read =
        tables_set_read(&set, (const unsigned char *)s_opcode_layouts, EMBED_SIZEOF(s_opcode_layouts) - 1u);
    check_that(read && (set.count == 4u) && (set.opcodes == 3u),
               "opcodes: the set keeps the opcode of each class with an opcode field, three of four");
    const TablesClass *const high = tables_class_named(&set, "high__R");
    const TablesClass *const first = tables_class_named(&set, "first__R");
    unsigned long long low = 0x5ULL;
    unsigned long long high_word = 0ULL;
    check_that((first != EMBED_NULL) && (tables_class_of(&set, low, high_word) == first),
               "opcodes: of two classes with one opcode, an encoding is the first's in the order of the text");
    low = 0x5ULL | (0x3ULL << 20u);
    check_that((high != EMBED_NULL) && (tables_class_of(&set, low, high_word) == high),
               "opcodes: an encoding that two layouts read as opcodes is the class first in the order of the text");
    low = 0x3ULL << 20u;
    check_that(tables_class_of(&set, low, high_word) == high,
               "opcodes: a class that lays out its opcode in other bits is found by its own layout");
    low = 0x6ULL;
    check_that(tables_class_of(&set, low, high_word) == EMBED_NULL,
               "opcodes: an encoding that no layout reads as an opcode of a class is no class's");
    tables_set_freed(&set);
    check_that((set.opcode == EMBED_NULL) && (set.opcodes == 0u), "opcodes: the set freed keeps no opcode");
}

// 1 where `text` is the text `other`
static int text_is(const char *text, const char *other)
{
    return (text != EMBED_NULL) && EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = text,
                                              .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = other, .ci = EMBED_FALSE);
}

// the encodings that the reader builds of the vendor's LDC, and the encodings it refuses
static void encoded_checked(void)
{
    TablesSet set = {EMBED_NULL, 0u, 0u,         EMBED_NULL, 0u,         EMBED_NULL, 0u,         {0},
                     EMBED_NULL, 0u, EMBED_NULL, 0u,         EMBED_NULL, 0u,         EMBED_NULL, 0u};
    const int read = tables_set_read(&set, (const unsigned char *)s_encoded_text, EMBED_SIZEOF(s_encoded_text) - 1u);
    check_that(read, "encoded: the text reads, a line of more than 1024 bytes and a list name of 97 bytes too");
    const TablesClass *const ldc = tables_class_named(&set, "ldc__RaRZ");
    check_that((ldc != EMBED_NULL) && (tables_class_named(&set, "ldc__RaNonRZ") == EMBED_NULL),
               "encoded: the class is found by its name, and a name no class has is NULL");
    // a refused read leaves the class without the parts after the refused line, and the checks below need them all
    if (!read || (ldc == EMBED_NULL))
    {
        tables_set_freed(&set);
        return;
    }
    check_that((ldc->format_operands == 17u) && text_is(ldc->format_operand[0].list, "Predicate") &&
                   text_is(ldc->format_operand[0].standing, "PT") && text_is(ldc->format_operand[0].operand, "Pg") &&
                   text_is(ldc->format_operand[3].list, "Register") && (ldc->format_operand[3].standing[0] == '\0') &&
                   text_is(ldc->format_operand[11].operand, "src_rel_sb") &&
                   text_is(ldc->format_operand[11].standing, "0x7") && text_is(ldc->format_operand[7].standing, "0"),
               "encoded: every operand of the FORMAT is read with its list and its default, and a register has none");
    check_that(set.rows == 12u, "encoded: the rows of each table that a field writes through are kept, and no other");
    // nvdisasm reads these two words as LDC.64 R6, c[0x0][0x160]
    unsigned long long low = 0ULL;
    unsigned long long high = 0ULL;
    const char *failed = EMBED_NULL;
    const TablesGiven s_load[3] = {{"Rd", 6ULL}, {"sz", 5ULL}, {"Ra_offset", 0x160ULL}};
    check_that(tables_class_encoded(&set, ldc, s_load, 3u, &low, &high, &failed) && (low == 0x00005800ff067b82ULL) &&
                   (high == 0x000fc00000000a00ULL),
               "encoded: LDC.64 R6, c[0x0][0x160] encodes as nvdisasm reads it, each other operand at its default");
    const TablesGiven s_scheduled[5] = {
        {"Rd", 6ULL}, {"sz", 5ULL}, {"batch_t", 1ULL}, {"usched_info", 1ULL}, {"src_rel_sb", 0xffffULL}};
    check_that(tables_class_encoded(&set, ldc, s_scheduled, 5u, &low, &high, &failed) &&
                   (tables_field_read(tables_field_named(ldc, "opex"), low, high) == 33ULL) &&
                   (tables_field_read(tables_field_named(ldc, "src_rel_sb"), low, high) == 7ULL),
               "encoded: a field takes the row of its table for the values of the call, a hexadecimal value too");
    const TablesGiven s_negated[3] = {{"Rd", 6ULL}, {"Pg", 0ULL}, {"Pg@not", 1ULL}};
    check_that(tables_class_encoded(&set, ldc, s_negated, 3u, &low, &high, &failed) &&
                   (tables_field_read(tables_field_named(ldc, "Pg"), low, high) == 0ULL) &&
                   (tables_field_read(tables_field_named(ldc, "Pg_not"), low, high) == 1ULL) &&
                   (tables_field_read(tables_field_named(ldc, "Ra"), low, high) == 255ULL),
               "encoded: a given modifier of an operand writes its field, and *Ra takes the default of Ra, RZ");
    const TablesGiven s_unnamed[1] = {{"sz", 5ULL}};
    check_that(!tables_class_encoded(&set, ldc, s_unnamed, 1u, &low, &high, &failed) && text_is(failed, "Rd"),
               "encoded: an operand with no value and no default refuses the encoding, named by its field");
    const TablesGiven s_odd[2] = {{"Rd", 7ULL}, {"sz", 5ULL}};
    check_that(
        !tables_class_encoded(&set, ldc, s_odd, 2u, &low, &high, &failed) && (failed != EMBED_NULL) &&
            (EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = failed, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "% 2",
                        .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE) != EMBED_NULL),
        "encoded: a 64-bit load into R7 refuses the encoding, named by the condition");
    const TablesGiven s_past[2] = {{"Rd", 6ULL}, {"Ra_offset", 0x10000ULL}};
    check_that(!tables_class_encoded(&set, ldc, s_past, 2u, &low, &high, &failed) && text_is(failed, "Ra_offset"),
               "encoded: a value past the bits of its field refuses the encoding");
    const TablesGiven s_rowless[2] = {{"Rd", 6ULL}, {"usched_info", 2ULL}};
    check_that(!tables_class_encoded(&set, ldc, s_rowless, 2u, &low, &high, &failed) && text_is(failed, "opex"),
               "encoded: a call that no row of its table gives refuses the encoding");
    low = 0ULL;
    high = 0ULL;
    check_that(tables_wide_parameter_seeded(&set, &low, &high, &failed) && (low == 0x00005800ff067b82ULL) &&
                   (high == 0x000fc00000000a00ULL),
               "encoded: the seed of a wide parameter is LDC.64 R6, c[0x0][0x160], its size the choice of 8 bytes");
    const TablesSet empty = {EMBED_NULL, 0u, 0u,         EMBED_NULL, 0u,         EMBED_NULL, 0u,         {0},
                             EMBED_NULL, 0u, EMBED_NULL, 0u,         EMBED_NULL, 0u,         EMBED_NULL, 0u};
    check_that(!tables_wide_parameter_seeded(&empty, &low, &high, &failed) && text_is(failed, "ldc__RaRZ") &&
                   (low == 0x00005800ff067b82ULL),
               "encoded: a set with no class of the seed gives no seed, named by the class, the words as they were");
    tables_set_freed(&set);
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    TablesSet set = {EMBED_NULL, 0u, 0u,         EMBED_NULL, 0u,         EMBED_NULL, 0u,         {0},
                     EMBED_NULL, 0u, EMBED_NULL, 0u,         EMBED_NULL, 0u,         EMBED_NULL, 0u};
    check_that(tables_set_read(&set, (const unsigned char *)s_text, EMBED_SIZEOF(s_text) - 1u),
               "classes: the text reads");
    check_that(set.count == 4u, "classes: four classes read, the alternate one of them");
    const TablesClass *const mov = &set.class_[0];
    const TablesClass *const ldc = &set.class_[1];
    check_that((EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = mov->name, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                           .other = "mov__RI", .ci = EMBED_FALSE)) &&
                   (mov->opcode == 0x802ULL),
               "classes: the move's name and opcode");
    check_that((EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = ldc->name, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                           .other = "ldc__RaRZ", .ci = EMBED_FALSE)) &&
                   (ldc->opcode == 0xb82ULL),
               "classes: the load's name and opcode");

    check_that(mov->fields == 6u, "fields: the move's six encoding lines are its fields");
    const TablesField *const rd = tables_field_named(mov, "Rd");
    check_that((rd != EMBED_NULL) && (rd->runs == 1u) && (rd->run[0].first == 16u) && (rd->run[0].last == 23u) &&
                   (rd->width == 8u) && !rd->fixed &&
                   (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = rd->operand, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                               .other = "Rd", .ci = EMBED_FALSE)),
               "fields: Rd is bits 16 to 23, written from the operand Rd");
    const TablesField *const fixed = tables_field_named(mov, "src_rel_sb");
    check_that((fixed != EMBED_NULL) && fixed->fixed && (fixed->value == 7ULL),
               "fields: a field written *7 is fixed at 7");
    const TablesField *const opex = tables_field_named(mov, "opex");
    check_that((opex != EMBED_NULL) && (opex->runs == 2u) && (opex->run[0].first == 122u) &&
                   (opex->run[0].last == 124u) && (opex->run[1].first == 105u) && (opex->run[1].last == 109u) &&
                   (opex->width == 8u),
               "fields: opex is two runs, bits 122 to 124 over bits 105 to 109");
    unsigned long long low = 0ULL;
    unsigned long long high = 0ULL;
    tables_field_write(opex, &low, &high, 0xa5ULL);
    check_that((tables_field_read(opex, low, high) == 0xa5ULL) && (((high >> (122u - 64u)) & 7ULL) == 5ULL) &&
                   (((high >> (105u - 64u)) & 31ULL) == 5ULL),
               "fields: a value written across two runs reads back, its high bits in the high run");
    check_that(tables_field_named(mov, "Sa_bank") == EMBED_NULL, "fields: a name the class has no field of is NULL");

    check_that((mov->bank[0] == '\0') && (mov->offset[0] == '\0'), "constant: the move has no constant operand");
    check_that((EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = ldc->bank, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                           .other = "Sa_bank", .ci = EMBED_FALSE)) &&
                   (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = ldc->offset, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                               .other = "Ra_offset", .ci = EMBED_FALSE)),
               "constant: the load's bank and offset fields are named off its FORMAT");
    // the two fields joined on one encoding line each take the operand's argument in their place
    const TablesField *const bank = tables_field_by_operand(ldc, ldc->bank);
    const TablesField *const offset = tables_field_by_operand(ldc, ldc->offset);
    check_that((bank != EMBED_NULL) &&
                   (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = bank->name, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                               .other = "Sc_bank", .ci = EMBED_FALSE)) &&
                   (bank->run[0].first == 54u) && (bank->run[0].last == 58u),
               "constant: the bank's field is the first of the joined line, bits 54 to 58");
    check_that((offset != EMBED_NULL) &&
                   (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = offset->name, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                               .other = "Sc_addr", .ci = EMBED_FALSE)) &&
                   (offset->run[0].first == 40u) && (offset->run[0].last == 53u) && (offset->width == 14u),
               "constant: the offset's field is the second, bits 40 to 53");
    check_that(tables_field_by_operand(mov, "Sa_bank") == EMBED_NULL, "constant: an operand no field takes is NULL");
    check_that((ldc->offset_bits == 17u) && (mov->offset_bits == 0u),
               "constant: the offset operand's width is read off the FORMAT, SImm(17), and a class with none reads 0");
    // the bytes a read takes: the size operand's choices as the FORMAT lists them, U8 S8 U16 S16 32 64. The value of
    // the field chooses one. Four where the FORMAT names no size
    unsigned long long sized_low = 0ULL;
    unsigned long long sized_high = 0ULL;
    tables_field_write(tables_field_named(ldc, "sz"), &sized_low, &sized_high, 5ULL);
    check_that(tables_class_bytes(ldc, sized_low, sized_high) == 8u,
               "size: the load's sz of 5 reads 64 bits, eight bytes");
    tables_field_write(tables_field_named(ldc, "sz"), &sized_low, &sized_high, 4ULL);
    check_that(tables_class_bytes(ldc, sized_low, sized_high) == 4u, "size: and sz of 4 reads 32 bits, four bytes");
    tables_field_write(tables_field_named(ldc, "sz"), &sized_low, &sized_high, 1ULL);
    check_that(tables_class_bytes(ldc, sized_low, sized_high) == 1u, "size: and sz of 1 reads S8, one byte");
    check_that(tables_class_bytes(mov, 0ULL, 0ULL) == 4u, "size: a class with no size operand reads four bytes");
    // an encoding described in one line: the class. For a constant read, also the bank, the byte offset that the
    // value of the field scales to, and the bytes read
    unsigned long long read_low = 0ULL;
    unsigned long long read_high = 0ULL;
    tables_field_write(tables_field_named(ldc, "opcode"), &read_low, &read_high, ldc->opcode);
    tables_field_write(tables_field_named(ldc, "Sc_addr"), &read_low, &read_high, 0x46ULL);
    tables_field_write(tables_field_named(ldc, "sz"), &read_low, &read_high, 5ULL);
    check_that(tables_class_offset(ldc, read_low, read_high) == 0x118ULL,
               "described: a fourteen-bit offset field of 0x46 under a seventeen-bit operand is byte 0x118");
    char line[256];
    check_that(tables_class_described(&set, read_low, read_high, line, EMBED_SIZEOF(line)) &&
                   (EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                               .other = "ldc__RaRZ bank 0 offset 0x118 reads 8",
                               .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE) != EMBED_NULL),
               "described: the load's line names its class, bank 0, offset 0x118 and eight bytes read");
    check_that(
        !tables_class_described(&set, 0ULL, 0ULL, line, EMBED_SIZEOF(line)) &&
            (EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = " -",
                        .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE) != EMBED_NULL),
        "described: an encoding no class reads is named -");

    // the conditions: the move's one on its register's range, and the load's three. The load's first two are on its
    // registers. Its third, under ILLEGAL_INSTR_ENCODING_ERROR, is on the encoding, and the reader marks it so
    check_that((mov->conditions == 1u) && (ldc->conditions == 3u) && !set.condition[ldc->condition_first].encoding &&
                   !set.condition[ldc->condition_first + 1u].encoding &&
                   set.condition[ldc->condition_first + 2u].encoding &&
                   (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = ldc->size_list, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                               .other = "SZ_U8_S8_U16_S16_32_64", .ci = EMBED_FALSE)),
               "conditions: the conditions of each class are stored, the encoding's marked, under their list's name");
    const char *failed = EMBED_NULL;
    unsigned long long odd_low = read_low;
    unsigned long long odd_high = read_high;
    tables_field_write(tables_field_named(ldc, "Rd"), &odd_low, &odd_high, 7ULL);
    check_that(
        !tables_class_legal(&set, ldc, odd_low, odd_high, &failed) && (failed != EMBED_NULL) &&
            (EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = failed, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "% 2",
                        .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE) != EMBED_NULL),
        "conditions: a 64-bit load into R7 fails the misaligned condition");
    tables_field_write(tables_field_named(ldc, "Rd"), &odd_low, &odd_high, 6ULL);
    check_that(tables_class_legal(&set, ldc, odd_low, odd_high, EMBED_NULL),
               "conditions: the same load into R6 satisfies every condition");
    tables_field_write(tables_field_named(ldc, "Rd"), &odd_low, &odd_high, 254ULL);
    check_that(
        !tables_class_legal(&set, ldc, odd_low, odd_high, &failed) &&
            (EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = failed, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = "R254", .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE) != EMBED_NULL),
        "conditions: a 64-bit load into R254 fails the range condition");
    tables_field_write(tables_field_named(ldc, "Rd"), &odd_low, &odd_high, 255ULL);
    check_that(tables_class_legal(&set, ldc, odd_low, odd_high, EMBED_NULL),
               "conditions: a 64-bit load into RZ is legal");
    tables_field_write(tables_field_named(ldc, "sz"), &odd_low, &odd_high, 4ULL);
    tables_field_write(tables_field_named(ldc, "Rd"), &odd_low, &odd_high, 7ULL);
    check_that(tables_class_legal(&set, ldc, odd_low, odd_high, EMBED_NULL),
               "conditions: a 32-bit load into R7 is legal, the width's guard not met");
    check_that(tables_class_legal(&set, mov, low, high, EMBED_NULL),
               "conditions: the move's eight-bit register is always in range");

    low = 0ULL;
    high = 0ULL;
    tables_field_write(tables_field_named(mov, "opcode"), &low, &high, 0x802ULL);
    tables_field_write(rd, &low, &high, 7ULL);
    check_that(tables_class_of(&set, low, high) == mov, "class of: an encoding with the move's opcode is the move's");
    low = 0ULL;
    high = 0ULL;
    tables_field_write(tables_field_named(ldc, "opcode"), &low, &high, 0xb82ULL);
    check_that(tables_class_of(&set, low, high) == ldc, "class of: one with the load's opcode is the load's");
    tables_field_write(tables_field_named(ldc, "opcode"), &low, &high, 0x1b82ULL);
    check_that(tables_class_of(&set, low, high) == EMBED_NULL, "class of: one with bit 91 set is no class's");

    // the qualifiers: the slash operands of a FORMAT line, each with its list, its default where it has one and its
    // operand. Then the choices of each list that a class names, and the qualifiers that an encoding writes
    const TablesClass *const ldg = &set.class_[2];
    const TablesClass *const alternate = &set.class_[3];
    check_that(
        (ldg->opcode == 0x981ULL) && (ldg->fields == 6u) && (alternate->opcode == 0x983ULL) &&
            (alternate->fields == 2u) && (alternate->qualifiers == 2u) &&
            (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = alternate->name, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = "ldg_alternate__R", .ci = EMBED_FALSE)),
        "classes: an alternate class is a class of its own, and the class before it keeps its opcode and fields");
    check_that((ldg->qualifiers == 6u) &&
                   (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = ldg->qualifier[0].list,
                               .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "E", .ci = EMBED_FALSE)) &&
                   (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = ldg->qualifier[0].standing,
                               .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "noe", .ci = EMBED_FALSE)) &&
                   (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = ldg->qualifier[0].operand,
                               .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "e", .ci = EMBED_FALSE)),
               "qualifiers: the global load's six slash operands, the first E with its default noe on e");
    check_that((EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = ldg->qualifier[5].list,
                           .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "WIDEONLY", .ci = EMBED_FALSE)) &&
                   (ldg->qualifier[5].standing[0] == '\0') && (mov->qualifiers == 0u) && (ldc->qualifiers == 1u),
               "qualifiers: a slash operand with no default has none, and the move has no qualifier");
    check_that(set.choices == 25u,
               "qualifiers: the choices of the six lists that a class names are kept, and no other list's");
    check_that(set.rows == 7u, "qualifiers: the rows of each table that a field writes through are kept");
    unsigned long long qualified_low = 0ULL;
    unsigned long long qualified_high = 0ULL;
    tables_field_write(tables_field_named(ldg, "opcode"), &qualified_low, &qualified_high, ldg->opcode);
    tables_field_write(tables_field_named(ldg, "e"), &qualified_low, &qualified_high, 1ULL);
    tables_field_write(tables_field_named(ldg, "sz"), &qualified_low, &qualified_high, 4ULL);
    tables_field_write(tables_field_named(ldg, "mem"), &qualified_low, &qualified_high, 0ULL);
    char qualified[64];
    check_that(
        (tables_class_qualified(&set, ldg, qualified_low, qualified_high, qualified, EMBED_SIZEOF(qualified)) == 1u) &&
            (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = qualified, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = ".E",
                        .ci = EMBED_FALSE)),
        "qualifiers: a load with e set and every other choice its default writes .E");
    tables_field_write(tables_field_named(ldg, "sz"), &qualified_low, &qualified_high, 5ULL);
    check_that(
        (tables_class_qualified(&set, ldg, qualified_low, qualified_high, qualified, EMBED_SIZEOF(qualified)) == 2u) &&
            (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = qualified, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = ".E.64", .ci = EMBED_FALSE)),
        "qualifiers: sz of 5 writes the last name of its value, .E.64");
    tables_field_write(tables_field_named(ldg, "sz"), &qualified_low, &qualified_high, 4ULL);
    tables_field_write(tables_field_named(ldg, "mem"), &qualified_low, &qualified_high, 4ULL);
    check_that(
        (tables_class_qualified(&set, ldg, qualified_low, qualified_high, qualified, EMBED_SIZEOF(qualified)) == 2u) &&
            (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = qualified, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = ".E.CONSTANT", .ci = EMBED_FALSE)),
        "qualifiers: mem of 4 reads the first row of the table that gives 4, and writes .E.CONSTANT");
    tables_field_write(tables_field_named(ldg, "mem"), &qualified_low, &qualified_high, 5ULL);
    check_that(
        (tables_class_qualified(&set, ldg, qualified_low, qualified_high, qualified, EMBED_SIZEOF(qualified)) == 3u) &&
            (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = qualified, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = ".E.STRONG.SM", .ci = EMBED_FALSE)),
        "qualifiers: mem of 5 writes .E.STRONG.SM, in the order of the FORMAT");
    tables_field_write(tables_field_named(ldg, "wide"), &qualified_low, &qualified_high, 1ULL);
    check_that(
        (tables_class_qualified(&set, ldg, qualified_low, qualified_high, qualified, EMBED_SIZEOF(qualified)) == 4u) &&
            (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = qualified, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = ".E.STRONG.SM.WIDE", .ci = EMBED_FALSE)),
        "qualifiers: a slash operand with no default writes the name of its value where it has one");
    tables_field_write(tables_field_named(ldg, "wide"), &qualified_low, &qualified_high, 0ULL);
    tables_field_write(tables_field_named(ldg, "mem"), &qualified_low, &qualified_high, 9ULL);
    check_that(
        (tables_class_qualified(&set, ldg, qualified_low, qualified_high, qualified, EMBED_SIZEOF(qualified)) == 1u) &&
            (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = qualified, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = ".E",
                        .ci = EMBED_FALSE)),
        "qualifiers: a value of mem that no row gives writes none of the three qualifiers in it");
    tables_field_write(tables_field_named(ldg, "mem"), &qualified_low, &qualified_high, 6ULL);
    check_that(
        (tables_class_qualified(&set, ldg, qualified_low, qualified_high, qualified, EMBED_SIZEOF(qualified)) == 3u) &&
            (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = qualified, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = ".E.CONSTANT.PRIVATE", .ci = EMBED_FALSE)),
        "qualifiers: a choice with no value takes the value after the choice before it, PRIVATE 1");
    check_that((tables_class_qualified(&set, ldc, read_low, read_high, qualified, EMBED_SIZEOF(qualified)) == 1u) &&
                   (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = qualified, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                               .other = ".64", .ci = EMBED_FALSE)) &&
                   (tables_class_qualified(&set, mov, low, high, qualified, EMBED_SIZEOF(qualified)) == 0u) &&
                   (qualified[0] == '\0'),
               "qualifiers: the constant load of 64 bits writes .64, and the move writes nothing");
    unsigned long long alternate_low = 0ULL;
    unsigned long long alternate_high = 0ULL;
    tables_field_write(tables_field_named(alternate, "opcode"), &alternate_low, &alternate_high, alternate->opcode);
    check_that((tables_class_qualified(&set, alternate, alternate_low, alternate_high, qualified,
                                       EMBED_SIZEOF(qualified)) == 1u) &&
                   (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = qualified, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                               .other = ".WIDE", .ci = EMBED_FALSE)),
               "qualifiers: a slash operand with no field and no default writes the one choice of its list");
    check_that(set.refused[0] == '\0', "qualifiers: a text with every name inside its bound is not refused");
    tables_set_freed(&set);
    check_that((set.class_ == EMBED_NULL) && (set.count == 0u) && (set.choice == EMBED_NULL) && (set.choices == 0u) &&
                   (set.row == EMBED_NULL) && (set.rows == 0u),
               "classes: the set freed contains nothing");

    TablesSet past = {EMBED_NULL, 0u, 0u,         EMBED_NULL, 0u,         EMBED_NULL, 0u,         {0},
                      EMBED_NULL, 0u, EMBED_NULL, 0u,         EMBED_NULL, 0u,         EMBED_NULL, 0u};
    check_that(!tables_set_read(&past, (const unsigned char *)s_past_bound, EMBED_SIZEOF(s_past_bound) - 1u) &&
                   (EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = past.refused, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                               .other = "FORMAT PREDICATE", .ci = EMBED_FALSE)),
               "refused: a default past the bound of a name refuses the text, with the line that holds it");
    tables_set_freed(&past);
    check_that(
        !tables_set_read(&past, (const unsigned char *)s_list_past_bound, EMBED_SIZEOF(s_list_past_bound) - 1u) &&
            (EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = past.refused, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = "SEM ", .ci = EMBED_FALSE)) &&
            (past.count == 1u) && (past.choice == EMBED_NULL) && (past.choices == 0u) && (past.row == EMBED_NULL) &&
            (past.rows == 0u),
        "refused: a choice past the bound of a name refuses the text, and the set keeps no choice and no row");
    tables_set_freed(&past);
    {
        TablesSet many = {EMBED_NULL, 0u, 0u,         EMBED_NULL, 0u,         EMBED_NULL, 0u,         {0},
                          EMBED_NULL, 0u, EMBED_NULL, 0u,         EMBED_NULL, 0u,         EMBED_NULL, 0u};
        const int read =
            tables_set_read(&many, (const unsigned char *)s_conditions_many, EMBED_SIZEOF(s_conditions_many) - 1u);
        const TablesClass *const moved = read ? tables_class_named(&many, "mov__R") : EMBED_NULL;
        const char *failed_many = EMBED_NULL;
        unsigned long long many_low = 0ULL;
        unsigned long long many_high = 0ULL;
        if (moved != EMBED_NULL)
        {
            tables_field_write(tables_field_named(moved, "Rd"), &many_low, &many_high, 17ULL);
        }
        check_that((moved != EMBED_NULL) && (moved->conditions == 17u) &&
                       !tables_class_legal(&many, moved, many_low, many_high, &failed_many) &&
                       (failed_many != EMBED_NULL) &&
                       (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = failed_many, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                   .other = "((Rd)!=17)", .ci = EMBED_FALSE)),
                   "conditions: a class keeps all 17 of its conditions, and the seventeenth judges an encoding");
        tables_set_freed(&many);
    }
    check_that(!tables_set_read(&past, (const unsigned char *)s_condition_text_past_bound,
                                EMBED_SIZEOF(s_condition_text_past_bound) - 1u) &&
                   (EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = past.refused, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                               .other = " ((Rd)!=1)&&((Rd)!=2)", .other_cap = PLATFORM_TEXT_TO_TERMINATOR,
                               .ci = EMBED_FALSE) != EMBED_NULL),
               "refused: a condition past the bound of its text refuses the text, with its line");
    tables_set_freed(&past);
    for (embed_word each = 0u; each < EMBED_SIZEOF(s_refused) / EMBED_SIZEOF(s_refused[0]); each += 1u)
    {
        const embed_word size =
            EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = s_refused[each].text, .cap = PLATFORM_TEXT_TO_TERMINATOR);
        check_that(
            !tables_set_read(&past, (const unsigned char *)s_refused[each].text, size) &&
                (EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = past.refused, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = s_refused[each].line, .ci = EMBED_FALSE)),
            s_refused[each].what);
        tables_set_freed(&past);
    }
    {
        TablesSet wide = {EMBED_NULL, 0u, 0u,         EMBED_NULL, 0u,         EMBED_NULL, 0u,         {0},
                          EMBED_NULL, 0u, EMBED_NULL, 0u,         EMBED_NULL, 0u,         EMBED_NULL, 0u};
        const int read = tables_set_read(&wide, (const unsigned char *)s_wide_class, EMBED_SIZEOF(s_wide_class) - 1u);
        const TablesClass *const atom = read ? tables_class_named(&wide, "atom__R") : EMBED_NULL;
        const TablesField *const sb = (atom != EMBED_NULL) ? tables_field_named(atom, "Sb") : EMBED_NULL;
        check_that((sb != EMBED_NULL) && (atom->fields == 3u) &&
                       (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = sb->operand, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                   .other = "Sb1 convertFloatType(ofmt == `OFMT@E8M7_V2 || ofmt == `OFMT@BF16_V2, "
                                            "E8M7Imm, ofmt == `OFMT@E6M9_V2, E6M9Imm, F16Imm)",
                                   .ci = EMBED_FALSE)),
                   "fields: a field operand of 117 bytes is kept whole, and a field of no bits is no field");
        unsigned long long sized_low = 0ULL;
        unsigned long long sized_high = 0ULL;
        unsigned int nine = 0u;
        unsigned int halves = 0u;
        if (atom != EMBED_NULL)
        {
            tables_field_write(tables_field_named(atom, "sz"), &sized_low, &sized_high, 8ULL);
            nine = tables_class_bytes(atom, sized_low, sized_high);
            tables_field_write(tables_field_named(atom, "sz"), &sized_low, &sized_high, 7ULL);
            halves = tables_class_bytes(atom, sized_low, sized_high);
        }
        check_that((atom != EMBED_NULL) && (atom->sizes == 9u) && (nine == 8u),
                   "size: the ninth choice of a size list, F64RN, reads eight bytes");
        check_that(halves == 4u, "size: F16x2RN, two halves of 16 bits, reads four bytes");
        tables_set_freed(&wide);
    }
    encoded_checked();
    opcodes_checked();

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "tables_read_check: ");
        mmgr_line_decimal(output_line, s_checks, 1u);
        mmgr_line_put(output_line, " checks, ");
        mmgr_line_decimal(output_line, s_failed, 1u);
        mmgr_line_put(output_line, " failed");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return (s_failed == 0u) ? 0 : 1;
}
