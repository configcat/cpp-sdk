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

const char* const kNaN = "NaN";
const char* const kInfinity = "Infinity";
const char* const kPositiveInfinity = "+Infinity";
const char* const kNegativeInfinity = "-Infinity";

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

    // Worst case
    // - for the scientific form: 1 (sign) + 1 (integer part) + 1 (decimal point) + 16 (fractional part) + 1 ('e') + 1 (exponent sign) + 3 (exponent digits) = 24
    // - for the result: 1 (sign) + 1 (integer part) + 1 (decimal point) + 5 (leading zeros) + 17 (significant digits) = 25
    char buf[25], *const bufEnd = buf + sizeof(buf);
    char* const digits = buf + 1; // leaves room for the sign

    // Format to string using std::to_chars (C++17), which yields the shortest digit sequence that round-trips.
    const auto chars = std::to_chars(digits, bufEnd, std::abs(number), chars_format::scientific);
    if (chars.ec != std::errc{} || chars.ptr <= digits || bufEnd < chars.ptr) return kNaN;
 
    // Find the exponent.
    const char* p = chars.ptr - 1;
    while (*p != 'e') {
        if (p-- <= digits) return kNaN;
    }
    const char* const fractionEnd = p;

    if (++p >= chars.ptr) return kNaN;
    const bool isNegative = *p == '-';
    int exp = 0;
    for (++p; p < chars.ptr; ++p) {
        exp = exp * 10 + (*p - '0');
    }
    if (isNegative)
        exp = -exp;

    int length, n;
    
    if (exp < -6 || 21 <= exp) {
        // Keep scientific notation but strip potential leading zeros from the exponent.

        p = fractionEnd + 2;
        const char *const expDigits = p, *last = chars.ptr - 1;
        while (p < last && *p == '0') ++p;
        n = chars.ptr - p;
        memmove((void*)expDigits, p, n);
        length = (int)(expDigits + n - digits);
    } else {
        // Reformat scientific notation to fixed-point.

        // Remove decimal point (if any).
        p = digits + 1;
        int numDigits = 1; // number of significant digits
        if (*p == '.') {
            if (++p >= fractionEnd) return kNaN;
            numDigits += (int)(fractionEnd - p);
            memmove(digits + 1, p, numDigits - 1);
        }

        // Build the result.
        const int scale = exp + 1;
        if (numDigits <= scale) {
            p = digits + numDigits, n = scale - numDigits;
            if (p + n > bufEnd) return kNaN;
            memset((void*)p, '0', n);
            length = scale;
        } else if (scale <= 0) {
            p = digits + 2 - scale, n = numDigits;
            if (p + n > bufEnd) return kNaN;
            memmove((void*)p, digits, n);
            digits[0] = '0',
            digits[1] = '.';
            p = digits + 2, n = -scale;
            if (p + n > bufEnd) return kNaN;
            memset((void*)p, '0', n);
            length = numDigits + 2 - scale;
        } else {
            p = digits + scale + 1, n = numDigits - scale;
            if (n < 0 || p + n > bufEnd) return kNaN;
            memmove((void*)p, digits + scale, n);
            digits[scale] = '.';
            length = numDigits + 1;
        }
    }

    char* start = digits;
    if (number < 0) {
        *--start = '-';
        ++length;
    }

    return string(start, length);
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
