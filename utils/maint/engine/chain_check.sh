#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# Builds and runs the things that work off the ladder's relations and the query protocol's ask. They need no device,
# toolchain or machine file:
#
#   - `kdm_write` writes a part's .kdm: every arrangement of primitives that produces each operator.
#   - `chain_check` reads how much of a relation the ladder's own cases decide.
#   - `gate_descent` runs the gate as orior's descent, and checks it against every arrangement asked every case.
#   - `hadamard_order_check` holds the known order of asks to its exact claims, and measures the contention read.
#   - `query_put_check` holds the ask to what it answers at addresses of a known state, and finds a clock.
#   - `answer_read_check` holds the read of an ask to P11's four answers and gray.
#   - `kqr_check` holds R, the .kqr's reader and writer, to what its oracle says of it. It does this on a record it
#     writes, and on the part's own, written as records and read back as its bytes.
#   - `who_check` holds a who to what the who table gives, and every write to the who that the run records of it.
#   - `qry_rows_check` holds a row of a table of the run to its who and its columns as passed. It holds a text of the
#     table of texts to its number, passed once.
#   - `qry_files_check` holds the files that one record does not hold to how the run reads them and places them. These
#     are a file larger than half a ring and the additions to a file.
#   - `qry_named_check` holds the latest record of each of many names, read in one walk of the run, to what
#     qry_member_latest gives for each name.
#   - `qry_settled_check` holds the mean wait of a member for the run's writer to 4 ms, where the writer pauses 1 ms.
#   - `kdecode_check` holds orior_kdecode's select over a run's tables to what the run holds. It does this on the run
#     that the checks above wrote.
#   - `ksc_check` holds the .ksc's reader and writer to what its users read of it. A question's rows go again under a
#     who line, the rows let go come back, and the part's cost rows go again as they were.
#   - `krf_check` holds the .krf's reader and writer to what its users read of it. A row that a k-file let go stays
#     with its type, the run's name, the reason and its text, under a who line.
#   - `frame_check` holds the frame's walk, orior_krs_write's head and fixed lines, the kernel mode's place, and a
#     register's reading at the position to the .ksc's rows. It holds orior_krs_write's frame lines to the table of
#     frame forms and the named ruleset.
#   - `frame_relation_check` holds the frame relations' host answers, their tuple places, and the thread that their
#     fields come from. It holds the channel's fill word and block to the carrier's own.
#   - `wide_relation_check` holds the wide relations' host answers in 64 bits and the case's pair. It holds the word
#     that one question of a wide form reads, and the registers of the pair.
#   - `turning_check` holds a ladder form's case of a turn. That is the first case of its relation whose three readings
#     in the register pass are apart, the shift up's (3, 4) among them.
#   - `standing_check` holds one form located for the encodings that answer as it does. A turn outside its operands is
#     its own. A bit of an operand, the key or the scheduler's word is another's. The set folded keeps the oldest.
#   - `machine_kept_check` holds the machine file that a pass leaves to the one that it found. The gate's file takes
#     its place, and no final run of the vendor's writer arranges it again.
#   - `relation_check` holds the relation of a form, from the plain read and the guarded read. A predicate relation
#     that the guarded read answers replaces a copy of the second word that the plain read answers. The predicate runs
#     of a form in the part's .khw give the bits where the guarded read writes P0 and PT.
#   - `frame_round_check` holds the frame round of a pass that does not discover, in a run of its own. The check's
#     carrier answers a lane place and a block place, and the round keeps both as forms.
#   - `halted_round_check` holds the fields of a frame form on a carrier that halts the run. The carrier halts once
#     before the turns and once before the register rounds, each in a run of its own. The form keeps the phase and
#     the runs that the rounds before the halt left.
#   - `round_related_check` holds the reads of a round that the state machine of the learner takes its forms from. It
#     answers the questions itself.
#   - `stale_check` holds a form of a ruleset filled from its arguments and the fixed registers, and the texts of a
#     stale question composed from the forms.
#   - `tables_funnel_check` holds the vendor's tables read off a capture of its disassembler. These are the records,
#     the archive's LZ4 blocks unpacked with one window, and the latencies gathered from the copies.
#   - `tables_read_check` holds the vendor's instruction set read: the classes, their opcodes and fields, the fields
#     joined on one line, and the class of an encoding. Also the encoding of a class from its fields, and the seed of
#     a wide parameter that the set gives.
#   - `constant_check` holds rule 13: a read of the constant bank past the bank, or of a bank the container does not
#     have.
#   - `naming_check` holds the vendor's writer's texts on forms written by hand. These are the name by relation, the
#     mark on a take form's second word, and a flag bit that prints nothing. Last is the guard before the operation.
#   - `assemble_check` holds a text assembled against learned forms. A register goes into a run only where every bit
#     of its number fits the run.
#   - `container_check` holds the container of the carrier's launches. Its parameter bank ends past the shared region
#     at 0x178, and its code section holds the registers and the exits of interface_ask.
#   - `cubin_listing_check` holds the cut of a cubin's listing into each kernel's, as the vendor prints a kernel's code
#     read alone. That is its instruction lines, each label put as its offset, and a branch note put as one space.
#   - `kdm_check` holds the .kdm's reader and writer and the block rule to what their users read of them. The section
#     and the pipes go again under who lines, and the part's section goes again as it was.
#   - `survivors_check` holds the gate to P2 on the ladder's own relations.
#   - `scheduler_check` holds a round to P13 on the run channel's dry carrier.
#   - `record_identity_check` holds R's identity of a question to the carrier's safety word. A late probe has an
#     identity of its own. Every other question keeps the identity of its code.
#   - `overseer_check` holds the overseer's conference to its consensus and its lessons, in a run of its own. The
#     carrier refuses every question and reaches no part.
#   - `query_interface_check` walks asks from inside the cell. Every ending stays as the answer of the address that
#     caused it.
#   - `query_order_check` puts the known order of asks to the host on a clock that the asks find, and solves every
#     link.
#   - `stem_group_check` holds the stem membership rule: groups on anchors, the same in every order.
#   - `branch_side_check` asks the host whether the side that a branch reads from leaves a mark.
#   - `gnascor_trace` puts gnascor_scenario.txt's sides to the host as real asks, and gnascor_read.py reads the states.
#
#     utils/maint/engine/chain_check.sh
#     utils/maint/engine/chain_check.sh sm_86 src/cu/transpiler/lstar/protocol/table/sm_86.kdm
#     CHAIN_ONLY="relation_check stale_check" utils/maint/engine/chain_check.sh
#
# With arguments it writes that part's .kdm to that path; with none it runs every check and stops. The harness gives
# each script the word of its run's place, --host or --device. No check here needs a device, and kdm_write takes no
# such word
set -u
CHAIN_WORDS=()
for word in "$@"; do
    case "$word" in
    --host | --device) ;;
    *) CHAIN_WORDS+=("$word") ;;
    esac
done
set -- "${CHAIN_WORDS[@]+"${CHAIN_WORDS[@]}"}"

# The programs that a check of CHAIN_ONLY runs beside its own. The build leaves out a program that CHAIN_ONLY does not
# name, and the check then has nothing to start
for word in ${CHAIN_ONLY:-}; do
    case "$word" in
    scheduler_check | frame_round_check | halted_round_check | overseer_check) CHAIN_ONLY+=" overseer_carrier" ;;
    kqr_check)
        CHAIN_ONLY+=" who_check qry_rows_check qry_files_check qry_named_check qry_settled_check frame_check"
        CHAIN_ONLY+=" krf_check ksc_check kdm_check"
        ;;
    query_interface_check) CHAIN_ONLY+=" query_walk bus_enum_check classify_walk" ;;
    *) ;;
    esac
done

# chain_wanted NAME: whether the check NAME runs. CHAIN_ONLY names the checks to run, apart by spaces, and every check
# runs where it is empty. A check that runs in a run of its own goes by the name of its first program
chain_wanted()
{
    [ -z "${CHAIN_ONLY:-}" ] && return 0
    case " $CHAIN_ONLY " in
    *" $1 "*) return 0 ;;
    esac
    return 1
}

TOP="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
source "$TOP/ui/cli/toolchain_where.sh"
source "$TOP/includes/build_sources.sh"
OUT="$TOP/build/engine"
mkdir -p "$OUT"
# The checks are programs of the platform. Each source compiles one time into an object of build/shared_objects, and
# compiles again only where it or a header that it reads changed (shared_objects.sh). All the objects take one set of
# words. Thus a source that two checks link is one object. The words hold the include folders of every check, and no
# header name is in two of them. The compiles run at the same time, as many as the host has processors
PROTOCOL="$TOP/src/cu/transpiler/lstar/protocol"
INTERFACE="$TOP/src/cu/transpiler/lstar/interface"
CHECKS="$TOP/utils/test/src/cu/transpiler"
NVIDIA="$TOP/src/cu/transpiler/vendor_bin_layouts/nvidia"
LAYOUTS="$TOP/src/cu/transpiler/vendor_bin_layouts"
SIFT="$TOP/includes/compute/instrument/orior"
CHAIN_WORDS=(cc -std=c11 "${FILE_DEFS_LTO_CC[@]}" "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" -O2 -Wall -Wextra
    "${EXACT_TYPES_FLAGS[@]}" -I "$PROTOCOL/teacher" -I "$PROTOCOL/query" -I "$PROTOCOL/gate" -I "$PROTOCOL/order"
    -I "$TOP/src/cu/engine" -I "$SIFT")
# the words of a link. Each object holds the words of its compile, and the link of LTO gets the optimization again
CHAIN_LINK=(cc -std=c11 "${FILE_DEFS_LTO_CC[@]}" "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" -O2)

# The sources that many checks link: MMgr's line, the platform and the carcer, then the formats with them. Last are the
# exact integers, which hold the platform themselves
CHAIN_BASE=("${FILE_DEFS_LINEA[@]}" "${EXACT_TYPES_PLATFORM[@]}" "${EXACT_TYPES_CARCER[@]}")
CHAIN_FORMATS=("${FILE_DEFS_FORMATS[@]}" "${CHAIN_BASE[@]}")
CHAIN_INTEGERS=("${EXACT_TYPES_ARITHMETIC[@]}")
# the run channel, the overseer and the interface, which the checks of a round link. The run channel reads a probe's
# schedule through the vendor's tables, as the carrier does
CHAIN_CHANNEL=("$PROTOCOL/teacher/run_channel/run_channel.c" "$PROTOCOL/teacher/run_channel/run_channel_lines.c")
CHAIN_BESIDE=("$PROTOCOL/overseer/overseer.c" "$INTERFACE/lstar_interface.c"
    "${PLATFORM_PROBE[@]}" "$INTERFACE/interface_names.c" "$NVIDIA/cubin_safe/constant.c" "$NVIDIA/tables/nvidia_read.c" "$NVIDIA/tables/choices.c"
    "$NVIDIA/tables/nvidia_print.c" "$NVIDIA/sass_machine/schedule.c")
# the check of the scheduler includes the source of the run channel, and links the rest alone, its logic among them
CHAIN_ROUND=("${CHAIN_CHANNEL[@]}" "${CHAIN_BESIDE[@]}")
# the teacher's sources but its program, khw_learn.c, which the relation's check and the frame round's check link
TEACHER=()
for source in "$PROTOCOL"/khw_learn/*.c; do
    [ "$(basename "$source")" = khw_learn.c ] || TEACHER+=("$source")
done
CHAIN_TEACHER=("${TEACHER[@]}" "$TOP"/includes/file_defs/khw/khw_write/*.c "$TOP/includes/file_defs/vendor_writer_run.c"
    "$PROTOCOL/query/answer_read.c" "$PROTOCOL/gate/survivors.c" "$PROTOCOL/order/scheduler.c"
    "$LAYOUTS/container_layout.c" "${CHAIN_ROUND[@]}")

# chain_program NAME SOURCE...: the program NAME of build/engine and its sources. In the phase "sources", the call adds
# each source that the list does not hold yet to CHAIN_SOURCES. In the phase "objects", it adds the name, the count of
# its objects and the objects to CHAIN_PLAN
declare -A CHAIN_SEEN=()
CHAIN_SOURCES=()
CHAIN_PLAN=()
chain_program()
{
    local name="$1"
    shift
    local source
    # CHAIN_ONLY must name a program, or the build leaves it out
    chain_wanted "$name" || return 0
    if [ "$CHAIN_PHASE" = sources ]; then
        for source in "$@"; do
            shared_objects_plain "$source"
            [ -n "${CHAIN_SEEN[$SHARED_OBJECTS_PLAIN]+set}" ] && continue
            CHAIN_SEEN[$SHARED_OBJECTS_PLAIN]=1
            CHAIN_SOURCES+=("$SHARED_OBJECTS_PLAIN")
        done
        return 0
    fi
    shared_objects_built CHAIN_WORDS "$@" || exit 1
    CHAIN_PLAN+=("$name" "${#SHARED_OBJECTS[@]}" "${SHARED_OBJECTS[@]}")
}

# every program of the chain, with the sources that it links
chain_programs()
{
    chain_program kdm_write "$TOP/includes/file_defs/kdm/kdm_write.c" "$PROTOCOL/gate/chain_build.c" "${CHAIN_FORMATS[@]}"
    chain_program chain_check "$CHECKS/lstar/protocol/chain_check.c" "$PROTOCOL/gate/chain_build.c" "${CHAIN_FORMATS[@]}"
    # the descent is orior's own, and orior reads exact integers
    chain_program gate_descent "$CHECKS/lstar/protocol/gate_descent.c" "$PROTOCOL/gate/chain_build.c" \
        "$SIFT/orior_core.c" "$SIFT/orior_field.c" "$SIFT/orior_steer.c" "$SIFT/orior_steer_count.c" \
        "$SIFT/orior_steer_plan.c" "$SIFT/scan.c" "${FILE_DEFS_FORMATS[@]}" "${CHAIN_INTEGERS[@]}"
    chain_program hadamard_order_check "$CHECKS/lstar/protocol/hadamard_order_check.c" "$PROTOCOL/order/hadamard_order.c" \
        "${CHAIN_INTEGERS[@]}"
    chain_program query_put_check "$CHECKS/lstar/protocol/query_put_check.c" "$PROTOCOL/query/query_put.c" "${CHAIN_BASE[@]}"
    chain_program answer_read_check "$CHECKS/lstar/protocol/answer_read_check.c" "$PROTOCOL/query/answer_read.c" \
        "${CHAIN_BASE[@]}"
    chain_program frame_relation_check "$CHECKS/lstar/parser/frame_relation_check.c" "${CHAIN_BASE[@]}"
    chain_program wide_relation_check "$CHECKS/lstar/parser/wide_relation_check.c" "${CHAIN_BASE[@]}"
    chain_program turning_check "$CHECKS/lstar/parser/turning_check.c" "$PROTOCOL/khw_learn/turning.c" "${CHAIN_BASE[@]}"
    chain_program standing_check "$CHECKS/lstar/parser/standing_check.c" "$PROTOCOL/khw_learn/standing.c" "${CHAIN_BASE[@]}"
    chain_program relation_check "$CHECKS/lstar/parser/relation_check.c" "${CHAIN_TEACHER[@]}" "${CHAIN_FORMATS[@]}"
    chain_program frame_round_check "$CHECKS/lstar/parser/frame_round_check.c" "${CHAIN_TEACHER[@]}" "${CHAIN_FORMATS[@]}"
    chain_program halted_round_check "$CHECKS/lstar/parser/halted_round_check.c" "${CHAIN_TEACHER[@]}" \
        "${CHAIN_FORMATS[@]}"
    chain_program stale_check "$CHECKS/lstar/parser/stale_check.c" "${CHAIN_TEACHER[@]}" "${CHAIN_FORMATS[@]}"
    chain_program round_related_check "$CHECKS/lstar/parser/round_related_check.c" "${CHAIN_TEACHER[@]}" \
        "$NVIDIA/sass_machine/machine.c" "$NVIDIA/sass_machine/tokens.c" "$NVIDIA/sass_machine/branch_field.c" \
        "${CHAIN_FORMATS[@]}"
    chain_program machine_kept_check "$CHECKS/lstar/parser/machine_kept_check.c" \
        "$TOP/includes/file_defs/khw/khw_write/machine_kept.c" "${CHAIN_FORMATS[@]}"
    chain_program tables_funnel_check "$CHECKS/vendor_bin_layouts/nvidia/tables_funnel_check.c" "$NVIDIA/tables/funnel.c" \
        "$TOP/deps/base/includes/text/parsers/line_read.c" "${CHAIN_BASE[@]}"
    chain_program tables_read_check "$CHECKS/vendor_bin_layouts/nvidia/tables_read_check.c" "$NVIDIA/tables/nvidia_read.c" "$NVIDIA/tables/choices.c" \
        "$NVIDIA/tables/seed.c" "$TOP/deps/base/includes/text/parsers/line_read.c" "${CHAIN_BASE[@]}"
    chain_program constant_check "$CHECKS/vendor_bin_layouts/nvidia/constant_check.c" "$NVIDIA/cubin_safe/constant.c" \
        "$NVIDIA/tables/nvidia_read.c" "$NVIDIA/tables/choices.c" "$NVIDIA/tables/nvidia_print.c" "$TOP/deps/base/includes/text/parsers/line_read.c" "$TOP/deps/base/includes/file_defs/qry/writer"/*.c "$TOP/deps/base/includes/file_defs/ksg/ksg_seal.c" "$TOP/deps/base/includes/file_defs/ksg/ksg_writing.c" \
        "${PLATFORM_QRY_RUN[@]}" "$TOP/deps/base/includes/file_defs/qry/qry_read.c" "${CHAIN_BASE[@]}"
    chain_program naming_check "$CHECKS/vendor_bin_layouts/nvidia/naming_check.c" \
        "$TOP/includes/file_defs/khw/khw_machine_write/form_text.c" \
        "$TOP/includes/file_defs/khw/khw_machine_write/opening.c" "$NVIDIA/tables/nvidia_read.c" "$NVIDIA/tables/choices.c" \
        "$NVIDIA"/sass_machine/*.c "$NVIDIA"/sass_assemble/*.c "$NVIDIA/cubin_write.c" "$LAYOUTS/container_write.c" \
        "$LAYOUTS/container_pattern.c" "$LAYOUTS/container_layout.c" "${CHAIN_FORMATS[@]}"
    chain_program assemble_check "$CHECKS/vendor_bin_layouts/nvidia/assemble_check.c" "$NVIDIA"/sass_machine/*.c \
        "$NVIDIA"/sass_assemble/*.c "$NVIDIA/tables/nvidia_read.c" "$NVIDIA/tables/choices.c" "${CHAIN_FORMATS[@]}"
    chain_program container_check "$CHECKS/vendor_bin_layouts/nvidia/container_check.c" "$NVIDIA/cubin_write.c" \
        "$LAYOUTS/container_write.c" "$LAYOUTS/container_pattern.c" "$LAYOUTS/container_layout.c" "${CHAIN_FORMATS[@]}"
    chain_program cubin_listing_check "$CHECKS/vendor_bin_layouts/nvidia/cubin_listing_check.c" \
        "$NVIDIA/cubin_listing/cut.c" "${CHAIN_BASE[@]}"
    chain_program gate_lists_check "$CHECKS/vendor_bin_layouts/nvidia/gate_lists_check.c" \
        "$NVIDIA/cubin_safe/verdicts.c" "$TOP/deps/base/includes/text/parsers/line_read.c" "${CHAIN_BASE[@]}"
    chain_program address_check "$CHECKS/vendor_bin_layouts/nvidia/address_check.c" \
        "$NVIDIA"/measuring_stick_query/*.c "$INTERFACE/lstar_interface.c" "${PLATFORM_PROBE[@]}" "$INTERFACE/interface_names.c" \
        "$NVIDIA/cubin_safe/constant.c" "$NVIDIA/tables/nvidia_read.c" "$NVIDIA/tables/choices.c" "$NVIDIA/tables/nvidia_print.c" \
        "$TOP/deps/base/includes/text/parsers/line_read.c" "$TOP/deps/base/includes/file_defs/qry/writer"/*.c "$TOP/deps/base/includes/file_defs/ksg/ksg_seal.c" "$TOP/deps/base/includes/file_defs/ksg/ksg_writing.c" "${PLATFORM_QRY_RUN[@]}" \
        "$TOP/deps/base/includes/file_defs/qry/qry_read.c" "${CHAIN_BASE[@]}"
    chain_program seeds_check "$CHECKS/vendor_bin_layouts/nvidia/seeds_check.c" \
        "$NVIDIA/sass_listing_seeds/memory_operands.c" "$NVIDIA/sass_listing_seeds/qualifiers.c" "${CHAIN_BASE[@]}"
    local format
    for format in kqr who ksc krf kdm; do
        chain_program "${format}_check" "$TOP/utils/test/src/cu/types/file_defs/$format/${format}_check.c" "${CHAIN_FORMATS[@]}"
    done
    chain_program qry_rows_check "$TOP/utils/test/src/cu/types/file_defs/qry/qry_rows_check.c" "${CHAIN_FORMATS[@]}"
    chain_program qry_files_check "$TOP/utils/test/src/cu/types/file_defs/qry/qry_files_check.c" "${CHAIN_FORMATS[@]}"
    chain_program qry_named_check "$TOP/utils/test/src/cu/types/file_defs/qry/qry_named_check.c" "${CHAIN_FORMATS[@]}"
    chain_program qry_settled_check "$TOP/utils/test/src/cu/types/file_defs/qry/qry_settled_check.c" "${CHAIN_FORMATS[@]}"
    chain_program frame_check "$CHECKS/lstar/protocol/frame_check.c" "$TOP/includes/file_defs/krs/krs_write/head.c" \
        "$TOP/includes/file_defs/krs/krs_write/fixed.c" "$TOP/includes/file_defs/krs/krs_write/frame_forms.c" \
        "$TOP/includes/file_defs/krs/krs_write/krs_write_words.c" "$TOP/includes/file_defs/khw/khw_machine_write/opening.c" \
        "${CHAIN_FORMATS[@]}"
    chain_program survivors_check "$CHECKS/lstar/protocol/survivors_check.c" "$PROTOCOL/gate/survivors.c" "${CHAIN_BASE[@]}"
    chain_program scheduler_check "$CHECKS/lstar/protocol/scheduler_check.c" "$PROTOCOL/order/scheduler.c" "$PROTOCOL/teacher/run_channel/run_channel_lines.c" \
        "${CHAIN_BESIDE[@]}" "${CHAIN_FORMATS[@]}"
    chain_program overseer_check "$CHECKS/lstar/protocol/overseer_check.c" "${CHAIN_ROUND[@]}" "${CHAIN_FORMATS[@]}"
    chain_program record_identity_check "$CHECKS/lstar/protocol/record_identity_check.c" "${CHAIN_ROUND[@]}" \
        "${CHAIN_FORMATS[@]}"
    chain_program overseer_carrier "$CHECKS/lstar/protocol/overseer_carrier.c" "${CHAIN_FORMATS[@]}"
    # the walk runs as its own program, in a child the cell can lose
    chain_program query_walk "$PROTOCOL/query/query_walk.c" "$PROTOCOL/query/query_put.c" "${CHAIN_FORMATS[@]}"
    chain_program query_interface_check "$CHECKS/lstar/protocol/query_interface_check.c" "$PROTOCOL/query/query_interface.c" \
        "$INTERFACE/lstar_interface.c" "${PLATFORM_PROBE[@]}" "$INTERFACE/interface_names.c" "${CHAIN_FORMATS[@]}"
    chain_program query_order_check "$CHECKS/lstar/protocol/query_order_check.c" "$PROTOCOL/order/query_order.c" \
        "$PROTOCOL/query/query_put.c" "$PROTOCOL/order/hadamard_order.c" "${CHAIN_INTEGERS[@]}"
    chain_program stem_group_check "$CHECKS/lstar/protocol/stem_group_check.c" "$PROTOCOL/order/stem_group.c" "${CHAIN_BASE[@]}"
    chain_program branch_side_check "$CHECKS/lstar/protocol/branch_side_check.c" "$PROTOCOL/order/query_order.c" \
        "$PROTOCOL/query/query_put.c" "$PROTOCOL/order/hadamard_order.c" "${CHAIN_INTEGERS[@]}"
    chain_program gnascor_trace "$TOP/utils/maint/engine/gnascor_trace.c" "$PROTOCOL/query/query_put.c" "${CHAIN_BASE[@]}"
    chain_program host_entry_check "$CHECKS/lstar/protocol/host_entry_check.c" "${CHAIN_BASE[@]}"
    chain_program classify_walk "$PROTOCOL/query/classify_walk.c" "${CHAIN_FORMATS[@]}"
    chain_program bus_enum_check "$CHECKS/lstar/protocol/bus_enum_check.c" "$PROTOCOL/query/bus_enum.c" \
        "$PROTOCOL/query/bus_enum_walk.c" "$PROTOCOL/query/query_interface.c" "$INTERFACE/lstar_interface.c" \
        "${PLATFORM_PROBE[@]}" "$INTERFACE/interface_names.c" "${CHAIN_FORMATS[@]}"
}

# every source of every program compiled at the same time, then the objects of each program found
CHAIN_PHASE=sources
chain_programs
shared_objects_built CHAIN_WORDS "${CHAIN_SOURCES[@]}" || exit 1
echo "  chain: ${#CHAIN_SOURCES[@]} sources, $SHARED_OBJECTS_COMPILED compiled"
CHAIN_PHASE=objects
chain_programs

# chain_linked NAME OBJECT...: the program NAME linked from its objects, where no program is there or an object is
# newer than it. A link that fails puts the name in CHAIN_FAILED, and its words stay in build/engine/NAME.link.log
CHAIN_FAILED="$OUT/chain_links.failed"
rm -f "$CHAIN_FAILED"
chain_linked()
{
    local name="$1"
    shift
    local program="$OUT/$name"
    [ -f "$program.exe" ] && program="$program.exe"
    local object
    local stale=1
    if [ -f "$program" ]; then
        stale=0
        for object in "$@"; do
            [ "$object" -nt "$program" ] && stale=1 && break
        done
    fi
    [ "$stale" -eq 1 ] || return 0
    if "${CHAIN_LINK[@]}" -o "$OUT/$name" "$@" "${EXACT_TYPES_LIBRARIES[@]}" > "$OUT/$name.link.log" 2>&1; then
        rm -f "$OUT/$name.link.log"
    else
        echo "$name" >> "$CHAIN_FAILED"
    fi
}

# the links of the programs at the same time, as many as the host has processors
CHAIN_LINKS=0
CHAIN_RUNNING=0
at=0
while [ "$at" -lt "${#CHAIN_PLAN[@]}" ]; do
    name="${CHAIN_PLAN[$at]}"
    count="${CHAIN_PLAN[$((at + 1))]}"
    if [ "$CHAIN_RUNNING" -ge "$SHARED_OBJECTS_JOBS" ]; then
        wait -n
        CHAIN_RUNNING=$((CHAIN_RUNNING - 1))
    fi
    chain_linked "$name" "${CHAIN_PLAN[@]:$((at + 2)):$count}" &
    CHAIN_RUNNING=$((CHAIN_RUNNING + 1))
    CHAIN_LINKS=$((CHAIN_LINKS + 1))
    at=$((at + 2 + count))
done
wait
if [ -f "$CHAIN_FAILED" ]; then
    while read -r name; do
        echo "  build failed: $name did not link"
        tail -20 "$OUT/$name.link.log"
    done < "$CHAIN_FAILED"
    rm -f "$CHAIN_FAILED"
    exit 1
fi
echo "  chain: $CHAIN_LINKS programs, each linked where an object is newer than it"
WALK="$OUT/query_walk"
if [ -f "$WALK.exe" ]; then
    WALK="$WALK.exe"
fi
CLASSIFY="$OUT/classify_walk"
if [ -f "$CLASSIFY.exe" ]; then
    CLASSIFY="$CLASSIFY.exe"
fi

cd "$TOP" || exit 1
# the .kdm written in a query run of its own, build/engine/kdm/qry (qry_run.sh), whose writer writes it in its place
if [ "$#" -gt 0 ]; then
    source "$TOP/src/cu/transpiler/lstar/protocol/qry_run.sh"
    qry_writer_built "$OUT"
    run_started "$OUT/kdm/qry"
    "$OUT/kdm_write" "$@"
    exit "$?"
fi
chain_wanted chain_check && { "$OUT/chain_check" || exit 1; }
chain_wanted gate_descent && { "$OUT/gate_descent" || exit 1; }
chain_wanted hadamard_order_check && { "$OUT/hadamard_order_check" || exit 1; }
chain_wanted query_put_check && { "$OUT/query_put_check" || exit 1; }
chain_wanted answer_read_check && { "$OUT/answer_read_check" || exit 1; }
chain_wanted frame_relation_check && { "$OUT/frame_relation_check" || exit 1; }
chain_wanted wide_relation_check && { "$OUT/wide_relation_check" || exit 1; }
chain_wanted turning_check && { "$OUT/turning_check" || exit 1; }
chain_wanted standing_check && { "$OUT/standing_check" || exit 1; }
chain_wanted machine_kept_check && { "$OUT/machine_kept_check" || exit 1; }
chain_wanted relation_check && { "$OUT/relation_check" "$TOP/src/cu/transpiler/lstar/protocol/table/sm_86.khw" || exit 1; }
chain_wanted stale_check && { "$OUT/stale_check" || exit 1; }
chain_wanted round_related_check && { "$OUT/round_related_check" "$TOP/src/cu/transpiler/lstar/protocol/table/sm_86.khw" || exit 1; }
chain_wanted tables_funnel_check && { "$OUT/tables_funnel_check" || exit 1; }
chain_wanted tables_read_check && { "$OUT/tables_read_check" || exit 1; }
chain_wanted constant_check && { "$OUT/constant_check" || exit 1; }
chain_wanted record_identity_check && { "$OUT/record_identity_check" || exit 1; }
chain_wanted naming_check && { "$OUT/naming_check" "$TOP/src/cu/transpiler/vendor_bin_layouts/nvidia/mnemonic_nvidia.tsv" || exit 1; }
chain_wanted assemble_check && { "$OUT/assemble_check" "$TOP/src/cu/transpiler/lstar/protocol/table/sm_86.khw" || exit 1; }
chain_wanted container_check && { "$OUT/container_check" "$TOP/src/cu/transpiler/vendor_bin_layouts/nvidia/elf64_nvidia.tsv" || exit 1; }
chain_wanted cubin_listing_check && { "$OUT/cubin_listing_check" || exit 1; }
chain_wanted address_check && { "$OUT/address_check" || exit 1; }
chain_wanted seeds_check && { "$OUT/seeds_check" || exit 1; }
chain_wanted gate_lists_check && { "$OUT/gate_lists_check" || exit 1; }
# R's check, the who's and the rows' in a run of their own, which ends with the subshell. Its writer writes the records
# and the file that holds them
if chain_wanted kqr_check; then
(
    source "$TOP/src/cu/transpiler/lstar/protocol/qry_run.sh"
    qry_writer_built "$OUT"
    unset QRY
    run_started "$OUT/kqr_runs"
    "$OUT/kqr_check" "$OUT" "$TOP/src/cu/transpiler/lstar/protocol/table/sm_86.kqr" &&
        "$OUT/who_check" "$OUT" &&
        "$OUT/qry_rows_check" &&
        "$OUT/qry_files_check" "$OUT" &&
        "$OUT/qry_named_check" &&
        "$OUT/qry_settled_check" &&
        "$OUT/frame_check" "$OUT" &&
        "$OUT/krf_check" "$OUT" &&
        "$OUT/ksc_check" "$OUT" "$TOP/src/cu/transpiler/lstar/protocol/table/sm_86.ksc" &&
        "$OUT/kdm_check" "$OUT" "$TOP/src/cu/transpiler/lstar/protocol/table/sm_86.kdm"
) || exit 1
# the file kdm_check passed its run, in its place once that run ended: it names the run's .qry, the newest
newest_run="$(ls -t "$OUT"/kqr_runs/query*.qry | head -1)"
command -v cygpath > /dev/null && newest_run="$(cygpath -m "$newest_run")"
if grep -qF "# $newest_run" "$OUT/kdm_check_put.kdm" 2> /dev/null; then
    echo "  the file the run held is in its place now the run has ended"
else
    echo "  the file the run held is NOT in its place now the run has ended"
    exit 1
fi
# the files of that run that one record does not hold, each in its place after the end of the run
"$OUT/qry_files_check" "$OUT" placed || exit 1
# orior_kdecode's select over the tables of that run, read once it ended
bash "$TOP/utils/test/src/cu/types/file_defs/kdecode_check.sh" "$newest_run" || exit 1
fi
# a run that drops a record places none of its files, on a writer of its own
if chain_wanted qry_dropped_check; then
(
    source "$TOP/src/cu/transpiler/lstar/protocol/qry_run.sh"
    qry_writer_built "$OUT"
    bash "$TOP/utils/test/src/cu/types/file_defs/qry/qry_dropped_check.sh" "$QRY_WRITER" "$OUT/qry_dropped" "$TOP"
) || exit 1
fi
chain_wanted survivors_check && { "$OUT/survivors_check" || exit 1; }
# the scheduler's check in a run of its own, ended with the subshell
if chain_wanted scheduler_check; then
(
    source "$TOP/src/cu/transpiler/lstar/protocol/qry_run.sh"
    qry_writer_built "$OUT"
    unset QRY
    run_started "$OUT/scheduler_runs"
    SCHEDULER_CARRIER="$OUT/overseer_carrier"
    [ -f "$SCHEDULER_CARRIER.exe" ] && SCHEDULER_CARRIER="$SCHEDULER_CARRIER.exe"
    command -v cygpath > /dev/null && SCHEDULER_CARRIER="$(cygpath -m "$SCHEDULER_CARRIER")"
    "$OUT/scheduler_check" "$OUT/scheduler_check.dry" "$SCHEDULER_CARRIER"
) || exit 1
fi
# the frame round's check in a run of its own, on the check's carrier that answers the frame, ended with the subshell
if chain_wanted frame_round_check; then
(
    source "$TOP/src/cu/transpiler/lstar/protocol/qry_run.sh"
    qry_writer_built "$OUT"
    unset QRY
    run_started "$OUT/frame_round_runs"
    FRAME_CARRIER="$OUT/overseer_carrier"
    [ -f "$FRAME_CARRIER.exe" ] && FRAME_CARRIER="$FRAME_CARRIER.exe"
    command -v cygpath > /dev/null && FRAME_CARRIER="$(cygpath -m "$FRAME_CARRIER")"
    "$OUT/frame_round_check" "$FRAME_CARRIER"
) || exit 1
fi
# the halted round's check, once for each of its starts, each in a run of its own ended with the subshell
if chain_wanted halted_round_check; then
for HALT_STARTS in 1 2; do
    (
        source "$TOP/src/cu/transpiler/lstar/protocol/qry_run.sh"
        qry_writer_built "$OUT"
        unset QRY
        run_started "$OUT/halted_round_runs_$HALT_STARTS"
        HALT_CARRIER="$OUT/overseer_carrier"
        [ -f "$HALT_CARRIER.exe" ] && HALT_CARRIER="$HALT_CARRIER.exe"
        command -v cygpath > /dev/null && HALT_CARRIER="$(cygpath -m "$HALT_CARRIER")"
        "$OUT/halted_round_check" "$HALT_CARRIER" "$HALT_STARTS"
    ) || exit 1
done
fi
# the overseer's check in a run of its own, whose writer takes the round the teacher passes critical, ended with the
# subshell
if chain_wanted overseer_check; then
(
    OVERSEER_CARRIER="$OUT/overseer_carrier"
    [ -f "$OVERSEER_CARRIER.exe" ] && OVERSEER_CARRIER="$OVERSEER_CARRIER.exe"
    command -v cygpath > /dev/null && OVERSEER_CARRIER="$(cygpath -m "$OVERSEER_CARRIER")"
    source "$TOP/src/cu/transpiler/lstar/protocol/qry_run.sh"
    qry_writer_built "$OUT"
    unset QRY
    run_started "$OUT/overseer_runs"
    "$OUT/overseer_check" "$OVERSEER_CARRIER"
) || exit 1
fi
chain_wanted host_entry_check && { "$OUT/host_entry_check" || exit 1; }
# the two walks in a run of their own, whose records each walk passes its lines in, ended with the subshell
if chain_wanted query_interface_check; then
(
    source "$TOP/src/cu/transpiler/lstar/protocol/qry_run.sh"
    qry_writer_built "$OUT"
    unset QRY
    run_started "$OUT/walk_runs"
    "$OUT/bus_enum_check" "$CLASSIFY" || exit 1
    "$OUT/query_interface_check" "$WALK" || exit 1
) || exit 1
fi
chain_wanted query_order_check && { "$OUT/query_order_check" || exit 1; }
chain_wanted stem_group_check && { "$OUT/stem_group_check" || exit 1; }
chain_wanted branch_side_check && { "$OUT/branch_side_check" || exit 1; }
# A platform with no shared page traces nothing and writes no trace, as the page checks above skip there. The read of
# the scenario then has no trace to read. The trace of an earlier run goes first, which leaves no old trace to read
if chain_wanted gnascor_trace; then
rm -f "$OUT/gnascor_trace.txt"
"$OUT/gnascor_trace" "$TOP/utils/maint/engine/gnascor_scenario.txt" "$OUT/gnascor_trace.txt" || exit 1
# the Python of the system, as build_stamp.sh finds it: python on Windows, python3 on a system that names it so
case "$(uname -s)" in
MINGW* | MSYS* | CYGWIN*) CHAIN_PYTHON=python ;;
*) CHAIN_PYTHON=python3 ;;
esac
"$CHAIN_PYTHON" "$TOP/utils/maint/engine/gnascor_read.py" --check || exit 1
if [ -f "$OUT/gnascor_trace.txt" ]; then
    "$CHAIN_PYTHON" "$TOP/utils/maint/engine/gnascor_read.py" --scenario "$TOP/utils/maint/engine/gnascor_scenario.txt" "$OUT/gnascor_trace.txt"
fi
fi
