/* test_well_custom.cpp
 *
 * Copyright Sergiu Deitsch 2025
 *
 * Distributed under the Boost Software License, Version 1.0. (See
 * accompanying file LICENSE_1_0.txt or copy at
 * http://www.boost.org/LICENSE_1_0.txt)
 */

#include <boost/cstdint.hpp>
#include <boost/random/well.hpp>

#define BOOST_TEST_MAIN
#include <boost/test/unit_test.hpp>

typedef boost::random::well_engine<
    boost::uint64_t, 64, 2, 0, 1, 1, 1,
    boost::random::detail::M0,
    boost::random::detail::M0,
    boost::random::detail::M0,
    boost::random::detail::M0,
    boost::random::detail::M1,
    boost::random::detail::M0,
    boost::random::detail::M0,
    boost::random::detail::M0,
    boost::random::detail::no_tempering> well64;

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
