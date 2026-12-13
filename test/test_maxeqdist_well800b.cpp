/* test_maxeqdist_well800b.cpp
 *
 * Copyright Sergiu Deitsch 2025-2026
 *
 * Distributed under the Boost Software License, Version 1.0. (See
 * accompanying file LICENSE_1_0.txt or copy at
 * http://www.boost.org/LICENSE_1_0.txt)
 */

#include <boost/random/well.hpp>

#define BOOST_RANDOM_URNG boost::random::maxeqdist_well800b

#define BOOST_RANDOM_SEED_WORDS 25

#define BOOST_RANDOM_VALIDATION_VALUE 4049553317U
#define BOOST_RANDOM_SEED_SEQ_VALIDATION_VALUE 463995291U

#define BOOST_RANDOM_DISCARD_MAX

#include "test_generator.ipp"
