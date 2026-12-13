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
#include <utility>

#define BOOST_TEST_MAIN
#include <boost/test/unit_test.hpp>

typedef boost::random::well_engine<
    boost::uint64_t, 64, 2, 0, 1, 1, 1,
    boost::random::well::matrix::M0,
    boost::random::well::matrix::M0,
    boost::random::well::matrix::M0,
    boost::random::well::matrix::M0,
    boost::random::well::matrix::M1,
    boost::random::well::matrix::M0,
    boost::random::well::matrix::M0,
    boost::random::well::matrix::M0,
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

namespace matrix = boost::random::well::matrix;
namespace tempering = boost::random::well::tempering;

BOOST_CONSTEXPR_OR_CONST boost::uint32_t well512a_a1 = 0xda442d24U;

// The recurrences of WELL512a, WELL19937c and the maximally equidistributed
// WELL800a with 32-bit words held in 64-bit integers.
typedef boost::random::well_engine<
    boost::uint64_t, 32, 16, 0, 13, 9, 5,
    matrix::M3<-16>, matrix::M3<-15>, matrix::M3<11>, matrix::M0,
    matrix::M3<-2>, matrix::M3<-18>, matrix::M2<-28>,
    matrix::M5<-5, well512a_a1>, tempering::none> wide_well512a;

typedef boost::random::well_engine<
    boost::uint64_t, 32, 624, 31, 70, 179, 449,
    matrix::M3<-25>, matrix::M3<27>, matrix::M2<9>, matrix::M3<1>,
    matrix::M1, matrix::M3<-9>, matrix::M3<-21>, matrix::M3<21>,
    tempering::matsumoto_kurita<0xe46e1700U, 0x9b868000U> > wide_well19937c;

typedef boost::random::well_engine<
    boost::uint64_t, 32, 25, 0, 14, 18, 17,
    matrix::M1, matrix::M3<-15>, matrix::M3<10>, matrix::M3<-11>,
    matrix::M3<16>, matrix::M2<20>, matrix::M1, matrix::M3<-28>,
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
