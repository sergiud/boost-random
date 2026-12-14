/* test_polynomial.cpp
 *
 * Copyright Sergiu Deitsch 2026
 *
 * Distributed under the Boost Software License, Version 1.0. (See
 * accompanying file LICENSE_1_0.txt or copy at
 * http://www.boost.org/LICENSE_1_0.txt)
 */

#include <boost/cstdint.hpp>
#include <boost/random/detail/polynomial.hpp>
#include <boost/random/mersenne_twister.hpp>

#include <cstddef>
#include <limits>
#include <vector>

#define BOOST_TEST_MAIN
#include <boost/test/unit_test.hpp>

namespace {

using boost::random::detail::polynomial;

typedef std::vector<boost::uint64_t> words_type;

BOOST_CONSTEXPR_OR_CONST std::size_t word_bits = 64;
//! The smallest degree for which the dense and sparse powers are compared.
BOOST_CONSTEXPR_OR_CONST std::size_t smallest_degree = 1;
BOOST_CONSTEXPR_OR_CONST std::size_t largest_compared_degree = 130;
BOOST_CONSTEXPR_OR_CONST boost::uintmax_t large_exponent = 1000003;

/**
 * Dense irreducible polynomials over GF(2) of degrees around one and two
 * words, as 64-bit words with the lowest coefficients first. SymPy's
 * @c Poly(..., modulus=2).is_irreducible confirmed each of them.
 */
const boost::uint64_t irreducible_63[] = {0xfddf90b4f232ea39U};
const boost::uint64_t irreducible_64[] = {
    0x9254d4326b022d23U, 0x0000000000000001U};
const boost::uint64_t irreducible_65[] = {
    0x04113126fed8e50bU, 0x0000000000000002U};
const boost::uint64_t irreducible_127[] = {
    0x4119caf2d13369f7U, 0xda76ae5d82cb7a6aU};
const boost::uint64_t irreducible_128[] = {
    0x46d30d28267500f1U, 0x6cb0cabda73a595aU, 0x0000000000000001U};
const boost::uint64_t irreducible_129[] = {
    0x379afab0046fe50fU, 0xfee68073d3054620U, 0x0000000000000003U};

template<std::size_t N>
polynomial from_words(const boost::uint64_t (&words)[N], std::size_t degree)
{
    polynomial result;
    result.resize(degree + 1);

    for (std::size_t i = 0; i <= degree; ++i) {
        result[i] = ((words[i / word_bits] >> (i % word_bits)) & 1U) != 0;
    }

    return result;
}

//! Returns @a length bits of the recurrence with characteristic polynomial @a phi.
polynomial sequence_of(const polynomial& phi, std::size_t length)
{
    const std::size_t degree = phi.size() - 1;
    boost::random::mt19937 rng;
    polynomial bits;
    bits.resize(length);

    for (std::size_t n = 0; n < degree; ++n) {
        bits[n] = (rng() & 1U) != 0;
    }

    // An irreducible polynomial generates no recurrence shorter than its
    // degree from a nonzero initial state.
    bits[degree - 1] = true;

    for (std::size_t n = degree; n < length; ++n) {
        bool value = false;

        for (std::size_t j = 0; j < degree; ++j) {
            value = value != (phi[j] && bits[n - degree + j]);
        }

        bits[n] = value;
    }

    return bits;
}

std::vector<bool> coefficients(const polynomial& p)
{
    std::vector<bool> result(p.size());

    for (std::size_t i = 0; i != p.size(); ++i) {
        result[i] = p[i];
    }

    return result;
}

template<std::size_t N>
void check_recovers(const boost::uint64_t (&words)[N], std::size_t degree)
{
    const polynomial phi = from_words(words, degree);

    BOOST_TEST_CONTEXT("degree " << degree)
    {
        BOOST_TEST(coefficients(boost::random::detail::minimal_polynomial(
            sequence_of(phi, 2 * degree), 2 * degree)) == coefficients(phi),
            boost::test_tools::per_element());
        BOOST_TEST(coefficients(boost::random::detail::minimal_polynomial(
            sequence_of(phi, 3 * degree), 3 * degree)) == coefficients(phi),
            boost::test_tools::per_element());
    }
}

polynomial random_modulus(std::size_t degree, boost::random::mt19937& rng)
{
    polynomial result;
    result.resize(degree + 1);

    for (std::size_t i = 0; i < degree; ++i) {
        result[i] = (rng() & 1U) != 0;
    }

    result[degree] = true;
    return result;
}

/**
 * Returns the powers of x of the given exponents modulo @a mod, computed by
 * @a power, as the constant coefficient of each remainder.
 */
template<class Power>
std::vector<bool> constant_terms(Power power, const polynomial& mod,
    const std::vector<boost::uintmax_t>& exponents)
{
    std::vector<bool> result;

    for (std::size_t i = 0; i != exponents.size(); ++i) {
        const polynomial remainder = power(exponents[i], mod);
        BOOST_TEST(remainder.size() == 1U);
        result.push_back(remainder[0]);
    }

    return result;
}

polynomial dense_power(boost::uintmax_t exponent, const polynomial& mod)
{
    return mod_pow_x_dense(exponent, mod);
}

polynomial sparse_power(boost::uintmax_t exponent, const polynomial& mod)
{
    return mod_pow_x(exponent, mod);
}

std::vector<boost::uintmax_t> degree_one_exponents()
{
    const boost::uintmax_t values[] = {
        0, 1, 2, 3, word_bits, (std::numeric_limits<boost::uintmax_t>::max)()
    };

    return std::vector<boost::uintmax_t>(
        values, values + sizeof(values) / sizeof(values[0]));
}

} // namespace

BOOST_AUTO_TEST_CASE(test_power_modulo_x_plus_one_is_one)
{
    polynomial mod;
    mod[1] = true;
    mod[0] = true;
    const std::vector<boost::uintmax_t> exponents = degree_one_exponents();
    const std::vector<bool> ones(exponents.size(), true);

    BOOST_TEST(constant_terms(sparse_power, mod, exponents) == ones,
        boost::test_tools::per_element());
    BOOST_TEST(constant_terms(dense_power, mod, exponents) == ones,
        boost::test_tools::per_element());
}

BOOST_AUTO_TEST_CASE(test_power_modulo_x_is_zero_from_exponent_one)
{
    polynomial mod;
    mod[1] = true;
    const std::vector<boost::uintmax_t> exponents = degree_one_exponents();
    std::vector<bool> expected(exponents.size(), false);
    expected.front() = true;

    BOOST_TEST(constant_terms(sparse_power, mod, exponents) == expected,
        boost::test_tools::per_element());
    BOOST_TEST(constant_terms(dense_power, mod, exponents) == expected,
        boost::test_tools::per_element());
}

BOOST_AUTO_TEST_CASE(test_minimal_polynomial_recovers_irreducible_polynomial)
{
    check_recovers(irreducible_63, 63);
    check_recovers(irreducible_64, 64);
    check_recovers(irreducible_65, 65);
    check_recovers(irreducible_127, 127);
    check_recovers(irreducible_128, 128);
    check_recovers(irreducible_129, 129);
}

BOOST_AUTO_TEST_CASE(test_squares_of_x_match_powers)
{
    BOOST_CONSTEXPR_OR_CONST std::size_t count =
        std::numeric_limits<boost::uintmax_t>::digits;
    boost::random::mt19937 rng;

    for (std::size_t degree = smallest_degree;
        degree <= largest_compared_degree; ++degree) {
        const polynomial mod = random_modulus(degree, rng);
        const std::vector<polynomial> squares =
            mod_pow_x_squares_dense(count, mod);

        BOOST_TEST_REQUIRE(squares.size() == count);

        for (std::size_t j = 0; j != count; ++j) {
            BOOST_TEST_CONTEXT("degree " << degree << ", square " << j)
            {
                BOOST_TEST(coefficients(squares[j]) ==
                    coefficients(mod_pow_x(boost::uintmax_t(1) << j, mod)),
                    boost::test_tools::per_element());
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(test_no_squares_of_x_requested)
{
    boost::random::mt19937 rng;

    BOOST_TEST(mod_pow_x_squares_dense(0, random_modulus(
        largest_compared_degree, rng)).empty());
}

BOOST_AUTO_TEST_CASE(test_dense_power_matches_sparse_power)
{
    boost::random::mt19937 rng;

    for (std::size_t degree = smallest_degree;
        degree <= largest_compared_degree; ++degree) {
        const polynomial mod = random_modulus(degree, rng);
        const boost::uintmax_t exponents[] = {
            0, 1, 2, degree - 1, degree, 2 * degree + 1, large_exponent,
            (std::numeric_limits<boost::uintmax_t>::max)()
        };

        for (std::size_t i = 0; i != sizeof(exponents) / sizeof(exponents[0]);
            ++i) {
            BOOST_TEST_CONTEXT("degree " << degree << ", exponent "
                << exponents[i])
            {
                BOOST_TEST(coefficients(mod_pow_x_dense(exponents[i], mod)) ==
                    coefficients(mod_pow_x(exponents[i], mod)),
                    boost::test_tools::per_element());
            }
        }
    }
}
