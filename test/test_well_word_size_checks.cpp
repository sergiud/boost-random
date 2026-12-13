/* test_well_word_size_checks.cpp
 *
 * Copyright Sergiu Deitsch 2026
 *
 * Distributed under the Boost Software License, Version 1.0. (See
 * accompanying file LICENSE_1_0.txt or copy at
 * http://www.boost.org/LICENSE_1_0.txt)
 */

#include <boost/cstdint.hpp>
#include <boost/random/well.hpp>
#include <boost/static_assert.hpp>
#include <boost/type_traits/conditional.hpp>

#include <cstddef>
#include <limits>

namespace matrices = boost::random::well::matrices;
namespace tempering = boost::random::well::tempering;

namespace {

BOOST_CONSTEXPR_OR_CONST std::size_t word = 16;
BOOST_CONSTEXPR_OR_CONST int widest_shift = 15;
BOOST_CONSTEXPR_OR_CONST int word_shift = 16;
BOOST_CONSTEXPR_OR_CONST boost::uint_least32_t widest_value = 0xffffU;
BOOST_CONSTEXPR_OR_CONST boost::uint_least32_t wider_value = 0x10000U;
BOOST_CONSTEXPR_OR_CONST std::size_t widest_word =
    std::numeric_limits<boost::uintmax_t>::digits;

template<class T>
struct valid
{
    BOOST_STATIC_CONSTANT(bool, value = T::template valid_for<word>::value);
};

template
<
    std::size_t W,
    boost::uint_least32_t Q,
    boost::uint_least32_t S,
    boost::uint_least32_t T,
    boost::uint_least32_t A
>
struct valid_m6 : valid<matrices::M6<W, Q, S, T, A> >
{
};

// A matrix that rejects every word size, to show that the engine checks each
// of its eight matrices.
struct invalid_matrix
{
    template<std::size_t W>
    struct valid_for
    {
        BOOST_STATIC_CONSTANT(bool, value = false);
    };
};

template<int Slot, int Index>
struct pick
{
    typedef typename boost::conditional<Slot == Index, invalid_matrix,
        matrices::M1>::type type;
};

template<int Slot>
struct all_matrices_valid
{
    BOOST_STATIC_CONSTANT(bool, value = (boost::random::detail::
        well_matrices_valid_for<word,
            typename pick<Slot, 0>::type, typename pick<Slot, 1>::type,
            typename pick<Slot, 2>::type, typename pick<Slot, 3>::type,
            typename pick<Slot, 4>::type, typename pick<Slot, 5>::type,
            typename pick<Slot, 6>::type,
            typename pick<Slot, 7>::type>::value));
};

} // namespace

BOOST_STATIC_ASSERT(valid<matrices::M0>::value);
BOOST_STATIC_ASSERT(valid<matrices::M1>::value);

BOOST_STATIC_ASSERT(valid<matrices::M2<widest_shift> >::value);
BOOST_STATIC_ASSERT(valid<matrices::M2<-widest_shift> >::value);
BOOST_STATIC_ASSERT(!valid<matrices::M2<word_shift> >::value);
BOOST_STATIC_ASSERT(!valid<matrices::M2<-word_shift> >::value);

BOOST_STATIC_ASSERT(valid<matrices::M3<widest_shift> >::value);
BOOST_STATIC_ASSERT(valid<matrices::M3<-widest_shift> >::value);
BOOST_STATIC_ASSERT(!valid<matrices::M3<word_shift> >::value);
BOOST_STATIC_ASSERT(!valid<matrices::M3<-word_shift> >::value);

BOOST_STATIC_ASSERT(valid<matrices::M4<widest_value> >::value);
BOOST_STATIC_ASSERT(!valid<matrices::M4<wider_value> >::value);

BOOST_STATIC_ASSERT((valid<matrices::M5<-widest_shift, widest_value> >::value));
BOOST_STATIC_ASSERT((!valid<matrices::M5<word_shift, widest_value> >::value));
BOOST_STATIC_ASSERT((!valid<matrices::M5<-word_shift, widest_value> >::value));
BOOST_STATIC_ASSERT((!valid<matrices::M5<-widest_shift, wider_value> >::value));

BOOST_STATIC_ASSERT((valid_m6<word, 15, 15, 15, widest_value>::value));
BOOST_STATIC_ASSERT((valid_m6<word, 1, 0, 0, widest_value>::value));
BOOST_STATIC_ASSERT((!valid_m6<32, 15, 15, 15, widest_value>::value));
BOOST_STATIC_ASSERT((!valid_m6<word, 0, 15, 15, widest_value>::value));
BOOST_STATIC_ASSERT((!valid_m6<word, 16, 15, 15, widest_value>::value));
BOOST_STATIC_ASSERT((!valid_m6<word, 15, 16, 15, widest_value>::value));
BOOST_STATIC_ASSERT((!valid_m6<word, 15, 15, 16, widest_value>::value));
BOOST_STATIC_ASSERT((!valid_m6<word, 15, 15, 15, wider_value>::value));

BOOST_STATIC_ASSERT((valid<tempering::matsumoto_kurita<widest_value,
    widest_value> >::value));
BOOST_STATIC_ASSERT((!valid<tempering::matsumoto_kurita<wider_value,
    widest_value> >::value));
BOOST_STATIC_ASSERT((!valid<tempering::matsumoto_kurita<widest_value,
    wider_value> >::value));

BOOST_STATIC_ASSERT(valid<tempering::harase<widest_value> >::value);
BOOST_STATIC_ASSERT(!valid<tempering::harase<wider_value> >::value);

BOOST_STATIC_ASSERT(valid<tempering::none>::value);

// A constant always fits into a word as wide as the widest integer type or
// wider, such as one held by an unsigned __int128.
BOOST_STATIC_ASSERT((matrices::M4<wider_value>::valid_for<widest_word>::value));
BOOST_STATIC_ASSERT((matrices::M4<wider_value>::valid_for<widest_word + 1>::
    value));

// The engine checks every one of its eight matrices.
BOOST_STATIC_ASSERT(all_matrices_valid<-1>::value);
BOOST_STATIC_ASSERT(!all_matrices_valid<0>::value);
BOOST_STATIC_ASSERT(!all_matrices_valid<1>::value);
BOOST_STATIC_ASSERT(!all_matrices_valid<2>::value);
BOOST_STATIC_ASSERT(!all_matrices_valid<3>::value);
BOOST_STATIC_ASSERT(!all_matrices_valid<4>::value);
BOOST_STATIC_ASSERT(!all_matrices_valid<5>::value);
BOOST_STATIC_ASSERT(!all_matrices_valid<6>::value);
BOOST_STATIC_ASSERT(!all_matrices_valid<7>::value);

int main()
{
    return 0;
}
