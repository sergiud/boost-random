/* test_well_custom.cpp
 *
 * Copyright Sergiu Deitsch 2025-2026
 *
 * Distributed under the Boost Software License, Version 1.0. (See
 * accompanying file LICENSE_1_0.txt or copy at
 * http://www.boost.org/LICENSE_1_0.txt)
 */

#include <boost/cstdint.hpp>
#include <boost/mpl/list.hpp>
#include <boost/random/well.hpp>

#include <cstddef>
#include <sstream>
#include <utility>

#define BOOST_TEST_MAIN
#include <boost/test/unit_test.hpp>

typedef boost::random::well_engine<
    boost::uint64_t, 64, 2, 0, 1, 1, 1,
    boost::random::well::matrices::M0,
    boost::random::well::matrices::M0,
    boost::random::well::matrices::M0,
    boost::random::well::matrices::M0,
    boost::random::well::matrices::M1,
    boost::random::well::matrices::M0,
    boost::random::well::matrices::M0,
    boost::random::well::matrices::M0,
    boost::random::well::tempering::none> well64;

BOOST_AUTO_TEST_CASE(test_64_bit_range)
{
    BOOST_CHECK_EQUAL((well64::min)(), UINT64_C(0));
    BOOST_CHECK_EQUAL((well64::max)(), UINT64_C(0xffffffffffffffff));
}

BOOST_AUTO_TEST_CASE(test_64_bit_generation)
{
    well64 engine(UINT64_C(0xffffffffffffffff));

    BOOST_CHECK_EQUAL(engine(), UINT64_C(0xfffffffe4fe1da6d));
}

namespace {

namespace matrices = boost::random::well::matrices;
namespace tempering = boost::random::well::tempering;

BOOST_CONSTEXPR_OR_CONST boost::uint32_t well512a_a1 = 0xda442d24U;

// The recurrences of WELL512a, WELL19937c and the maximally equidistributed
// WELL800a with 32-bit words held in 64-bit integers.
typedef boost::random::well_engine<
    boost::uint64_t, 32, 16, 0, 13, 9, 5,
    matrices::M3<-16>, matrices::M3<-15>, matrices::M3<11>, matrices::M0,
    matrices::M3<-2>, matrices::M3<-18>, matrices::M2<-28>,
    matrices::M5<-5, well512a_a1>, tempering::none> wide_well512a;

typedef boost::random::well_engine<
    boost::uint64_t, 32, 624, 31, 70, 179, 449,
    matrices::M3<-25>, matrices::M3<27>, matrices::M2<9>, matrices::M3<1>,
    matrices::M1, matrices::M3<-9>, matrices::M3<-21>, matrices::M3<21>,
    tempering::matsumoto_kurita<0xe46e1700U, 0x9b868000U> > wide_well19937c;

typedef boost::random::well_engine<
    boost::uint64_t, 32, 25, 0, 14, 18, 17,
    matrices::M1, matrices::M3<-15>, matrices::M3<10>, matrices::M3<-11>,
    matrices::M3<16>, matrices::M2<20>, matrices::M1, matrices::M3<-28>,
    tempering::harase<0x4880U> > wide_maxeqdist_well800a;

typedef boost::mpl::list<
    std::pair<wide_well512a, boost::random::well512a>,
    std::pair<wide_well19937c, boost::random::well19937c>,
    std::pair<wide_maxeqdist_well800a, boost::random::maxeqdist_well800a>
> wide_engines;

} // namespace

BOOST_AUTO_TEST_CASE_TEMPLATE(test_narrow_word_in_wide_type, Pair, wide_engines)
{
    typedef typename Pair::first_type wide_engine;
    typedef typename Pair::second_type narrow_engine;

    BOOST_CHECK_EQUAL((wide_engine::max)(), UINT64_C(0xffffffff));

    wide_engine wide;
    narrow_engine narrow;
    const std::size_t count = 3 * narrow_engine::state_size;

    for (std::size_t i = 0; i != count; ++i) {
        const boost::uint64_t actual = wide();
        const boost::uint64_t expected = narrow();

        BOOST_TEST_INFO("output " << i);
        BOOST_TEST(actual == expected);
        BOOST_TEST(actual <= (wide_engine::max)());
    }
}

BOOST_AUTO_TEST_CASE(test_wide_type_stream_rejects_word_beyond_word_size)
{
    wide_well512a engine;
    engine.discard(wide_well512a::state_size + 3);
    const wide_well512a copy = engine;
    std::ostringstream text;
    for (std::size_t i = 0; i + 1 != wide_well512a::state_size; ++i) {
        text << 1U << ' ';
    }
    // The trailing space keeps the end of the input from failing the read.
    text << UINT64_C(0x100000000) << ' ';
    std::istringstream stream(text.str());

    stream >> engine;

    BOOST_TEST(stream.fail());
    BOOST_TEST(engine == copy);
}
