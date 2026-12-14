/* test_well.cpp
 *
 * Copyright Sergiu Deitsch 2026
 *
 * Distributed under the Boost Software License, Version 1.0. (See
 * accompanying file LICENSE_1_0.txt or copy at
 * http://www.boost.org/LICENSE_1_0.txt)
 */

#include <boost/cstdint.hpp>
#include <boost/mpl/list.hpp>
#include <boost/random/well.hpp>

#include <algorithm>
#include <cstddef>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#define BOOST_TEST_MAIN
#include <boost/test/unit_test.hpp>

namespace {

typedef std::vector<boost::uint32_t> words_type;

BOOST_CONSTEXPR_OR_CONST boost::uint32_t most_significant_bit = 0x80000000U;
BOOST_CONSTEXPR_OR_CONST boost::uint32_t seed_value_for_stream_tests = 12345U;

//! Seed sequence whose output is a fixed list of words.
class fixed_seed_seq
{
public:
    typedef boost::uint32_t result_type;

    explicit fixed_seed_seq(const words_type& words)
        : words_(words)
    {
    }

    template<class Iter>
    void generate(Iter first, Iter last) const
    {
        for (std::size_t i = 0; first != last; ++first, ++i) {
            *first = words_.at(i);
        }
    }

private:
    words_type words_;
};

template<class Engine>
Engine from_words(const words_type& words)
{
    words_type::const_iterator first = words.begin();
    return Engine(first, words.end());
}

template<class Engine>
words_type to_words(const Engine& engine)
{
    std::stringstream stream;
    stream << engine;
    words_type words(Engine::state_size);
    for (std::size_t i = 0; i != words.size(); ++i) {
        stream >> words[i];
    }
    return words;
}

template<class Engine>
words_type outputs(Engine& engine, std::size_t count)
{
    words_type values(count);
    for (std::size_t i = 0; i != count; ++i) {
        values[i] = static_cast<boost::uint32_t>(engine());
    }
    return values;
}

//! Words that are zero except for the given value in the last state word.
template<class Engine>
words_type last_word_only(boost::uint32_t value)
{
    words_type words(Engine::state_size, 0U);
    words.back() = value;
    return words;
}

//! The state that seeding produces for an otherwise unusable state.
template<class Engine>
words_type fixed_up(words_type words)
{
    words.front() = most_significant_bit;
    return words;
}

/**
 * @brief Checks that seeding from an iterator range and from a seed sequence,
 * both yielding @a words, leaves the state @a expected.
 */
template<class Engine>
void check_seeded_state(const words_type& words, const words_type& expected)
{
    BOOST_TEST_CONTEXT("iterator range")
    {
        BOOST_TEST(to_words(from_words<Engine>(words)) == expected,
            boost::test_tools::per_element());
    }
    BOOST_TEST_CONTEXT("seed sequence")
    {
        const fixed_seed_seq seq(words);
        BOOST_TEST(to_words(Engine(seq)) == expected,
            boost::test_tools::per_element());
    }
}

typedef boost::mpl::list<
    boost::random::well512a,
    boost::random::well19937a,
    boost::random::well44497b,
    boost::random::maxeqdist_well800a
> engines;

// Generators that discard the lower bits of one state word.
typedef boost::mpl::list<
    boost::random::well521a,
    boost::random::well607b,
    boost::random::well19937a,
    boost::random::well21701a,
    boost::random::well23209b,
    boost::random::well44497b
> masked_engines;

} // namespace

BOOST_AUTO_TEST_CASE_TEMPLATE(test_seed_keeps_used_bits_of_first_word,
    Engine, masked_engines)
{
    words_type words(Engine::state_size, 0U);
    words.front() = 1U;

    check_seeded_state<Engine>(words, words);
}

BOOST_AUTO_TEST_CASE_TEMPLATE(test_masked_engines_keep_used_bits_of_last_word,
    Engine, masked_engines)
{
    // The most significant bit of the last state word enters the recurrence,
    // so a state holding only that bit is usable as it is.
    const words_type words = last_word_only<Engine>(most_significant_bit);

    check_seeded_state<Engine>(words, words);
}

BOOST_AUTO_TEST_CASE_TEMPLATE(test_zero_seed_is_fixed_up, Engine, engines)
{
    const words_type zeros(Engine::state_size, 0U);

    check_seeded_state<Engine>(zeros, fixed_up<Engine>(zeros));
}

BOOST_AUTO_TEST_CASE_TEMPLATE(test_comparison_sees_every_word, Engine, engines)
{
    const words_type base(Engine::state_size, most_significant_bit);
    const Engine reference = from_words<Engine>(base);

    for (std::size_t i = 0; i != Engine::state_size; ++i) {
        words_type words = base;
        words[i] = 1U;
        const Engine other = from_words<Engine>(words);

        BOOST_TEST_INFO("differing word " << i);
        BOOST_TEST(!(reference == other));
        BOOST_TEST(reference != other);
    }
}

BOOST_AUTO_TEST_CASE_TEMPLATE(test_stream_restores_sequence, Engine, engines)
{
    // An offset that leaves the current position away from the first word.
    const std::size_t offset = Engine::state_size / 2 + 3;
    const std::size_t count = 3 * Engine::state_size;

    Engine engine;
    engine.discard(offset);
    std::stringstream stream;
    stream << engine;
    Engine restored = from_words<Engine>(words_type(Engine::state_size, 1U));
    stream >> restored;

    BOOST_TEST(outputs(restored, count) == outputs(engine, count),
        boost::test_tools::per_element());
}

BOOST_AUTO_TEST_CASE_TEMPLATE(test_iterator_seed_consumes_state_size_words,
    Engine, engines)
{
    const words_type words(Engine::state_size + 1, 1U);
    words_type::const_iterator first = words.begin();
    Engine engine(first, words.end());

    BOOST_TEST(static_cast<std::size_t>(first - words.begin())
        == Engine::state_size);

    first = words.begin();
    engine.seed(first, words.end());
    BOOST_TEST(static_cast<std::size_t>(first - words.begin())
        == Engine::state_size);
}

BOOST_AUTO_TEST_CASE_TEMPLATE(test_iterator_seed_rejects_short_input, Engine,
    engines)
{
    const words_type words(Engine::state_size - 1, 1U);
    words_type::const_iterator first = words.begin();

    BOOST_CHECK_THROW(Engine(first, words.end()), std::invalid_argument);
    Engine engine;
    first = words.begin();
    BOOST_CHECK_THROW(engine.seed(first, words.end()), std::invalid_argument);
}

BOOST_AUTO_TEST_CASE_TEMPLATE(test_generate_matches_outputs, Engine, engines)
{
    const std::size_t count = 2 * Engine::state_size + 1;
    Engine engine;
    Engine copy = engine;
    words_type generated(count);

    engine.generate(generated.begin(), generated.end());

    BOOST_TEST(generated == outputs(copy, count),
        boost::test_tools::per_element());
    BOOST_TEST(engine == copy);
}

namespace {

/**
 * @brief Writes all but the last state word of @a engine followed by @a last,
 * each followed by a space as @c operator<< writes them, so that the end of
 * the input does not fail the read.
 */
template<class Engine>
std::string state_with_last_word(const Engine& engine, const std::string& last)
{
    const words_type words = to_words(engine);
    std::ostringstream stream;
    for (std::size_t i = 0; i + 1 != words.size(); ++i) {
        stream << words[i] << ' ';
    }
    stream << last << ' ';
    return stream.str();
}

template<class Engine>
void check_rejected_and_unchanged(const std::string& text)
{
    Engine engine;
    engine.discard(Engine::state_size / 2 + 3);
    const Engine copy = engine;
    std::istringstream stream(text);

    stream >> engine;

    BOOST_TEST(stream.fail());
    BOOST_TEST(engine == copy);
}

} // namespace

BOOST_AUTO_TEST_CASE_TEMPLATE(test_stream_rejects_invalid_last_word, Engine,
    engines)
{
    // A malformed word, a missing word and a word beyond the word size.
    const char* const last_words[] = {"x", "", "4294967296"};
    // The words of a different state, so that a partial read changes the
    // engine.
    const Engine other(seed_value_for_stream_tests);

    for (std::size_t i = 0; i != sizeof(last_words) / sizeof(last_words[0]);
        ++i) {
        BOOST_TEST_CONTEXT("last word \"" << last_words[i] << '"')
        {
            check_rejected_and_unchanged<Engine>(
                state_with_last_word(other, last_words[i]));
        }
    }
}

BOOST_AUTO_TEST_CASE_TEMPLATE(test_stream_reads_state_without_trailing_space,
    Engine, engines)
{
    words_type expected = to_words(Engine(seed_value_for_stream_tests));
    expected.back() = (Engine::max)();
    std::ostringstream text;
    text << expected.front();
    for (std::size_t i = 1; i != expected.size(); ++i) {
        text << ' ' << expected[i];
    }
    Engine engine;
    std::istringstream stream(text.str());

    stream >> engine;

    BOOST_TEST(!stream.fail());
    BOOST_TEST(to_words(engine) == expected, boost::test_tools::per_element());
}
