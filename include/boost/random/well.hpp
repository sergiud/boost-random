// boost random/well.hpp header file
//
// Copyright (c) Sergiu Deitsch 2025-2026
//
// Distributed under the Boost Software License, Version 1.0. (See accompanying
// file LICENSE_1_0.txt or copy at http://www.boost.org/LICENSE_1_0.txt)

/**
 * @brief Implementation of the Well Equidistributed Long-period Linear (WELL)
 * pseudo-random number generator.
 */

#ifndef BOOST_RANDOM_WELL_HPP
#define BOOST_RANDOM_WELL_HPP

#include <algorithm>
#include <cstddef>
#include <ios>
#include <iomanip>
#include <istream>
#include <limits>
#include <ostream>
#include <vector>

#include <boost/assert.hpp>
#include <boost/config.hpp>
#include <boost/cstdint.hpp>
#include <boost/random/detail/config.hpp>
#include <boost/random/detail/generator_seed_seq.hpp>
#include <boost/random/detail/polynomial.hpp>
#include <boost/random/detail/seed.hpp>
#include <boost/random/detail/seed_impl.hpp>
#include <boost/static_assert.hpp>
#include <boost/type_traits/conditional.hpp>

namespace boost {
namespace random {

//! @cond hide_private

namespace detail {

template<class UIntType, uint_least32_t N>
struct bitshift_left
{
    static UIntType compute(UIntType a)
    {
        return a << N;
    }
};

template<class UIntType, uint_least32_t N>
struct bitshift_right
{
    static UIntType compute(UIntType a)
    {
        return a >> N;
    }
};

template<class UIntType, int_least32_t N>
struct bitshift
{
    static UIntType compute(UIntType a)
    {
        return boost::conditional<(N < 0),
            bitshift_left<UIntType, static_cast<uint_least32_t>(-N)>,
            bitshift_right<UIntType, static_cast<uint_least32_t>(N)>
        >::type::compute(a);
    }
};

/**
 * @brief Whether @a r is of the form @f$2^n@f$, which holds if
 * @f$r \mathbin{\&} (r - 1) = 0@f$.
 */
template<class UIntType, UIntType r>
struct is_power_of_two
{
    BOOST_STATIC_CONSTANT(bool, value = (r & (r - 1)) == 0);
};

template<class UIntType, UIntType r>
struct power_of_two_modulo
{
    BOOST_STATIC_ASSERT_MSG((is_power_of_two<UIntType, r>::value),
        "value is not power of two");

    static UIntType compute(UIntType value)
    {
        return value & (r - 1);
    }
};

template<class UIntType, UIntType r>
struct generic_modulo
{
    BOOST_STATIC_ASSERT_MSG(!std::numeric_limits<UIntType>::is_signed,
        "UIntType must be unsigned");

    /**
     * @brief Determines @a value modulo @a r.
     *
     * @pre value >= 0 and value < 2 * r
     * @post value >= 0 and value < r
     */
    static UIntType compute(UIntType value)
    {
        BOOST_ASSERT_MSG(value < 2 * r, "value out of range");

        if (value >= r) {
            value -= r;
        }

        return value;
    }
};

template<class UIntType, UIntType r>
struct selective_modulo
{
    static UIntType compute(UIntType value)
    {
        // Use the bitwise AND for power 2 modulo arithmetic, or subtraction
        // otherwise. Subtraction is about two times faster than direct modulo
        // computation.
        return boost::conditional<is_power_of_two<UIntType, r>::value,
            power_of_two_modulo<UIntType, r>,
            generic_modulo<UIntType, r>
        >::type::compute(value);
    }
};

/**
 * @brief Whether the value @a V fits into a word of @a W bits, where @a W is
 * at least one.
 *
 * The value is shifted in two steps, since a single shift by the width of
 * @c boost::uintmax_t is undefined. Words wider than that type hold every
 * value, which the specialization for @a Wide states without a shift.
 */
template
<
    std::size_t W,
    boost::uintmax_t V,
    bool Wide = (W > static_cast<std::size_t>(
        std::numeric_limits<boost::uintmax_t>::digits))
>
struct fits_in_word
{
    BOOST_STATIC_CONSTANT(bool, value = (V >> (W - 1) >> 1) == 0);
};

template<std::size_t W, boost::uintmax_t V>
struct fits_in_word<W, V, true>
{
    BOOST_STATIC_CONSTANT(bool, value = true);
};

/**
 * @brief Whether a shift by @a N bits, to the right for a positive @a N and
 * to the left for a negative one, stays within a word of @a W bits.
 */
template<std::size_t W, int N>
struct shift_in_word
{
    BOOST_STATIC_CONSTANT(bool, value = (N < 0 ?
        static_cast<boost::uintmax_t>(-static_cast<boost::intmax_t>(N)) :
        static_cast<boost::uintmax_t>(N)) < W);
};

} // namespace detail

//! @endcond

//! Building blocks of @ref well_engine.
namespace well {

/**
 * @brief The transformation matrices @f$M_0,\dotsc,M_6@f$ from Table I of
 * Panneton, L'Ecuyer and Matsumoto (2006), which @ref well_engine takes as
 * @a T0 to @a T7.
 */
namespace matrices {

//! The zero matrix @f$M_0@f$, which maps every word to zero.
struct M0
{
    //! Whether the matrix applies to words of @a W bits.
    template<std::size_t W>
    struct valid_for
    {
        BOOST_STATIC_CONSTANT(bool, value = true);
    };

    //! Returns the product of the matrix and the word @a x.
    template<class T>
    static T transform(T)
    {
        return T(0);
    }
};

//! The identity matrix @f$M_1@f$.
struct M1
{
    //! Whether the matrix applies to words of @a W bits.
    template<std::size_t W>
    struct valid_for
    {
        BOOST_STATIC_CONSTANT(bool, value = true);
    };

    //! Returns the product of the matrix and the word @a x.
    template<class T>
    static T transform(T x)
    {
        return x;
    }
};

/**
 * @brief The shift matrix @f$M_2(t)@f$.
 *
 * @tparam N Shift @f$t@f$: shifts right by @f$t@f$ for positive values
 * and left by @f$-t@f$ for negative ones.
 */
template<int N>
struct M2
{
    /**
     * @brief Whether the matrix applies to words of @a W bits, which holds
     * if the shift by @a N stays below @a W bits.
     */
    template<std::size_t W>
    struct valid_for
    {
        BOOST_STATIC_CONSTANT(bool, value =
            (detail::shift_in_word<W, N>::value));
    };

    //! Returns the product of the matrix and the word @a x.
    template<class T>
    static T transform(T x)
    {
        return detail::bitshift<T, N>::compute(x);
    }
};

/**
 * @brief The matrix @f$M_3(t)@f$, which maps @f$x@f$ to @f$x@f$ XOR
 * @f$M_2(t)\,x@f$.
 *
 * @tparam N Shift @f$t@f$ with the sign convention of @ref M2.
 */
template<int N>
struct M3
{
    /**
     * @brief Whether the matrix applies to words of @a W bits, which holds
     * if the shift by @a N stays below @a W bits.
     */
    template<std::size_t W>
    struct valid_for
    {
        BOOST_STATIC_CONSTANT(bool, value =
            (detail::shift_in_word<W, N>::value));
    };

    //! Returns the product of the matrix and the word @a x.
    template<class T>
    static T transform(T x)
    {
        return x ^ detail::bitshift<T, N>::compute(x);
    }
};

/**
 * @brief The matrix @f$M_4(a)@f$, which shifts right by one and adds
 * @f$a@f$ if the least significant bit of the word is set.
 *
 * @tparam a The vector @f$a@f$.
 */
template<uint_least32_t a>
struct M4
{
    /**
     * @brief Whether the matrix applies to words of @a W bits, which holds
     * if @a a fits into @a W bits.
     */
    template<std::size_t W>
    struct valid_for
    {
        BOOST_STATIC_CONSTANT(bool, value =
            (detail::fits_in_word<W, a>::value));
    };

    //! Returns the product of the matrix and the word @a x.
    template<class T>
    static T transform(T x)
    {
        T result = x >> 1;

        if ((x & 1) == 1) {
            result ^= a;
        }

        return result;
    }
};

/**
 * @brief The matrix @f$M_5(t, b)@f$, which maps @f$x@f$ to @f$x@f$ XOR
 * (@f$M_2(t)\,x@f$ AND @f$b@f$).
 *
 * @tparam N Shift @f$t@f$ with the sign convention of @ref M2.
 * @tparam b The bit mask @f$b@f$.
 */
template<int N, uint_least32_t b>
struct M5
{
    /**
     * @brief Whether the matrix applies to words of @a W bits, which holds
     * if the shift by @a N stays below @a W bits and @a b fits into them.
     */
    template<std::size_t W>
    struct valid_for
    {
        BOOST_STATIC_CONSTANT(bool, value =
            (detail::shift_in_word<W, N>::value &&
            detail::fits_in_word<W, b>::value));
    };

    //! Returns the product of the matrix and the word @a x.
    template<class T>
    static T transform(T x)
    {
        return x ^ (detail::bitshift<T, N>::compute(x) & b);
    }
};

/**
 * @brief The matrix @f$M_6(q, s, t, a)@f$, which rotates the word left by
 * @f$q@f$, clears bit @f$s@f$ and adds @f$a@f$ if bit @f$t@f$ of the input
 * is set.
 *
 * Bits are counted from the most significant one, which is bit zero.
 *
 * @tparam w Word size.
 * @tparam q Rotation.
 * @tparam s Index of the cleared bit.
 * @tparam t Index of the tested bit.
 * @tparam a The vector @f$a@f$.
 */
template
<
    std::size_t w,
    uint_least32_t q,
    uint_least32_t s,
    uint_least32_t t,
    uint_least32_t a
>
struct M6
{
    /**
     * @brief Whether the matrix applies to words of @a W bits, which holds
     * if @a W equals @a w, @f$0 < q < w@f$, @f$s < w@f$, @f$t < w@f$ and @a a
     * fits into @a w bits.
     */
    template<std::size_t W>
    struct valid_for
    {
        BOOST_STATIC_CONSTANT(bool, value =
            (W == w && q > 0 && q < w && s < w &&
            t < w && detail::fits_in_word<W, a>::value));
    };

    //! Returns the product of the matrix and the word @a x.
    template<class T>
    static T transform(T x)
    {
        // Set all bits to 1 except the (s+1)th bit. Ensure only w bits are used.
        BOOST_CONSTEXPR_OR_CONST T ds =
            (~static_cast<T>(0) >> (std::numeric_limits<T>::digits - w)) &
            ~(static_cast<T>(1) << (w - (s + 1)));

        T result = ((x << q) ^ (x >> (w - q))) & ds;

        if (((x >> (w - (t + 1))) & 1) == 1) {
            result ^= a;
        }

        return result;
    }
};

} // namespace matrices

//! Output transformations that @ref well_engine takes as @a Tempering.
namespace tempering {

/**
 * @brief The tempering of Matsumoto and Kurita, which WELL19937c and
 * WELL44497b apply to reach maximal equidistribution.
 *
 * @tparam b Bit mask of the first step, which shifts left by 7.
 * @tparam c Bit mask of the second step, which shifts left by 15.
 */
template<uint_least32_t b, uint_least32_t c>
struct matsumoto_kurita
{
    /**
     * @brief Whether the tempering applies to words of @a W bits, which holds
     * if both masks fit into @a W bits.
     */
    template<std::size_t W>
    struct valid_for
    {
        BOOST_STATIC_CONSTANT(bool, value =
            (detail::fits_in_word<W, b>::value &&
            detail::fits_in_word<W, c>::value));
    };

    /**
     * @brief Returns the tempered output @a x.
     *
     * The engine passes its state words and the index of
     * @f$v_{i+1,m_2}@f$ in them.
     */
    template<class UIntType, std::size_t r, std::size_t N>
    static UIntType apply(UIntType x, const UIntType (&)[N], std::size_t)
    {
        x ^= (x << 7) & b;
        x ^= (x << 15) & c;

        return x;
    }
};

/**
 * @brief The tempering of Harase, which adds the bits of @a mask of the
 * state word @f$v_{i+1,m_2+1}@f$ to the output.
 *
 * The method is introduced in "Harase, S. (2009). Maximally
 * equidistributed pseudorandom number generators via linear output
 * transformations. Mathematics and Computers in Simulation, 79(5),
 * 1512–1519. https://doi.org/10.1016/j.matcom.2008.06.006".
 *
 * @tparam mask Bit mask applied to the state word.
 */
template<uint_least32_t mask>
struct harase
{
    /**
     * @brief Whether the tempering applies to words of @a W bits, which holds
     * if @a mask fits into @a W bits.
     */
    template<std::size_t W>
    struct valid_for
    {
        BOOST_STATIC_CONSTANT(bool, value =
            (detail::fits_in_word<W, mask>::value));
    };

    /**
     * @brief Returns the tempered output @a x.
     *
     * The engine passes its state words and the index of
     * @f$v_{i+1,m_2}@f$ in them.
     */
    template<class UIntType, std::size_t r, std::size_t N>
    static UIntType apply(UIntType x, const UIntType (&s)[N], std::size_t m2)
    {
        const std::size_t index =
            detail::selective_modulo<std::size_t, r>::compute(m2 + 1);

        return x ^ (s[index] & mask);
    }
};

//! Returns the output of the recurrence unchanged.
struct none
{
    //! Whether the tempering applies to words of @a W bits.
    template<std::size_t W>
    struct valid_for
    {
        BOOST_STATIC_CONSTANT(bool, value = true);
    };

    /**
     * @brief Returns the tempered output @a x.
     *
     * The engine passes its state words and the index of
     * @f$v_{i+1,m_2}@f$ in them.
     */
    template<class UIntType, std::size_t r, std::size_t N>
    static UIntType apply(UIntType x, const UIntType (&)[N], std::size_t)
    {
        return x;
    }
};

} // namespace tempering

} // namespace well

//! @cond hide_private

namespace detail {

//! Whether all matrices @a T0 to @a T7 apply to words of @a w bits.
template
<
    std::size_t w,
    class T0,
    class T1,
    class T2,
    class T3,
    class T4,
    class T5,
    class T6,
    class T7
>
struct well_matrices_valid_for
{
    BOOST_STATIC_CONSTANT(bool, value =
        T0::template valid_for<w>::value &&
        T1::template valid_for<w>::value &&
        T2::template valid_for<w>::value &&
        T3::template valid_for<w>::value &&
        T4::template valid_for<w>::value &&
        T5::template valid_for<w>::value &&
        T6::template valid_for<w>::value &&
        T7::template valid_for<w>::value);
};

} // namespace detail

//! @endcond

/**
 * @brief Well Equidistributed Long-period Linear (WELL) pseudo-random number
 * generator.
 *
 * The implementation is based on "Panneton, F., L’Ecuyer, P., & Matsumoto, M.
 * (2006). Improved long-period generators based on linear recurrences modulo 2.
 * ACM Transactions on Mathematical Software, 32(1), 1–16.
 * https://doi.org/10.1145/1132973.1132974".
 *
 * The state consists of @a r words of @a w bits, whose @a p least
 * significant bits of the oldest word never enter the recurrence, so the
 * period is at most @f$2^{rw-p}-1@f$. In the notation of the paper, the
 * recurrence computes
 *
 * @f{align*}{
 * z_0 &= (v_{i,r-1} \wedge m_U) \vee (v_{i,r-2} \wedge m_L), \\
 * z_1 &= T_0 v_{i,0} \oplus T_1 v_{i,m_1}, \\
 * z_2 &= T_2 v_{i,m_2} \oplus T_3 v_{i,m_3}, \\
 * v_{i+1,1} &= z_3 = z_1 \oplus z_2, \\
 * v_{i+1,0} &= T_4 z_0 \oplus T_5 z_1 \oplus T_6 z_2 \oplus T_7 z_3,
 * @f}
 *
 * where @f$m_L@f$ selects the @a p least significant bits and @f$m_U@f$ the
 * others, and returns @f$v_{i+1,0}@f$ after @a Tempering.
 *
 * Each of @a T0 to @a T7 must apply to words of @a w bits, which the engine
 * checks at compile time.
 *
 * @tparam UIntType The unsigned integer type that holds a word. It may have
 * more than @a w bits.
 * @tparam w Word size.
 * @tparam r State size in words.
 * @tparam p Number of least significant bits of @f$v_{i,r-1}@f$ that the
 * recurrence discards.
 * @tparam m1 Offset @f$m_1@f$ of the second state word, in @f$(0, r)@f$.
 * @tparam m2 Offset @f$m_2@f$ of the third state word, in @f$(0, r)@f$.
 * @tparam m3 Offset @f$m_3@f$ of the fourth state word, in @f$(0, r)@f$.
 * @tparam T0 Matrix @f$T_0@f$ from @ref well::matrices.
 * @tparam T1 Matrix @f$T_1@f$ from @ref well::matrices.
 * @tparam T2 Matrix @f$T_2@f$ from @ref well::matrices.
 * @tparam T3 Matrix @f$T_3@f$ from @ref well::matrices.
 * @tparam T4 Matrix @f$T_4@f$ from @ref well::matrices.
 * @tparam T5 Matrix @f$T_5@f$ from @ref well::matrices.
 * @tparam T6 Matrix @f$T_6@f$ from @ref well::matrices.
 * @tparam T7 Matrix @f$T_7@f$ from @ref well::matrices.
 * @tparam Tempering Output transformation from @ref well::tempering. Its
 * bit masks must fit into @a w bits, which the engine checks at compile time.
 */
template
<
    class UIntType,
    std::size_t w,
    std::size_t r,
    std::size_t p,
    std::size_t m1,
    std::size_t m2,
    std::size_t m3,
    class T0,
    class T1,
    class T2,
    class T3,
    class T4,
    class T5,
    class T6,
    class T7,
    class Tempering
>
class well_engine
{
    BOOST_STATIC_ASSERT_MSG(!std::numeric_limits<UIntType>::is_signed,
        "UIntType must be unsigned");
    BOOST_STATIC_ASSERT_MSG(w >= 2, "word size must be at least two");
    BOOST_STATIC_ASSERT_MSG(w <=
        static_cast<std::size_t>(std::numeric_limits<UIntType>::digits),
            "word size cannot be represented using UIntType");
    BOOST_STATIC_ASSERT_MSG(r > 0, "state size must be non-zero");
    BOOST_STATIC_ASSERT_MSG(p < w,
        "number of mask bits cannot be greater than word size");
    BOOST_STATIC_ASSERT(m1 > 0 && m1 < r);
    BOOST_STATIC_ASSERT(m2 > 0 && m2 < r);
    BOOST_STATIC_ASSERT(m3 > 0 && m3 < r);
    BOOST_STATIC_ASSERT_MSG((detail::well_matrices_valid_for<w, T0, T1, T2, T3,
        T4, T5, T6, T7>::value), "T0 to T7 must apply to words of w bits");
    BOOST_STATIC_ASSERT_MSG((Tempering::template valid_for<w>::value),
        "Tempering must apply to words of w bits");

public:
    //! The unsigned integer type.
    typedef UIntType result_type;

#ifdef DOXYGEN
    //! Word size.
    static const std::size_t word_size = w;
    //! State size.
    static const std::size_t state_size = r;
    //! Number of mask bits.
    static const std::size_t mask_bits = p;
    //! Default seed value.
    static const UIntType default_seed = 5489U;
#else
    BOOST_STATIC_CONSTANT(std::size_t, word_size = w);
    BOOST_STATIC_CONSTANT(std::size_t, state_size = r);
    BOOST_STATIC_CONSTANT(std::size_t, mask_bits = p);
    BOOST_STATIC_CONSTANT(UIntType, default_seed = 5489U);
    BOOST_STATIC_CONSTANT(bool, has_fixed_range = false);
#endif

    /**
     * @brief Constructs a @ref well_engine and calls @ref seed().
     */
    well_engine()
    {
        seed();
    }

    /**
     * @brief Constructs a @ref well_engine and calls @ref seed(UIntType).
     */
#if defined(DOXYGEN)
    explicit well_engine(UIntType value)
#else
    BOOST_RANDOM_DETAIL_ARITHMETIC_CONSTRUCTOR(well_engine, UIntType, value)
#endif
    {
        seed(value);
    }

    /**
     * @brief Constructs a @ref well_engine and calls
     * @ref seed(InputIterator&, InputIterator).
     */
    template<class InputIterator>
    well_engine(InputIterator& first, InputIterator last)
    {
        seed(first, last);
    }

    /**
     * @brief Constructs a well_engine and calls @ref well_engine::seed(SeedSeq&).
     *
     * @note The copy constructor will always be preferred over the templated
     * constructor.
     */
#if defined(DOXYGEN)
    template<class SeedSeq>
    explicit well_engine(SeedSeq& seq)
#else
    BOOST_RANDOM_DETAIL_SEED_SEQ_CONSTRUCTOR(well_engine, SeedSeq, seq)
#endif
    {
        seed(seq);
    }

    /**
     * @brief Seeds a well_engine using values produced by seq.generate().
     *
     * A state that the recurrence would map to zero forever, because its only
     * set bits are discarded ones, gets the most significant bit of its first
     * word set instead.
     */
#if defined(DOXYGEN)
    template<class SeedSeq>
    void seed(SeedSeq& seq)
#else
    BOOST_RANDOM_DETAIL_SEED_SEQ_SEED(well_engine, SeedSeq, seq)
#endif
    {
        detail::seed_array_int<w>(seq, state_);
        index_ = state_size;
        fix_up_zero_state();
    }

    /**
     * @brief Seeds the state words @f$x_0,\dotsc,x_{r-1}@f$ with the
     * initialization of the Mersenne Twister.
     *
     * Sets @f$x_0 = v \bmod 2^w@f$ and, for @f$i = 1,\dotsc,r-1@f$,
     *
     * @f[
     * x_i = \bigl(f\,(x_{i-1} \oplus (x_{i-1} \gg (w-2))) + i\bigr) \bmod 2^w
     * @f]
     *
     * with @f$f = 1812433253@f$. The first call of @ref operator()() then
     * applies the recurrence to this state.
     */
#if defined(DOXYGEN)
    void seed(UIntType value)
#else
    BOOST_RANDOM_DETAIL_ARITHMETIC_SEED(well_engine, UIntType, value)
#endif
    {
        // New seeding algorithm from
        // http://www.math.sci.hiroshima-u.ac.jp/~m-mat/MT/MT2002/emt19937ar.html
        // In the previous versions, MSBs of the seed affected only MSBs of the
        // state x[].
        const UIntType mask = (max)();

        state_[0] = value & mask;

        std::size_t i = 1;
        UIntType (&s)[state_size] = state_;

        for ( ; i != state_size; ++i) {
            // See Knuth "The Art of Computer Programming"
            // Vol. 2, 3rd ed., page 106
            s[i] = static_cast<UIntType>((1812433253U * (s[i - 1] ^ (s[i - 1] >> (w - 2))) + i) & mask);
        }

        index_ = i;
    }

    /**
     * @brief Calls @ref well_engine::seed(UIntType) using
     * well_engine::default_seed.
     */
    void seed()
    {
        seed(default_seed);
    }

    /**
     * @brief Seeds the state from the next @a r words of @a w bits in
     * [@a first, @a last) and advances @a first past them.
     *
     * Fixes up an unusable state as @ref seed(SeedSeq&) does.
     *
     * @throws std::invalid_argument if the range holds fewer words.
     */
    template<class InputIterator>
    void seed(InputIterator& first, InputIterator last)
    {
        detail::fill_array_int<w>(first, last, state_);
        index_ = state_size;
        fix_up_zero_state();
    }

    /**
     * @brief Generates a random number.
     */
    result_type operator()()
    {
        BOOST_CONSTEXPR_OR_CONST UIntType word_mask = (max)();
        BOOST_CONSTEXPR_OR_CONST UIntType lower_mask =
            static_cast<UIntType>(~upper_mask());

        // v[i,j] = state[(r-i+j) mod r]
        const std::size_t i = mod(index_);

        // Equivalent to r-i but allows to avoid negative values in the
        // following two expressions
        const std::size_t j = i + r;
        const std::size_t k = mod(j - 1); // [i,r-1]
        const std::size_t l = mod(j - 2); // [i,r-2]

        const std::size_t im1 = mod(i + m1);
        const std::size_t im2 = mod(i + m2);
        const std::size_t im3 = mod(i + m3);

        UIntType z0;
        UIntType z1;
        UIntType z2;
        UIntType z3;
        UIntType z4;

        // Left shifts move bits beyond the word size into a wider UIntType,
        // so every word the recurrence computes is truncated to w bits. The
        // state words thus never hold bits beyond w, which the masks of z0
        // rely on.
        z0 = (state_[k] & upper_mask()) | (state_[l] & lower_mask);
        z1 = (T0::transform(state_[i]) ^
              T1::transform(state_[im1])) & word_mask;
        z2 = (T2::transform(state_[im2]) ^
              T3::transform(state_[im3])) & word_mask;
        z3 = z1 ^ z2;
        z4 = (T4::transform(z0) ^ T5::transform(z1) ^
              T6::transform(z2) ^ T7::transform(z3)) & word_mask;

        state_[i] = z3; // v[i+1,1]
        state_[k] = z4; // v[i+1,0]

        index_ = k;

        const std::size_t km2 = mod(k + m2);

        return Tempering::template apply<UIntType, r>(z4, state_, km2);
    }

    /**
     * @brief Returns the smallest value that the generator can produce.
     */
    static BOOST_CONSTEXPR result_type min BOOST_PREVENT_MACRO_SUBSTITUTION ()
    {
        return 0U;
    }

    /**
     * @brief Returns the largest value that the generator can produce.
     */
    static BOOST_CONSTEXPR result_type max BOOST_PREVENT_MACRO_SUBSTITUTION ()
    {
        return ~static_cast<UIntType>(0) >>
            (std::numeric_limits<UIntType>::digits - w);
    }

    /**
     * @brief Fills a range with random values.
     */
    template<class InputIterator>
    void generate(InputIterator first, InputIterator last)
    {
        detail::generate_from_int(*this, first, last);
    }

    /**
     * @brief Advances the state of the generator by @a z steps. Equivalent to
     *
     * @code
     * for (unsigned long long i = 0; i < z; ++i) {
     *     gen();
     * }
     * @endcode
     *
     * Beyond a threshold that grows with the state size, the generator jumps
     * ahead instead, in time logarithmic in @a z, following Haramoto et al.,
     * "Efficient Jump Ahead for F2-Linear Random Number Generators" (2008).
     * The first jump of each generator type also computes the
     * characteristic polynomial of its recurrence and the remainders of
     * the powers of two modulo it.
     */
    void discard(uintmax_t z)
    {
        if (z > discard_threshold()) {
            const detail::polynomial& phi = characteristic_polynomial();

            if (phi.size() != 0) {
                jump(z);
                return;
            }
        }

        while (z-- > 0) {
            (*this)();
        }
    }

    /**
     * @brief Compares the state of two generators for equality.
     */
    friend bool operator==(const well_engine& lhs, const well_engine& rhs)
    {
        for (std::size_t i = 0; i != state_size; ++i) {
            if (lhs.compute(i) != rhs.compute(i)) {
                return false;
            }
        }

        return true;
    }

    /**
     * @brief Compares the state of two generators for inequality.
     */
    friend bool operator!=(const well_engine& lhs, const well_engine& rhs)
    {
        return !(lhs == rhs);
    }

    /**
     * @brief Writes the state to the specified stream.
     */
    template<class E, class T>
    friend std::basic_ostream<E, T>&
        operator<<(std::basic_ostream<E, T>& out, const well_engine& gen)
    {
        const E space = out.widen(' ');

        for (std::size_t i = 0; i != state_size; ++i) {
            out << gen.compute(i) << space;
        }

        return out;
    }

    /**
     * @brief Reads the generator state from the specified input stream.
     *
     * The state consists of @a r words in the order that @c operator<<
     * writes them. If a word is missing, malformed or does not fit into @a w
     * bits, the operator sets @c std::ios_base::failbit on @a in and leaves
     * @a gen unchanged.
     */
    template<class E, class T>
    friend std::basic_istream<E, T>&
        operator>>(std::basic_istream<E, T>& in, well_engine& gen)
    {
        UIntType state[state_size];

        for (std::size_t i = 0; i != state_size; ++i) {
            // Skipping whitespace before each word rather than after it
            // accepts a state that ends at the end of the input.
            in >> std::ws >> state[i];

            if (!in) {
                return in;
            }

            if (state[i] > (max)()) {
                in.setstate(std::ios_base::failbit);
                return in;
            }
        }

        // Consumes the separator that operator<< writes after the last word.
        // A stream that already reached its end would fail on std::ws.
        if (in.good()) {
            in >> std::ws;
        }

        std::copy(state, state + state_size, gen.state_);
        gen.index_ = state_size;

        return in;
    }

private:
    //! @cond show_private

    /**
     * @brief Returns a mask of the bits of the word @f$v_{i,r-1}@f$ that enter
     * the recurrence, which are all but its @a p least significant ones.
     */
    static BOOST_CONSTEXPR UIntType upper_mask()
    {
        return static_cast<UIntType>(~static_cast<UIntType>(0) << p);
    }

    /**
     * @brief Replaces a freshly seeded state that the recurrence would map to
     * zero forever.
     *
     * Right after seeding, @c state_[r-1] holds @f$v_{i,r-1}@f$, whose
     * @a p least significant bits never enter the recurrence. The state is
     * unusable if those are its only set bits.
     */
    void fix_up_zero_state()
    {
        if ((state_[state_size - 1] & upper_mask()) != 0) {
            return;
        }

        for (std::size_t j = 0; j != state_size - 1; ++j) {
            if (state_[j] != 0) {
                return;
            }
        }

        state_[0] = static_cast<UIntType>(1) << (w - 1);
    }

    template<class T>
    static T mod(T value)
    {
        return detail::selective_modulo<T, r>::compute(value);
    }

    //! Returns the number @f$k = rw - p@f$ of state bits the recurrence uses.
    static BOOST_CONSTEXPR std::size_t degree()
    {
        return r * w - p;
    }

    /**
     * Returns the number of steps beyond which @c discard jumps ahead instead
     * of stepping. Each set bit of the distance costs one evaluation, whose
     * additions of states grow with @f$k^2@f$ and whose table grows with
     * @f$k@f$. The threshold @f$k^2/1024 + 16k@f$ lies within a factor of two
     * of the break-even points measured with GCC and Clang for
     * @f$k = 512@f$, 1024, 19937 and 44497. Defining
     * @c BOOST_RANDOM_WELL_DISCARD_THRESHOLD overrides the threshold.
     */
    static uintmax_t discard_threshold()
    {
#ifdef BOOST_RANDOM_WELL_DISCARD_THRESHOLD
        return BOOST_RANDOM_WELL_DISCARD_THRESHOLD;
#else
        BOOST_CONSTEXPR_OR_CONST uintmax_t squared_degree_divisor = 1024;
        BOOST_CONSTEXPR_OR_CONST uintmax_t degree_factor = 16;
        const uintmax_t k = degree();
        return k * k / squared_degree_divisor + degree_factor * k;
#endif
    }

    /**
     * Returns the characteristic polynomial of the recurrence on the
     * @f$k = rw - p@f$ state bits that it uses, or an empty polynomial where
     * the outputs follow a shorter recurrence, as for parameters that do not
     * reach the full period @f$2^k - 1@f$.
     */
    static const detail::polynomial& characteristic_polynomial()
    {
        static const detail::polynomial phi =
            compute_characteristic_polynomial();
        return phi;
    }

    //! Returns @f$t^{2^j} \bmod \varphi(t)@f$ for every bit @f$j@f$ of
    //! @c uintmax_t.
    static const std::vector<detail::polynomial>& squares_of_t()
    {
        static const std::vector<detail::polynomial> squares =
            detail::mod_pow_x_squares_dense(
                std::numeric_limits<uintmax_t>::digits,
                characteristic_polynomial());
        return squares;
    }

    static detail::polynomial compute_characteristic_polynomial()
    {
        const std::size_t length = 2 * degree();
        // The lowest bits of the outputs follow the recurrence of the state,
        // and 2k bits determine a recurrence of length k.
        well_engine engine;
        detail::polynomial bits;
        bits.resize(length);

        for (std::size_t i = 0; i != length; ++i) {
            bits[i] = (engine() & 1U) != 0;
        }

        const detail::polynomial phi = detail::minimal_polynomial(bits, length);

        // A recurrence of length k with a nonzero constant term leaves only
        // the p discarded state bits to the kernel of the transition matrix,
        // which jump relies on.
        if (phi.size() != degree() + 1 || !phi[0]) {
            return detail::polynomial();
        }

        return phi;
    }

    /**
     * Advances the state by @a z steps, where @a z is at least 1, following
     * Haramoto et al. (2008). The first step maps the state bits that the
     * recurrence discards to zero, which leaves a state on which the
     * characteristic polynomial @f$\varphi@f$ of the transition matrix
     * @f$A@f$ vanishes. There @f$A^{2^j} = g_j(A)@f$ with
     * @f$g_j(t) = t^{2^j} \bmod \varphi(t)@f$, so one evaluation of a
     * cached @f$g_j@f$ per set bit @f$j@f$ of @f$z - 1@f$ takes the
     * remaining steps.
     */
    void jump(uintmax_t z)
    {
        const std::vector<detail::polynomial>& squares = squares_of_t();
        (*this)();

        uintmax_t rest = z - 1;

        for (std::size_t j = 0; rest != 0; ++j) {
            if ((rest & 1U) != 0) {
                evaluate(squares[j]);
            }

            rest >>= 1;
        }
    }

    /**
     * Replaces the state @f$x@f$ by @f$h(A)\,x@f$ with Horner's rule and the
     * sliding window of Haramoto et al. (2008). A window starts at a nonzero
     * coefficient of @f$h@f$ and covers it and the @f$q@f$ coefficients below
     * it, so its polynomial @f$t@f$ has degree @f$q@f$. A table holds
     * @f$t(A)\,x@f$ for all @f$2^q@f$ such polynomials, filled in Gray code
     * order with one addition per entry. Each window then costs @f$q + 1@f$
     * steps and one addition, instead of one addition per nonzero
     * coefficient.
     */
    void evaluate(const detail::polynomial& h)
    {
        // Larger windows save additions but outgrow the cache with the
        // table, which made q = 5 to 7 the fastest for k = 19937 and
        // k = 44497 with GCC and Clang.
        BOOST_CONSTEXPR_OR_CONST std::size_t window_bits = 5;
        BOOST_CONSTEXPR_OR_CONST std::size_t entries =
            std::size_t(1) << window_bits;
        // powers holds A^b x for b from 0 to window_bits, and the entry n of
        // table the sum of A^q x and of A^b x over the set bits b of n.
        std::vector<UIntType> powers((window_bits + 1) * state_size);
        std::vector<UIntType> table(entries * state_size);
        well_engine walker(*this);

        for (std::size_t b = 0; b <= window_bits; ++b) {
            for (std::size_t j = 0; j != state_size; ++j) {
                powers[b * state_size + j] = walker.compute(j);
            }

            walker();
        }

        std::copy(powers.begin() + window_bits * state_size, powers.end(),
            table.begin());

        for (std::size_t n = 1; n != entries; ++n) {
            const std::size_t code = n ^ (n >> 1);
            const std::size_t previous = (n - 1) ^ ((n - 1) >> 1);
            std::size_t bit = 0;

            while (((n >> bit) & 1U) == 0) {
                ++bit;
            }

            for (std::size_t j = 0; j != state_size; ++j) {
                table[code * state_size + j] =
                    table[previous * state_size + j]
                    ^ powers[bit * state_size + j];
            }
        }

        std::fill_n(state_, state_size, UIntType(0));

        for (std::size_t i = h.size(); i-- > 0;) {
            if (h[i] && i >= window_bits) {
                std::size_t n = 0;

                for (std::size_t b = 0; b != window_bits; ++b) {
                    if (h[i - window_bits + b]) {
                        n |= std::size_t(1) << b;
                    }
                }

                for (std::size_t s = 0; s <= window_bits; ++s) {
                    (*this)();
                }

                add(&table[n * state_size]);
                i -= window_bits;
            } else {
                (*this)();

                if (h[i]) {
                    add(&powers[0]);
                }
            }
        }
    }

    //! Adds a state of @c state_size words in logical order to the state.
    void add(const UIntType* words)
    {
        const std::size_t base = mod(index_);
        const std::size_t head = state_size - base;

        for (std::size_t j = 0; j != head; ++j) {
            state_[base + j] ^= words[j];
        }

        for (std::size_t j = head; j != state_size; ++j) {
            state_[j - head] ^= words[j];
        }
    }

    UIntType compute(std::size_t index) const
    {
        return state_[mod(index_ + mod(index + r))];
    }

    UIntType state_[r];
    std::size_t index_;

    //! @endcond
};

//! @cond show_private

#ifndef BOOST_NO_INCLASS_MEMBER_INITIALIZATION
template<class UIntType, std::size_t w, std::size_t r, std::size_t p,
    std::size_t m1, std::size_t m2, std::size_t m3, class T0, class T1,
    class T2, class T3, class T4, class T5, class T6, class T7, class Tempering>
const std::size_t well_engine<UIntType, w, r, p, m1, m2, m3, T0, T1, T2, T3, T4, T5,
      T6, T7, Tempering>::word_size;
template<class UIntType, std::size_t w, std::size_t r, std::size_t p,
    std::size_t m1, std::size_t m2, std::size_t m3, class T0, class T1,
    class T2, class T3, class T4, class T5, class T6, class T7, class Tempering>
const std::size_t well_engine<UIntType, w, r, p, m1, m2, m3, T0, T1, T2, T3, T4, T5,
      T6, T7, Tempering>::state_size;
template<class UIntType, std::size_t w, std::size_t r, std::size_t p,
    std::size_t m1, std::size_t m2, std::size_t m3, class T0, class T1,
    class T2, class T3, class T4, class T5, class T6, class T7, class Tempering>
const std::size_t well_engine<UIntType, w, r, p, m1, m2, m3, T0, T1, T2, T3, T4, T5,
      T6, T7, Tempering>::mask_bits;
template<class UIntType, std::size_t w, std::size_t r, std::size_t p,
    std::size_t m1, std::size_t m2, std::size_t m3, class T0, class T1,
    class T2, class T3, class T4, class T5, class T6, class T7, class Tempering>
const UIntType well_engine<UIntType, w, r, p, m1, m2, m3, T0, T1, T2, T3, T4, T5, T6,
      T7, Tempering>::default_seed;
template<class UIntType, std::size_t w, std::size_t r, std::size_t p,
    std::size_t m1, std::size_t m2, std::size_t m3, class T0, class T1,
    class T2, class T3, class T4, class T5, class T6, class T7, class Tempering>
const bool well_engine<UIntType, w, r, p, m1, m2, m3, T0, T1, T2, T3, T4, T5, T6,
      T7, Tempering>::has_fixed_range;
#endif // BOOST_NO_INCLASS_MEMBER_INITIALIZATION

//! @endcond


//! @cond hide_private

namespace detail {

/**
 * @name Base WELL definitions with pluggable tempering method
 * @{
 */

template
<
    class UIntType,
    std::size_t w,
    std::size_t r,
    std::size_t p,
    std::size_t m1,
    std::size_t m2,
    std::size_t m3,
    class T0,
    class T1,
    class T2,
    class T3,
    class T4,
    class T5,
    class T6,
    class T7
>
struct well_quoted
{
    template<class T>
    struct apply
    {
        typedef well_engine<UIntType, w, r, p, m1, m2, m3, T0, T1, T2, T3, T4, T5, T6,
            T7, T> type;
    };
};

namespace matrices = well::matrices;

namespace well_params {

BOOST_CONSTEXPR_OR_CONST uint_least32_t a1 = 0xda442d24U;
BOOST_CONSTEXPR_OR_CONST uint_least32_t a2 = 0xd3e43ffdU;
BOOST_CONSTEXPR_OR_CONST uint_least32_t a3 = 0x8bdcb91eU;
BOOST_CONSTEXPR_OR_CONST uint_least32_t a4 = 0x86a9d87eU;
BOOST_CONSTEXPR_OR_CONST uint_least32_t a5 = 0xa8c296d1U;
BOOST_CONSTEXPR_OR_CONST uint_least32_t a6 = 0x5d6b45ccU;
BOOST_CONSTEXPR_OR_CONST uint_least32_t a7 = 0xb729fcecU;

} // namespace well_params

typedef well_quoted<uint32_t, 32, 16, 0, 13, 9, 5,
    matrices::M3<-16>, matrices::M3<-15>, matrices::M3<11>, matrices::M0,
    matrices::M3<-2>, matrices::M3<-18>, matrices::M2<-28>,
    matrices::M5<-5, well_params::a1> > well512a_base;

typedef well_quoted<uint32_t, 32, 17, 23, 13, 11, 10,
    matrices::M3<-13>, matrices::M3<-15>, matrices::M1, matrices::M2<-21>,
    matrices::M3<-13>, matrices::M2<1>, matrices::M0, matrices::M3<11> >
    well521a_base;

typedef well_quoted<uint32_t, 32, 17, 23, 11, 10, 7,
    matrices::M3<-21>, matrices::M3<6>, matrices::M0, matrices::M3<-13>,
    matrices::M3<13>, matrices::M2<-10>, matrices::M2<-5>, matrices::M3<13> >
    well521b_base;

typedef well_quoted<uint32_t, 32, 19, 1, 16, 15, 14,
    matrices::M3<19>, matrices::M3<11>, matrices::M3<-14>, matrices::M1,
    matrices::M3<18>, matrices::M1, matrices::M0, matrices::M3<-5> >
    well607a_base;

typedef well_quoted<uint32_t, 32, 19, 1, 16, 8, 13,
    matrices::M3<-18>, matrices::M3<-14>, matrices::M0, matrices::M3<18>,
    matrices::M3<-24>, matrices::M3<5>, matrices::M3<-1>, matrices::M0>
    well607b_base;

typedef well_quoted<uint32_t, 32, 25, 0, 14, 18, 17,
    matrices::M1, matrices::M3<-15>, matrices::M3<10>, matrices::M3<-11>,
    matrices::M3<16>, matrices::M2<20>, matrices::M1, matrices::M3<-28> >
    well800a_base;

typedef well_quoted<uint32_t, 32, 25, 0, 9, 4, 22,
    matrices::M3<-29>, matrices::M2<-14>, matrices::M1, matrices::M2<19>,
    matrices::M1, matrices::M3<10>, matrices::M4<well_params::a2>,
    matrices::M3<-25> > well800b_base;

typedef well_quoted<uint32_t, 32, 32, 0, 3, 24, 10,
    matrices::M1, matrices::M3<8>, matrices::M3<-19>, matrices::M3<-14>,
    matrices::M3<-11>, matrices::M3<-7>, matrices::M3<-13>, matrices::M0>
    well1024a_base;

typedef well_quoted<uint32_t, 32, 32, 0, 22, 25, 26,
    matrices::M3<-21>, matrices::M3<17>, matrices::M4<well_params::a3>,
    matrices::M3<15>, matrices::M3<-14>, matrices::M3<-21>, matrices::M1,
    matrices::M0> well1024b_base;

typedef well_quoted<uint32_t, 32, 624, 31, 70, 179, 449,
    matrices::M3<-25>, matrices::M3<27>, matrices::M2<9>, matrices::M3<1>,
    matrices::M1, matrices::M3<-9>, matrices::M3<-21>, matrices::M3<21> >
    well19937a_base;

typedef well_quoted<uint32_t, 32, 624, 31, 203, 613, 123,
    matrices::M3<7>, matrices::M1, matrices::M3<12>, matrices::M3<-10>,
    matrices::M3<-19>, matrices::M2<-11>, matrices::M3<4>, matrices::M3<-10> >
    well19937b_base;

typedef well_quoted<uint32_t, 32, 679, 27, 151, 327, 84,
    matrices::M1, matrices::M3<-26>, matrices::M3<19>, matrices::M0,
    matrices::M3<27>, matrices::M3<-11>,
    matrices::M6<32, 15, 27, 10, well_params::a4>, matrices::M3<-16> >
    well21701a_base;

typedef well_quoted<uint32_t, 32, 726, 23, 667, 43, 462,
    matrices::M3<28>, matrices::M1, matrices::M3<18>, matrices::M3<3>,
    matrices::M3<21>, matrices::M3<-17>, matrices::M3<-28>, matrices::M3<-1> >
    well23209a_base;

typedef well_quoted<uint32_t, 32, 726, 23, 610, 175, 662,
    matrices::M4<well_params::a5>, matrices::M1,
    matrices::M6<32, 15, 15, 30, well_params::a6>, matrices::M3<-24>,
    matrices::M3<-26>, matrices::M1, matrices::M0, matrices::M3<16> >
    well23209b_base;

typedef well_quoted<uint32_t, 32, 1391, 15, 23, 481, 229,
    matrices::M3<-24>, matrices::M3<30>, matrices::M3<-10>, matrices::M2<-26>,
    matrices::M1, matrices::M3<20>, matrices::M6<32, 9, 5, 14, well_params::a7>,
    matrices::M1> well44497a_base;

//! @}

} // namespace detail

//! @endcond

/**
 * WELL512a from Panneton, L'Ecuyer and Matsumoto (2006). Period
 * @f$2^{512}-1@f$.
 */
typedef detail::well512a_base::apply<well::tempering::none>::type well512a;
/**
 * WELL521a from Panneton, L'Ecuyer and Matsumoto (2006). Period
 * @f$2^{521}-1@f$.
 */
typedef detail::well521a_base::apply<well::tempering::none>::type well521a;
/**
 * WELL521b from Panneton, L'Ecuyer and Matsumoto (2006). Period
 * @f$2^{521}-1@f$.
 */
typedef detail::well521b_base::apply<well::tempering::none>::type well521b;
/**
 * WELL607a from Panneton, L'Ecuyer and Matsumoto (2006). Period
 * @f$2^{607}-1@f$.
 */
typedef detail::well607a_base::apply<well::tempering::none>::type well607a;
/**
 * WELL607b from Panneton, L'Ecuyer and Matsumoto (2006). Period
 * @f$2^{607}-1@f$.
 */
typedef detail::well607b_base::apply<well::tempering::none>::type well607b;
/**
 * WELL800a from Panneton, L'Ecuyer and Matsumoto (2006). Period
 * @f$2^{800}-1@f$.
 */
typedef detail::well800a_base::apply<well::tempering::none>::type well800a;
/**
 * WELL800b from Panneton, L'Ecuyer and Matsumoto (2006). Period
 * @f$2^{800}-1@f$.
 */
typedef detail::well800b_base::apply<well::tempering::none>::type well800b;
/**
 * WELL1024a from Panneton, L'Ecuyer and Matsumoto (2006). Period
 * @f$2^{1024}-1@f$.
 */
typedef detail::well1024a_base::apply<well::tempering::none>::type well1024a;
/**
 * WELL1024b from Panneton, L'Ecuyer and Matsumoto (2006). Period
 * @f$2^{1024}-1@f$.
 */
typedef detail::well1024b_base::apply<well::tempering::none>::type well1024b;
/**
 * WELL19937a from Panneton, L'Ecuyer and Matsumoto (2006). Period
 * @f$2^{19937}-1@f$.
 */
typedef detail::well19937a_base::apply<well::tempering::none>::type well19937a;
/**
 * WELL19937b from Panneton, L'Ecuyer and Matsumoto (2006). Period
 * @f$2^{19937}-1@f$.
 */
typedef detail::well19937b_base::apply<well::tempering::none>::type well19937b;
/**
 * WELL19937c, which is WELL19937a with the tempering of
 * Matsumoto and Kurita that makes it maximally equidistributed.
 * Period @f$2^{19937}-1@f$.
 */
typedef detail::well19937a_base::apply<
    well::tempering::matsumoto_kurita<0xe46e1700U, 0x9b868000U> >::type
    well19937c;
/**
 * WELL21701a from Panneton, L'Ecuyer and Matsumoto (2006). Period
 * @f$2^{21701}-1@f$.
 */
typedef detail::well21701a_base::apply<well::tempering::none>::type well21701a;
/**
 * WELL23209a from Panneton, L'Ecuyer and Matsumoto (2006). Period
 * @f$2^{23209}-1@f$.
 */
typedef detail::well23209a_base::apply<well::tempering::none>::type well23209a;
/**
 * WELL23209b from Panneton, L'Ecuyer and Matsumoto (2006). Period
 * @f$2^{23209}-1@f$.
 */
typedef detail::well23209b_base::apply<well::tempering::none>::type well23209b;
/**
 * WELL44497a from Panneton, L'Ecuyer and Matsumoto (2006). Period
 * @f$2^{44497}-1@f$.
 */
typedef detail::well44497a_base::apply<well::tempering::none>::type well44497a;
/**
 * WELL44497b, which is WELL44497a with the tempering of
 * Matsumoto and Kurita that makes it maximally equidistributed.
 * Period @f$2^{44497}-1@f$.
 */
typedef detail::well44497a_base::apply<
    well::tempering::matsumoto_kurita<0x93dd1400U, 0xfa118000U> >::type
    well44497b;

/**
 * WELL800a with the tempering of Harase (2009), which makes it
 * maximally equidistributed. Period @f$2^{800}-1@f$.
 */
typedef detail::well800a_base::apply<
    well::tempering::harase<0x4880U> >::type maxeqdist_well800a;
/**
 * WELL800b with the tempering of Harase (2009), which makes it
 * maximally equidistributed. Period @f$2^{800}-1@f$.
 */
typedef detail::well800b_base::apply<
    well::tempering::harase<0x17030806U> >::type maxeqdist_well800b;
// NOTE The paper mentions a 0x4118000 bit mask not 0x41180000 (note the
// additional trailing 0). However, the original implementation uses the latter.
/**
 * WELL19937a with the tempering of Harase (2009), which makes it
 * maximally equidistributed. Period @f$2^{19937}-1@f$.
 */
typedef detail::well19937a_base::apply<
    well::tempering::harase<0x41180000U> >::type maxeqdist_well19937a;
/**
 * WELL19937b with the tempering of Harase (2009), which makes it
 * maximally equidistributed. Period @f$2^{19937}-1@f$.
 */
typedef detail::well19937b_base::apply<
    well::tempering::harase<0x30200010U> >::type maxeqdist_well19937b;
/**
 * WELL21701a with the tempering of Harase (2009), which makes it
 * maximally equidistributed. Period @f$2^{21701}-1@f$.
 */
typedef detail::well21701a_base::apply<
    well::tempering::harase<0x1002U> >::type maxeqdist_well21701a;
/**
 * WELL23209a with the tempering of Harase (2009), which makes it
 * maximally equidistributed. Period @f$2^{23209}-1@f$.
 */
typedef detail::well23209a_base::apply<
    well::tempering::harase<0x5100000U> >::type maxeqdist_well23209a;
/**
 * WELL23209b with the tempering of Harase (2009), which makes it
 * maximally equidistributed. Period @f$2^{23209}-1@f$.
 */
typedef detail::well23209b_base::apply<
    well::tempering::harase<0x34000300U> >::type maxeqdist_well23209b;
/**
 * WELL44497a with the tempering of Harase (2009), which makes it
 * maximally equidistributed. Period @f$2^{44497}-1@f$.
 */
typedef detail::well44497a_base::apply<
    well::tempering::harase<0x48000000U> >::type maxeqdist_well44497a;

} // namespace random
} // namespace boost

#endif // !defined(BOOST_RANDOM_WELL_HPP)
