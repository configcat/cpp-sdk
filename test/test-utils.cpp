#include <cmath>
#include <tuple>
#include <gtest/gtest.h>
#include "configcat/timeutils.h"
#include "utils.h"

using namespace configcat;
using namespace std;

TEST(UtilsTest, string_format_test_1) {
    auto s = string_format("");

    ASSERT_EQ("", s);
    ASSERT_EQ(0, (int)s[s.length()]);
}

TEST(UtilsTest, string_format_test_2) {
    auto s = string_format("", "x");

    ASSERT_EQ("", s);
    ASSERT_EQ(0, (int)s[s.length()]);
}

TEST(UtilsTest, string_format_test_3) {
    string format(STRING_FORMAT_STACKBUF_MAXSIZE - 1, 'a');
    auto s = string_format(format);

    ASSERT_EQ(format, s);
    ASSERT_EQ(0, (int)s[s.length()]);
}

TEST(UtilsTest, string_format_test_4) {
    string format(STRING_FORMAT_STACKBUF_MAXSIZE, 'a');
    auto s = string_format(format);

    ASSERT_EQ(format, s);
    ASSERT_EQ(0, (int)s[s.length()]);
}

TEST(UtilsTest, string_format_test_5) {
    auto s = string_format("a%sc", "b");

    ASSERT_EQ("abc", s);
    ASSERT_EQ(0, (int)s[s.length()]);
}

TEST(UtilsTest, string_format_test_6) {
    auto s1 = string(STRING_FORMAT_STACKBUF_MAXSIZE, 'a');
    auto s2 = string(STRING_FORMAT_STACKBUF_MAXSIZE, 'b');
    auto s = string_format("%s-%s", s1.c_str(), s2.c_str());

    ASSERT_EQ(s1 + '-' + s2, s);
    ASSERT_EQ(0, (int)s[s.length()]);
}

TEST(UtilsTest, trim_test_1) {
    string s(" \t\r abc \n");
    trim(s);

    ASSERT_EQ("abc", s);
}

TEST(UtilsTest, datetime_to_isostring_test) {
    auto s = datetime_to_isostring(*datetime_from_unixtimeseconds(0));

    ASSERT_EQ(string("1970-01-01T00:00:00.000Z"), s);
}

class number_to_canonical_string_testsuite : public ::testing::TestWithParam<std::tuple<double, std::string>> {
};

TEST_P(number_to_canonical_string_testsuite, numberToCanonicalStringTest) {
    auto [input, expectedOutput] = GetParam();
    auto actualOutput = number_to_canonical_string(input);

    ASSERT_EQ(expectedOutput, actualOutput);
}

INSTANTIATE_TEST_SUITE_P(
    UtilsTest,
    number_to_canonical_string_testsuite,
    ::testing::Values(
        // Zero values
        std::make_tuple(0.0, "0"), // verifies that positive zero is handled consistently
        std::make_tuple(-0.0, "0"), // verifies the sign handling of negative zero (formatted to "-0" by .NET"s built-in conversion)
        // Regular decimals
        std::make_tuple(1.0, "1"),
        std::make_tuple(-1.0, "-1"),
        std::make_tuple(0.1, "0.1"), // verifies the typical non-binary-exact decimal
        std::make_tuple(-0.1, "-0.1"),
        std::make_tuple(0.1 + 0.2, "0.30000000000000004"),
        std::make_tuple(1.5, "1.5"), // verifies simple decimal with a fractional part
        std::make_tuple(3.141592653589793, "3.141592653589793"), // verifies a high-precision constant
        std::make_tuple(0.3000000000000009, "0.3000000000000009"),
        std::make_tuple(0.87090686143883822, "0.8709068614388382"),
        std::make_tuple(0.87090686143883822, "0.8709068614388382"),
        // Integers / large numbers
        std::make_tuple(1e15, "1000000000000000"), // verifies the boundary near the fixed-point / scientific notation switch
        std::make_tuple(1.0e+100, "1e+100"),
        // Small numbers
        std::make_tuple(2.2250738585072014e-308, "2.2250738585072014e-308"), // smallest positive normal double
        std::make_tuple(5e-324, "5e-324"), // smallest positive subnormal double
        std::make_tuple(-1.4681480238887838e-6, "-0.0000014681480238887838"), // produces the longest string possible
        // Scientific-notation boundaries
        std::make_tuple(0.999999999999999e-6, "9.99999999999999e-7"),
        std::make_tuple(-0.999999999999999e-6, "-9.99999999999999e-7"),
        std::make_tuple(0.9999999999999999e-6, "0.000001"),
        std::make_tuple(-0.9999999999999999e-6, "-0.000001"),
        std::make_tuple(0.9999999999999999e21, "999999999999999900000"),
        std::make_tuple(-0.9999999999999999e21, "-999999999999999900000"),
        std::make_tuple(1e21, "1e+21"),
        std::make_tuple(-1e21, "-1e+21"),
        std::make_tuple(123456789012345680000.0, "123456789012345680000"),
        std::make_tuple(1e-7, "1e-7"),
        std::make_tuple(-1.5e-7, "-1.5e-7"),
        std::make_tuple(-0.000001, "-0.000001"),
        std::make_tuple(1.2345e25, "1.2345e+25"),
        std::make_tuple(100.0, "100"),
        std::make_tuple(0.99999999999999999e21, "1e+21"),
        std::make_tuple(-0.99999999999999999e21, "-1e+21"),
        // Rounding edge cases
        std::make_tuple(1.000000000000000056e-01, "0.1"),
        std::make_tuple(-1.000000000000000056e-01, "-0.1"),
        std::make_tuple(1.199999999999999956e+00, "1.2"),
        std::make_tuple(-1.199999999999999956e+00, "-1.2"),
        std::make_tuple(1.229999999999999982e+00, "1.23"),
        std::make_tuple(-1.229999999999999982e+00, "-1.23"),
        std::make_tuple(1.233999999999999986e+00, "1.234"),
        std::make_tuple(-1.233999999999999986e+00, "-1.234"),
        std::make_tuple(1.234499999999999931e+00, "1.2345"),
        std::make_tuple(-1.234499999999999931e+00, "-1.2345"),
        std::make_tuple(1.002000000000000028e+02, "100.2"),
        std::make_tuple(-1.002000000000000028e+02, "-100.2"),
        std::make_tuple(1.030000000000000000e+05, "103000"),
        std::make_tuple(-1.030000000000000000e+05, "-103000"),
        std::make_tuple(1.003001000000000005e+02, "100.3001"),
        std::make_tuple(-1.003001000000000005e+02, "-100.3001"),
        // Extremes
        std::make_tuple(1.7976931348623157e+308, "1.7976931348623157e+308"), // maximum finite value
        std::make_tuple(-1.7976931348623157e+308, "-1.7976931348623157e+308"), // negative maximum finite value
        // Round-trip sensitive values
        std::make_tuple(0.6822871999174, "0.6822871999174"), // classic .NET Framework "R" bug value
        std::make_tuple(2.9802322387695312e-8, "2.9802322387695312e-8"), // 2^-25, .NET 9, early .NET 10 regression value
        // Special values
        std::make_tuple(NAN, "NaN"),
        std::make_tuple(INFINITY, "Infinity"),
        std::make_tuple(-INFINITY, "-Infinity")
    ));

class number_from_string_testsuite : public ::testing::TestWithParam<std::tuple<std::string, std::optional<double>>> {
};

TEST_P(number_from_string_testsuite, number_from_string_test) {
    auto [input, expectedOutput] = GetParam();
    string inputCopy(input);
    auto actualOutput = number_from_string(input);

    ASSERT_EQ(input, inputCopy);
    ASSERT_EQ(expectedOutput.has_value(), actualOutput.has_value());
    if (expectedOutput.has_value()) {
        if (!isnan(*expectedOutput)) {
            ASSERT_EQ(*expectedOutput, *actualOutput);
        }
        else {
            ASSERT_TRUE(isnan(*actualOutput));
        }
    }
}

INSTANTIATE_TEST_SUITE_P(
    UtilsTest,
    number_from_string_testsuite,
    ::testing::Values(
        std::make_tuple("", nullopt),
        std::make_tuple(" ", nullopt),
        std::make_tuple("NaN", NAN),
        std::make_tuple("Infinity", INFINITY),
        std::make_tuple("+Infinity", INFINITY),
        std::make_tuple("-Infinity", -INFINITY),
        std::make_tuple("1", 1),
        std::make_tuple("1 ", 1),
        std::make_tuple(" 1", 1),
        std::make_tuple(" 1 ", 1),
        std::make_tuple("0x1", nullopt),
        std::make_tuple(" 0x1", nullopt),
        std::make_tuple("+0x1", nullopt),
        std::make_tuple("-0x1", nullopt),
        std::make_tuple("1f", nullopt),
        std::make_tuple("1e", nullopt),
        std::make_tuple("0+", nullopt),
        std::make_tuple("0-", nullopt),
        std::make_tuple("2023.11.13", nullopt),
        std::make_tuple("0", 0),
        std::make_tuple("-0", 0),
        std::make_tuple("+0", 0),
        std::make_tuple("1234567890", 1234567890),
        std::make_tuple("1234567890.0", 1234567890),
        std::make_tuple("1234567890e0", 1234567890),
        std::make_tuple(".1234567890", 0.1234567890),
        std::make_tuple("+.1234567890", 0.1234567890),
        std::make_tuple("-.1234567890", -0.1234567890),
        std::make_tuple("+0.123e-3", 0.000123),
        std::make_tuple("-0.123e+3", -123)
    ));

class integer_from_string_testsuite : public ::testing::TestWithParam<std::tuple<std::string, std::optional<long long>>> {
};

TEST_P(integer_from_string_testsuite, integer_from_string_test) {
    auto [input, expectedOutput] = GetParam();
    string inputCopy(input);
    auto actualOutput = integer_from_string(input);

    ASSERT_EQ(input, inputCopy);
    ASSERT_EQ(expectedOutput.has_value(), actualOutput.has_value());
    if (expectedOutput.has_value()) {
        ASSERT_EQ(*expectedOutput, *actualOutput);
    }
}

INSTANTIATE_TEST_SUITE_P(
    UtilsTest,
    integer_from_string_testsuite,
    ::testing::Values(
        std::make_tuple("", nullopt),
        std::make_tuple(" ", nullopt),
        std::make_tuple("NaN", nullopt),
        std::make_tuple("Infinity", nullopt),
        std::make_tuple("1", 1),
        std::make_tuple("1 ", 1),
        std::make_tuple(" 1", 1),
        std::make_tuple(" 1 ", 1),
        std::make_tuple("0x1", nullopt),
        std::make_tuple(" 0x1", nullopt),
        std::make_tuple("+0x1", nullopt),
        std::make_tuple("-0x1", nullopt),
        std::make_tuple("1f", nullopt),
        std::make_tuple("1e", nullopt),
        std::make_tuple("0+", nullopt),
        std::make_tuple("0-", nullopt),
        std::make_tuple("2023.11.13", nullopt),
        std::make_tuple("0", 0),
        std::make_tuple("-0", 0),
        std::make_tuple("+0", 0),
        std::make_tuple("1234567890", 1234567890),
        std::make_tuple("0777", 777)
    ));
