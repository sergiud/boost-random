/* test_well521b.cpp
 *
 * Copyright Sergiu Deitsch 2025-2026
 *
 * Distributed under the Boost Software License, Version 1.0. (See
 * accompanying file LICENSE_1_0.txt or copy at
 * http://www.boost.org/LICENSE_1_0.txt)
 */

#include <boost/random/well.hpp>

#define BOOST_RANDOM_URNG boost::random::well521b

#define BOOST_RANDOM_SEED_WORDS 17

#define BOOST_RANDOM_VALIDATION_VALUE 1021564550U
#define BOOST_RANDOM_SEED_SEQ_VALIDATION_VALUE 328309891U

#define BOOST_RANDOM_DISCARD_MAX

#include "test_generator.ipp"
