/* test_well_matrix_word_size_mismatch.cpp
 *
 * Copyright Sergiu Deitsch 2026
 *
 * Distributed under the Boost Software License, Version 1.0. (See
 * accompanying file LICENSE_1_0.txt or copy at
 * http://www.boost.org/LICENSE_1_0.txt)
 */

#include <boost/cstdint.hpp>
#include <boost/random/well.hpp>

namespace matrices = boost::random::well::matrices;

// The matrix M6 is instantiated for 32-bit words in an engine of 16-bit words.
typedef boost::random::well_engine<
    boost::uint32_t, 16, 2, 0, 1, 1, 1,
    matrices::M0, matrices::M0, matrices::M0, matrices::M0,
    matrices::M1, matrices::M0, matrices::M6<32, 15, 15, 15, 1>, matrices::M0,
    boost::random::well::tempering::none> mismatched_well;

mismatched_well generator;
