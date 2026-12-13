/* test_well_tempering_mask_too_wide.cpp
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

// The mask of the tempering has bits beyond the 16 bits of a word.
typedef boost::random::well_engine<
    boost::uint32_t, 16, 2, 0, 1, 1, 1,
    matrices::M0, matrices::M0, matrices::M0, matrices::M0,
    matrices::M1, matrices::M0, matrices::M0, matrices::M0,
    boost::random::well::tempering::harase<0x10000U> > mismatched_well;

mismatched_well generator;
