/* test_well_invalid_word_size.cpp
 *
 * Copyright Sergiu Deitsch 2025-2026
 *
 * Distributed under the Boost Software License, Version 1.0. (See
 * accompanying file LICENSE_1_0.txt or copy at
 * http://www.boost.org/LICENSE_1_0.txt)
 */

#include <boost/random/well.hpp>

typedef boost::random::well_engine<
    unsigned int, 1, 2, 0, 1, 1, 1,
    boost::random::well::matrices::M0,
    boost::random::well::matrices::M0,
    boost::random::well::matrices::M0,
    boost::random::well::matrices::M0,
    boost::random::well::matrices::M0,
    boost::random::well::matrices::M0,
    boost::random::well::matrices::M0,
    boost::random::well::matrices::M0,
    boost::random::well::tempering::none> invalid_well;

invalid_well generator;
