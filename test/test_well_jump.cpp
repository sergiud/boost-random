/* test_well_jump.cpp
 *
 * Copyright Sergiu Deitsch 2026
 *
 * Distributed under the Boost Software License, Version 1.0. (See
 * accompanying file LICENSE_1_0.txt or copy at
 * http://www.boost.org/LICENSE_1_0.txt)
 */

// Every discard of at least one step jumps ahead, so that short jumps can be
// compared with stepping.
#define BOOST_RANDOM_WELL_DISCARD_THRESHOLD 0

#include <boost/cstdint.hpp>
#include <boost/mpl/list.hpp>
#include <boost/random/well.hpp>

#include <cstddef>
#include <limits>
#include <vector>

#define BOOST_TEST_MAIN
#include <boost/test/unit_test.hpp>

namespace {

typedef std::vector<boost::uintmax_t> distances_type;

//! Steps taken before a jump so that the state does not start at word 0.
BOOST_CONSTEXPR_OR_CONST std::size_t unaligned_offset = 3;
//! A jump far beyond twice the degree of every characteristic polynomial.
BOOST_CONSTEXPR_OR_CONST boost::uintmax_t distant_jump = 100003;

typedef boost::mpl::list<
    boost::random::well512a,
    boost::random::well521a,
    boost::random::well521b,
    boost::random::well607a,
    boost::random::well607b,
    boost::random::well800a,
    boost::random::well800b,
    boost::random::well1024a,
    boost::random::well1024b,
    boost::random::well19937a,
    boost::random::well19937b,
    boost::random::well19937c,
    boost::random::well21701a,
    boost::random::well23209a,
    boost::random::well23209b,
    boost::random::well44497a,
    boost::random::well44497b
> well_engines;

typedef boost::mpl::list<
    boost::random::maxeqdist_well800a,
    boost::random::maxeqdist_well800b,
    boost::random::maxeqdist_well19937a,
    boost::random::maxeqdist_well19937b,
    boost::random::maxeqdist_well21701a,
    boost::random::maxeqdist_well23209a,
    boost::random::maxeqdist_well23209b,
    boost::random::maxeqdist_well44497a
> maxeqdist_engines;

/**
 * Returns the distances around the state size @a r and around the degree
 * @a k of the characteristic polynomial, where the reduction modulo that
 * polynomial and the alignment of the state words change.
 */
template<class Engine>
distances_type distances()
{
    const boost::uintmax_t r = Engine::state_size;
    const boost::uintmax_t k = r * Engine::word_size - Engine::mask_bits;
    const boost::uintmax_t values[] = {
        0, 1, 2, r - 1, r, r + 1, k - 1, k, k + 1, 2 * k + 1, distant_jump
    };

    return distances_type(values, values + sizeof(values) / sizeof(values[0]));
}

template<class Engine>
Engine stepped(Engine engine, boost::uintmax_t steps)
{
    for (boost::uintmax_t i = 0; i != steps; ++i) {
        engine();
    }

    return engine;
}

template<class Engine>
void check_jumps_match_steps(const Engine& start)
{
    const distances_type values = distances<Engine>();

    for (std::size_t i = 0; i != values.size(); ++i) {
        Engine jumped = start;
        jumped.discard(values[i]);

        BOOST_TEST_CONTEXT("distance " << values[i])
        {
            // The parentheses keep Boost.Test from printing both states.
            BOOST_TEST((jumped == stepped(start, values[i])));
        }
    }
}

/**
 * Checks jumps from a seeded state, from a state that does not start at word
 * 0, and from a state whose bits that the recurrence discards are all set.
 */
template<class Engine>
void check_jumps_from_several_states()
{
    const Engine seeded;
    check_jumps_match_steps(seeded);
    check_jumps_match_steps(
        stepped(seeded, Engine::state_size / 2 + unaligned_offset));

    const std::vector<typename Engine::result_type> ones(
        Engine::state_size, (Engine::max)());
    typename std::vector<typename Engine::result_type>::const_iterator first =
        ones.begin();
    check_jumps_match_steps(Engine(first, ones.end()));
}

/**
 * The lowest bits of the outputs of an engine built from left shifts and
 * identities depend on the lowest bits of the state only, so they follow a
 * recurrence much shorter than that of the state.
 */
typedef boost::random::well_engine<boost::uint32_t, 32, 4, 0, 1, 2, 3,
    boost::random::well::matrices::M3<-1>,
    boost::random::well::matrices::M1,
    boost::random::well::matrices::M3<-2>,
    boost::random::well::matrices::M1,
    boost::random::well::matrices::M1,
    boost::random::well::matrices::M3<-3>,
    boost::random::well::matrices::M1,
    boost::random::well::matrices::M1,
    boost::random::well::tempering::none> short_recurrence_engine;

/**
 * Checks for every bit @f$j \ge 1@f$ of the distance that two jumps by
 * @f$2^{j-1} + 1@f$ steps equal a jump by @f$2^j + 1@f$ steps followed by
 * one step. A jump by @f$2^j + 1@f$ steps applies only the cached power of
 * bit @f$j@f$, so each comparison checks that power against the one below
 * it, which reaches every bit of the distance from the powers that the
 * comparison with stepping covers.
 */
template<class Engine>
void check_jump_doubles(const Engine& start)
{
    const std::size_t bits = std::numeric_limits<boost::uintmax_t>::digits;

    for (std::size_t j = 1; j != bits; ++j) {
        const boost::uintmax_t half = (boost::uintmax_t(1) << (j - 1)) + 1;
        Engine twice = start;
        twice.discard(half);
        twice.discard(half);
        Engine once = start;
        once.discard((boost::uintmax_t(1) << j) + 1);
        once();

        BOOST_TEST_CONTEXT("bit " << j)
        {
            BOOST_TEST((twice == once));
        }
    }
}

} // namespace

BOOST_AUTO_TEST_CASE_TEMPLATE(test_jump_matches_steps, Engine, well_engines)
{
    check_jumps_from_several_states<Engine>();
}

BOOST_AUTO_TEST_CASE_TEMPLATE(test_jump_matches_steps_with_tempering, Engine,
    maxeqdist_engines)
{
    check_jumps_from_several_states<Engine>();
}

BOOST_AUTO_TEST_CASE(test_discard_steps_where_outputs_follow_shorter_recurrence)
{
    check_jumps_from_several_states<short_recurrence_engine>();
}

BOOST_AUTO_TEST_CASE_TEMPLATE(test_jump_by_each_bit_matches_shorter_jumps,
    Engine, well_engines)
{
    check_jump_doubles(Engine());
}

BOOST_AUTO_TEST_CASE_TEMPLATE(
    test_jump_by_each_bit_matches_shorter_jumps_with_tempering, Engine,
    maxeqdist_engines)
{
    check_jump_doubles(Engine());
}
