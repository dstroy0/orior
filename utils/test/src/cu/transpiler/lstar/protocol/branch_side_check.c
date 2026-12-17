// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// branch_side_check.c: whether the side a branch is queried from leaves a mark on its reading, put to the host
//
//     branch_side_check
//
// gnascor names a steady lead and a steady rite apart, core and surv. lead and rite are the sign of the signed
// difference between two branches at a link, and the two names are one state seen from either side unless the side
// itself leaves a mark. This queries the part on whether it does. Two branches doing the same work, seven links each,
// are put through the known order one after the other, the one queried first changing from trial to trial, and every
// link's solved cost read against the other branch's. If querying first leaves no mark, the first branch reads dearer
// in as many trials as the second does.
//
// Every branch is solved in exact integers, one pass a trial, and two branches compare at a link by cross-multiplying
// their exact costs. Nothing is summed and nothing is rounded. A trial reads first-dearer where the branch queried
// first is dearer at more of its seven links than not, and counts once: a slow pass lands on every link of the branch
// it falls in, and counting links apart would count one slow pass seven times. The sides are read apart where the
// trials lean past twice their own spread: (2·first - trials)² > 4·trials.
//
// One claim is asserted. Two branches that do not do the same work, the second reading 512 more times at every link,
// read the first as cheaper at every link, whichever side it is queried from: the sign follows the cost and not the
// side. Its trials are a descent: a link is while its count leans past twice its spread neither way, and the
// trials end the first trial nothing is, or at CHECK_TRIALS_MAX. Whether the side leaves a mark is printed and
// not asserted, since that is the part's to determine. Its trials are not cut short where the count first leans: two
// branches doing the same work give a count that leans by chance at some trial more often than the spread predicts. It
// is read on the whole record, at CHECK_TRIALS_MAX. The run size is steered by the part, as query_descent.h states.
#include "../../../../../../../includes/platform/platform.h"
#include "query_descent.h"

#define CHECK_LINKS QUERY_DESCENT_LINKS
// the max trials either reading puts: the bound it is checked against, fixed before it starts
#define CHECK_TRIALS_MAX 64u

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

#if defined(_WIN32)
// a word for every link of both branches, a cache line apart
static volatile unsigned int s_owned[2u * CHECK_LINKS * 16u];

// one branch's reading of one pass: its exact link costs, numerator[link] / denominator
typedef struct
{
    OriorExactInteger numerator[CHECK_LINKS];
    OriorExactInteger denominator;
} CheckReading;

// a branch: seven links reading a still word, link k `extra` + 64·k more times past its first read
static void check_branch(Query *link, unsigned int side, unsigned long long extra)
{
    for (unsigned int number = 0u; number < CHECK_LINKS; number += 1u)
    {
        Query query = {0};
        // a pointer widened to the 64-bit integer a query carries, which host_entry.h narrows back to the same pointer
        query.address = (unsigned long long)&s_owned[((side * CHECK_LINKS) + number) * 16u];
        query.qualifier = QUERY_ADVANCES;
        query.turns = extra + (64ULL * number);
        link[number] = query;
    }
}

// the reads the clock is found inside, and the max one wait for its turn takes
#define CHECK_CLOCK_TURNS (1ULL << 26)

// `link` put through the known order on `clock`, one pass of `repeat` puts, solved exactly
static void check_solve(const Query *link, unsigned long long clock, unsigned long long repeat, CheckReading *reading)
{
    static QueryCost s_cost[CHECK_LINKS];
    QueryOrder order = {0};
    order.link = link;
    order.links = CHECK_LINKS;
    order.clock = clock;
    order.turns = CHECK_CLOCK_TURNS;
    order.repeat = repeat;
    order.passes = 1u;
    query_order_put(&order, s_cost);
    query_order_solve(CHECK_LINKS, s_cost, reading->numerator, &reading->denominator);
}

// the sign of one's cost less two's at `link`: one's numerator times two's denominator against the reverse
static int check_against(const CheckReading *one, const CheckReading *two, unsigned int link)
{
    OriorExactInteger left;
    OriorExactInteger right;
    orior_exact_multiply(&one->numerator[link], &two->denominator, &left);
    orior_exact_multiply(&two->numerator[link], &one->denominator, &right);
    return orior_exact_compare(&left, &right);
}
#endif

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
#if defined(_WIN32)
    const unsigned long long page = 0x7ffe0000ULL;
    unsigned long long clock = 0ULL;
    for (unsigned long long word = 0ULL; (word < 16ULL) && (clock == 0ULL); word += 1ULL)
    {
        Query counts = {0};
        counts.address = page + (word * 4ULL);
        counts.qualifier = QUERY_ADVANCES;
        counts.turns = CHECK_CLOCK_TURNS;
        clock = (query_put(&counts) == 1u) ? counts.address : 0ULL;
    }
    check_that(clock != 0ULL, "a word of the shared page advances, and it is the clock");

    static Query s_left[CHECK_LINKS];
    static Query s_right[CHECK_LINKS];
    static CheckReading s_first;
    static CheckReading s_second;
    check_branch(s_left, 0u, 0ULL);
    QueryOrder sized = {0};
    sized.link = s_left;
    sized.links = CHECK_LINKS;
    sized.clock = clock;
    sized.turns = CHECK_CLOCK_TURNS;
    QueryDescent descent;
    unsigned int solved = 0u;
    const unsigned long long repeat = query_descent_size(&sized, &descent, &solved);

    // the asserted claim: the sign follows the cost from either side, a bit for every trial at every link, 1 where the
    // cheaper branch reads cheaper
    check_branch(s_right, 1u, 512ULL);
    unsigned int cheaper[CHECK_LINKS] = {0u};
    unsigned int trials = 0u;
    unsigned int located = CHECK_LINKS;
    while ((located > 0u) && (trials < CHECK_TRIALS_MAX))
    {
        const unsigned int cheap_first = ((trials % 2u) == 0u) ? 1u : 0u;
        check_solve((cheap_first != 0u) ? s_left : s_right, clock, repeat, &s_first);
        check_solve((cheap_first != 0u) ? s_right : s_left, clock, repeat, &s_second);
        trials += 1u;
        located = 0u;
        for (unsigned int number = 0u; number < CHECK_LINKS; number += 1u)
        {
            const int first_less = check_against(&s_first, &s_second, number) < 0;
            cheaper[number] += ((first_less != 0) == (cheap_first != 0u)) ? 1u : 0u;
            const int decided = (query_descent_leans(cheaper[number], trials) != 0) ||
                                (query_descent_leans(trials - cheaper[number], trials) != 0);
            located += (decided != 0) ? 0u : 1u;
        }
    }
    unsigned int followed = 0u;
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  branches 512 reads apart at every link, the cheaper read cheaper, link by link:");
        platform_line_out_ended();
    }
    for (unsigned int number = 0u; number < CHECK_LINKS; number += 1u)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, " ");
            mmgr_line_decimal(output_line, cheaper[number], 1u);
            platform_line_out_ended();
        }
        followed += (query_descent_leans(cheaper[number], trials) != 0) ? 1u : 0u;
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, " of ");
        mmgr_line_decimal(output_line, trials, 1u);
        mmgr_line_put(output_line, " trials, from both sides alike");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    check_that(followed == CHECK_LINKS, "the cheaper branch reads cheaper at every link past twice the spread");

    // the experiment: two branches doing the same work, read on its whole record
    check_branch(s_right, 1u, 0ULL);
    unsigned int first_dearer = 0u;
    unsigned int link_first_dearer[CHECK_LINKS] = {0u};
    for (unsigned int trial = 0u; trial < CHECK_TRIALS_MAX; trial += 1u)
    {
        const unsigned int left_first = ((trial % 2u) == 0u) ? 1u : 0u;
        check_solve((left_first != 0u) ? s_left : s_right, clock, repeat, &s_first);
        check_solve((left_first != 0u) ? s_right : s_left, clock, repeat, &s_second);
        unsigned int dearer = 0u;
        for (unsigned int number = 0u; number < CHECK_LINKS; number += 1u)
        {
            const unsigned int link_dearer = (check_against(&s_first, &s_second, number) > 0) ? 1u : 0u;
            dearer += link_dearer;
            link_first_dearer[number] += link_dearer;
        }
        // seven links never split evenly
        first_dearer += ((2u * dearer) > CHECK_LINKS) ? 1u : 0u;
    }
    const int marked = (query_descent_leans(first_dearer, CHECK_TRIALS_MAX) != 0) ||
                       (query_descent_leans(CHECK_TRIALS_MAX - first_dearer, CHECK_TRIALS_MAX) != 0);
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  branches doing the same work, ");
        mmgr_line_decimal(output_line, CHECK_TRIALS_MAX, 1u);
        mmgr_line_put(output_line, " trials, the side queried first changing every trial:");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "    the branch queried first reads dearer in ");
        mmgr_line_decimal(output_line, first_dearer, 1u);
        mmgr_line_put(output_line, ", the other in ");
        mmgr_line_decimal(output_line, CHECK_TRIALS_MAX - first_dearer, 1u);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "    the branch queried first reads dearer, link by link:");
        platform_line_out_ended();
    }
    for (unsigned int number = 0u; number < CHECK_LINKS; number += 1u)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, " ");
        mmgr_line_decimal(output_line, link_first_dearer[number], 1u);
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, " of ");
        mmgr_line_decimal(output_line, CHECK_TRIALS_MAX, 1u);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    const char *const verdict = (marked != 0) ? "leaves a mark" : "leaves no mark";
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "    the side queried from ");
        mmgr_line_put(output_line, verdict);
        mmgr_line_put(output_line, " past twice the spread");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
#else
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  no shared page named to this test on this platform: the branches are not put");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
#endif

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  branch side: ");
        mmgr_line_decimal(output_line, s_checks, 1u);
        mmgr_line_put(output_line, " checks, ");
        mmgr_line_decimal(output_line, s_failed, 1u);
        mmgr_line_put(output_line, " failed");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return (s_failed == 0u) ? 0 : 1;
}
