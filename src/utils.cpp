#include <array>
#include <cmath>
#include <charconv>
#include <cstring>

#include "utils.h"

#ifndef CONFIGCAT_EXTERNAL_SHA_ENABLED
#include <hash-library/sha1.h>
#include <hash-library/sha256.h>
#endif // CONFIGCAT_EXTERNAL_SHA_ENABLED

using namespace std;

namespace configcat {

static constexpr char kNaN[] = "NaN";
static constexpr char kInfinity[] = "Infinity";
static constexpr char kPositiveInfinity[] = "+Infinity";
static constexpr char kNegativeInfinity[] = "-Infinity";

std::optional<double> datetime_to_unixtimeseconds(const std::chrono::system_clock::time_point& tp) {
    long long millisecondsSinceEpoch = tp.time_since_epoch() / std::chrono::milliseconds(1);
    auto timestamp = millisecondsSinceEpoch / 1000.0;

    // Allow values only between 0001-01-01T00:00:00.000Z and 9999-12-31T23:59:59.999
    return timestamp < -62135596800 || 253402300800 <= timestamp ? nullopt : optional<double>(timestamp);
}

std::optional<std::chrono::system_clock::time_point> datetime_from_unixtimeseconds(double timestamp) {
    // Allow values only between 0001-01-01T00:00:00.000Z and 9999-12-31T23:59:59.999
    if (timestamp < -62135596800 || 253402300800 <= timestamp) {
        return nullopt;
    }

    auto durationSinceEpoch = std::chrono::seconds(static_cast<long long>(timestamp)) +
                              std::chrono::milliseconds(static_cast<long long>((timestamp - static_cast<long long>(timestamp)) * 1000));

    return chrono::system_clock::time_point{ durationSinceEpoch };
}


std::string number_to_canonical_string(double number) {
    if (number == 0) {
        return "0";
    }
    if (isnan(number)) {
        return kNaN;
    }
    if (isinf(number)) {
        return number > 0 ? kInfinity : kNegativeInfinity;
    }

    // The buffer is used to format the value to a string and reformat it in place, so it needs to be big enough
    // for both operations. Worst case:
    // - scientific form: 1 (sign) + 1 (integer part) + 1 (decimal point) + 16 (fractional part) + 1 ('e') + 1 (exponent sign) + 3 (exponent digits) = 24
    // - result: 1 (sign) + 1 (integer part) + 1 (decimal point) + 5 (leading zeros) + 17 (significant digits) = 25
    constexpr size_t scientificMaxLength = 24;
    constexpr size_t resultMaxLength = scientificMaxLength + 1;
    std::array<char, resultMaxLength> buf;
    constexpr size_t digitsStart = 1; // leaves room for the sign at index 0

    // Format to string using std::to_chars (C++17), which yields the shortest digit sequence that round-trips.
    const auto chars = std::to_chars(buf.data() + digitsStart, buf.data() + scientificMaxLength, std::abs(number), chars_format::scientific);
    if (chars.ec != std::errc{}) return kNaN;
    const auto end = static_cast<size_t>(chars.ptr - buf.data());
    if (end <= digitsStart || scientificMaxLength < end) return kNaN;

    // Find the exponent.
    auto index = end - 1;
    while (buf[index] != 'e') {
        if (index-- <= digitsStart) return kNaN;
    }
    const auto fractionEnd = index;

    if (++index >= end) return kNaN;
    const auto isNegative = buf[index] == '-';
    size_t expDigitsStart = 1;
    if (isNegative || buf[index] == '+') ++index, ++expDigitsStart;
    int exp = 0;
    for (; index < end; ++index) {
        exp = exp * 10 + (buf[index] - '0');
    }
    if (isNegative)
        exp = -exp;

    size_t length;

    if (exp < -6 || 21 <= exp) {
        // Keep scientific notation but strip potential leading zeros from the exponent.

        index = fractionEnd + expDigitsStart;
        const auto expDigits = index, last = end - 1;
        while (index < last && buf[index] == '0') ++index;
        if (index >= buf.size()) return kNaN; // to keep the compiler happy
        const auto n = end - index;
        memmove(&buf[expDigits], &buf[index], n);
        length = expDigits + n - digitsStart;
    } else {
        // Reformat scientific notation to fixed-point.

        // Remove decimal point (if any).
        index = digitsStart + 1;
        size_t numDigits = 1; // number of significant digits
        if (buf[index] == '.') {
            if (++index >= fractionEnd) return kNaN;
            numDigits += fractionEnd - index;
            memmove(&buf[digitsStart + 1], &buf[index], numDigits - 1);
        }

        // Build the result.
        const auto scale = exp + 1;
        if (static_cast<int>(numDigits) <= scale) {
            const auto resultEnd = digitsStart + scale;
            if (buf.size() < resultEnd) return kNaN;
            memset(&buf[digitsStart + numDigits], '0', scale - numDigits);
            length = scale;
        } else if (scale <= 0) {
            const auto dst = digitsStart + 2 - scale;
            if (buf.size() < dst + numDigits) return kNaN;
            memmove(&buf[dst], &buf[digitsStart], numDigits);
            buf[digitsStart] = '0';
            buf[digitsStart + 1] = '.';
            memset(&buf[digitsStart + 2], '0', -scale);
            length = numDigits + 2 - scale;
        } else {
            const auto dst = digitsStart + scale;
            if (buf.size() < digitsStart + numDigits + 1) return kNaN;
            memmove(&buf[dst + 1], &buf[dst], numDigits - scale);
            buf[dst] = '.';
            length = numDigits + 1;
        }
    }

    auto start = digitsStart;
    if (number < 0) {
        buf[--start] = '-';
        ++length;
    }

    return string(buf.data() + start, length);
}

std::optional<double> number_from_string(const std::string& str) {
    if (str.empty()) return nullopt;

    auto strPtr = const_cast<string*>(&str);

    // Make a copy of str only if necessary.
    string strCopy;
    if (isspace(str[0]) || isspace(str[str.size() - 1])) {
        strCopy = string(str);
        trim(strCopy);
        if (strCopy.empty()) return nullopt;
        strPtr = &strCopy;
    }

    if (*strPtr == kNaN) return numeric_limits<double>::quiet_NaN();
    else if (*strPtr == kInfinity || *strPtr == kPositiveInfinity) return numeric_limits<double>::infinity();
    else if (*strPtr == kNegativeInfinity) return -numeric_limits<double>::infinity();

    // Accept ',' as decimal separator.
    if (strPtr->find(',') != string::npos) {
        if (strPtr == &str) {
            strCopy = string(str);
            strPtr = &strCopy;
        }

        replace(strPtr->begin(), strPtr->end(), ',', '.');
    }

    // Reject hex numbers and other forms of INF, NAN, etc. that are accepted by std::stod.
    size_t index = 0;
    auto ch = (*strPtr)[index];
    if (ch == '+' || ch == '-') {
        ++index;
        if (index >= strPtr->size()) return nullopt;
        ch = (*strPtr)[index];
    }

    if (isdigit(ch)) {
        ++index;
        if (index < strPtr->size() && !isdigit(ch = (*strPtr)[index]) && ch != '.' && ch != 'e' && ch != 'E') return std::nullopt;
    }
    else if (ch != '.') return nullopt;

    size_t charsProcessed;
    double value;
    try { value = stod(*strPtr, &charsProcessed); }
    catch (const invalid_argument&) { return nullopt; }

    // Reject strings which contain invalid characters after the number.
    if (charsProcessed != strPtr->size()) {
        return nullopt;
    }

    return value;
}

std::optional<long long> integer_from_string(const std::string& str) {
    if (str.empty()) return nullopt;

    auto strPtr = const_cast<string*>(&str);

    // Make a copy of str only if necessary.
    string strCopy;
    if (isspace(str[0]) || isspace(str[str.size() - 1])) {
        strCopy = string(str);
        trim(strCopy);
        if (strCopy.empty()) {
            return nullopt;
        }
        strPtr = &strCopy;
    }

    size_t charsProcessed;
    long long value;
    try { value = stoll(*strPtr, &charsProcessed); }
    catch (const invalid_argument&) { return nullopt; }

    // Reject strings which contain invalid characters after the number.
    if (charsProcessed != strPtr->size()) {
        return nullopt;
    }

    return value;
}

#ifndef CONFIGCAT_EXTERNAL_SHA_ENABLED
SHA1 sha1Calculator;
SHA256 sha256Calculator;

std::string sha1(const std::string& input) {
    return sha1Calculator(input);
}

std::string sha256(const std::string& input) {
    return sha256Calculator(input);
}
#endif // CONFIGCAT_EXTERNAL_SHA_ENABLED


} // namespace configcat
