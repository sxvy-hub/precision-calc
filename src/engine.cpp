// Precision Calc - arbitrary precision expression engine
// SPDX-License-Identifier: MIT

#include "engine.h"

#include <boost/math/constants/constants.hpp>
#include <boost/math/special_functions/fpclassify.hpp>
#include <boost/math/special_functions/gamma.hpp>
#include <boost/multiprecision/cpp_dec_float.hpp>
#include <boost/multiprecision/cpp_int.hpp>
#include <boost/multiprecision/integer.hpp>

#include <algorithm>
#include <cmath>
#include <cwctype>
#include <iomanip>
#include <limits>
#include <locale>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace calc {
namespace {

using boost::multiprecision::cpp_int;
using BigFloat = boost::multiprecision::number<boost::multiprecision::cpp_dec_float<150>>;

// ---------------------------------------------------------------------------------------
// Limits & constants
// ---------------------------------------------------------------------------------------

constexpr int kFloatDigits = 150;       // working decimal precision
constexpr int kShowDigits = 100;        // significant digits shown for approximate values
constexpr int kMaxExactDigits = 30000;  // exact rationals larger than this switch to scientific
constexpr uint64_t kMaxExactBits = 99660;  // 30,000 decimal digits * log2(10)
constexpr int kMaxExponent10 = 67000000;  // cpp_dec_float exponent range is about +/-67108864

const BigFloat kPi = boost::math::constants::pi<BigFloat>();
const BigFloat kLn10 = log(BigFloat(10));
const BigFloat kSnapEps("1e-110");

// ---------------------------------------------------------------------------------------
// Small utilities
// ---------------------------------------------------------------------------------------

std::wstring widen(const std::string& s) {
    std::wstring w;
    w.reserve(s.size());
    for (unsigned char c : s) w.push_back(static_cast<wchar_t>(c));
    return w;
}

std::wstring groupThousands(long long value) {
    std::wstring raw = std::to_wstring(value < 0 ? -value : value);
    std::wstring out;
    int count = 0;
    for (auto it = raw.rbegin(); it != raw.rend(); ++it) {
        if (count && count % 3 == 0) out.push_back(L',');
        out.push_back(*it);
        ++count;
    }
    if (value < 0) out.push_back(L'-');
    std::reverse(out.begin(), out.end());
    return out;
}

uint64_t bitLen(const cpp_int& value) {
    if (value == 0) return 0;
    return static_cast<uint64_t>(boost::multiprecision::msb(value < 0 ? -value : value)) + 1;
}

cpp_int absInt(cpp_int value) { return value < 0 ? -value : value; }

cpp_int gcdInt(cpp_int a, cpp_int b) {
    a = absInt(a);
    b = absInt(b);
    while (b != 0) {
        cpp_int r = a % b;
        a = b;
        b = r;
    }
    return a;
}

cpp_int powInt(cpp_int base, uint64_t exp) {
    cpp_int result = 1;
    while (exp) {
        if (exp & 1u) result *= base;
        exp >>= 1u;
        if (exp) base *= base;
    }
    return result;
}

cpp_int powSmall(unsigned base, uint64_t exp) { return powInt(cpp_int(base), exp); }

BigFloat absFloat(const BigFloat& x) { return x < 0 ? -x : x; }

bool isFinite(const BigFloat& x) { return boost::math::isfinite(x); }

void guardDecimalExponent(const BigFloat& log10Value) {
    if (!isFinite(log10Value)) {
        throw CalcError(L"结果超出可计算范围（绝对值过大）");
    }
    const BigFloat limit(kMaxExponent10);
    if (log10Value <= limit && log10Value >= -limit) return;

    const bool tooBig = log10Value > 0;
    std::wstring estimate;
    if (absFloat(log10Value) < BigFloat("1e15")) {
        const long long e = floor(absFloat(log10Value)).convert_to<long long>();
        estimate = groupThousands(e);
    }
    if (tooBig) {
        if (!estimate.empty()) {
            throw CalcError(L"结果约为 10^" + estimate +
                            L"，超出可计算范围（指数上限约 ±67,108,864）");
        }
        throw CalcError(L"结果过大，远超可计算范围（指数上限约 ±67,108,864）");
    }
    if (!estimate.empty()) {
        throw CalcError(L"结果约为 10^-" + estimate +
                        L"，低于可表示下限（指数下限约 -67,108,864）");
    }
    throw CalcError(L"结果过小，远低于可表示下限（指数下限约 -67,108,864）");
}

// ---------------------------------------------------------------------------------------
// Numeric core
// ---------------------------------------------------------------------------------------

struct Rational {
    cpp_int n = 0;
    cpp_int d = 1;
};

Rational normalized(cpp_int n, cpp_int d) {
    if (d == 0) throw CalcError(L"除数不能为 0");
    if (n == 0) return {0, 1};
    if (d < 0) {
        n = -n;
        d = -d;
    }
    cpp_int g = gcdInt(n, d);
    if (g != 1) {
        n /= g;
        d /= g;
    }
    return {std::move(n), std::move(d)};
}

BigFloat toFloat(const Rational& q) {
    return BigFloat(q.n) / BigFloat(q.d);
}

}  // namespace

struct Value::Impl {
    bool approx = false;
    Rational q;
    BigFloat f = 0;
};

Value::Value() : impl(std::make_shared<Impl>()) {}

bool Value::isApprox() const noexcept { return impl && impl->approx; }

namespace {

Value makeRational(Rational q) {
    Value v;
    auto impl = std::make_shared<Value::Impl>();
    impl->approx = false;
    impl->q = std::move(q);
    v.impl = std::move(impl);
    return v;
}

Value makeRational(cpp_int n, cpp_int d = 1) { return makeRational(normalized(std::move(n), std::move(d))); }

Value makeFloat(BigFloat f) {
    if (!isFinite(f)) throw CalcError(L"结果超出可计算范围（绝对值过大）");
    if (f == 0) f = 0;  // normalise -0
    Value v;
    auto impl = std::make_shared<Value::Impl>();
    impl->approx = true;
    impl->f = std::move(f);
    v.impl = std::move(impl);
    return v;
}

BigFloat toFloat(const Value& v) { return v.impl->approx ? v.impl->f : toFloat(v.impl->q); }

Value negateValue(const Value& v) {
    if (!v.impl->approx) {
        Rational q = v.impl->q;
        q.n = -q.n;
        return makeRational(std::move(q));
    }
    return makeFloat(-v.impl->f);
}

bool isRationalZero(const Rational& q) { return q.n == 0; }

// ---------------------------------------------------------------------------------------
// Basic arithmetic (exact whenever it fits the exact budget, otherwise 150-digit fallback)
// ---------------------------------------------------------------------------------------

Value addValues(const Value& a, const Value& b) {
    if (!a.impl->approx && !b.impl->approx) {
        const Rational& x = a.impl->q;
        const Rational& y = b.impl->q;
        const uint64_t numBits = std::max(bitLen(x.n) + bitLen(y.d), bitLen(y.n) + bitLen(x.d)) + 1;
        const uint64_t denBits = bitLen(x.d) + bitLen(y.d);
        if (numBits <= kMaxExactBits && denBits <= kMaxExactBits) {
            return makeRational(x.n * y.d + y.n * x.d, x.d * y.d);
        }
    }
    return makeFloat(toFloat(a) + toFloat(b));
}

Value subValues(const Value& a, const Value& b) {
    if (!a.impl->approx && !b.impl->approx) {
        const Rational& x = a.impl->q;
        const Rational& y = b.impl->q;
        const uint64_t numBits = std::max(bitLen(x.n) + bitLen(y.d), bitLen(y.n) + bitLen(x.d)) + 1;
        const uint64_t denBits = bitLen(x.d) + bitLen(y.d);
        if (numBits <= kMaxExactBits && denBits <= kMaxExactBits) {
            return makeRational(x.n * y.d - y.n * x.d, x.d * y.d);
        }
    }
    return makeFloat(toFloat(a) - toFloat(b));
}

Value mulValues(const Value& a, const Value& b) {
    if (!a.impl->approx && !b.impl->approx) {
        const Rational& x = a.impl->q;
        const Rational& y = b.impl->q;
        if (bitLen(x.n) + bitLen(y.n) <= kMaxExactBits && bitLen(x.d) + bitLen(y.d) <= kMaxExactBits) {
            return makeRational(x.n * y.n, x.d * y.d);
        }
    }
    return makeFloat(toFloat(a) * toFloat(b));
}

Value divValues(const Value& a, const Value& b) {
    if (!b.impl->approx && isRationalZero(b.impl->q)) throw CalcError(L"除数不能为 0");
    if (b.impl->approx && b.impl->f == 0) throw CalcError(L"除数不能为 0");
    if (!a.impl->approx && !b.impl->approx) {
        const Rational& x = a.impl->q;
        const Rational& y = b.impl->q;
        if (bitLen(x.n) + bitLen(y.d) <= kMaxExactBits && bitLen(x.d) + bitLen(y.n) <= kMaxExactBits) {
            return makeRational(x.n * y.d, x.d * y.n);
        }
    }
    return makeFloat(toFloat(a) / toFloat(b));
}

// ---------------------------------------------------------------------------------------
// Integer roots and exact powers
// ---------------------------------------------------------------------------------------

// Floor of the n-th root of a >= 0. Newton iteration starting from an upper bound.
cpp_int integerRoot(const cpp_int& a, unsigned n, bool& exact) {
    exact = false;
    if (a == 0) {
        exact = true;
        return 0;
    }
    if (n == 1) {
        exact = true;
        return a;
    }
    if (a == 1) {
        exact = true;
        return 1;
    }
    if (n == 2) {
        cpp_int r = boost::multiprecision::sqrt(a);
        while ((r + 1) * (r + 1) <= a) ++r;
        while (r * r > a) --r;
        exact = (r * r == a);
        return r;
    }

    const uint64_t bits = bitLen(a);
    const uint64_t rootBits = (bits + n - 1) / n;
    cpp_int x = cpp_int(1) << static_cast<unsigned>(rootBits + 1);  // strictly above the root

    for (;;) {
        cpp_int xp = powInt(x, n - 1);
        cpp_int y = ((n - 1) * x + a / xp) / n;
        if (y >= x) break;
        x = std::move(y);
    }
    while (x > 0 && powInt(x, n) > a) --x;
    while (powInt(x + 1, n) <= a) ++x;
    exact = (powInt(x, n) == a);
    return x;
}

// Tries to compute base^exp exactly. Returns false when it would exceed the exact budget.
bool tryExactPower(const Rational& base, const cpp_int& exp, Rational& out) {
    if (exp == 0) {
        out = {1, 1};
        return true;
    }
    if (base.n == 0) {
        if (exp < 0) throw CalcError(L"0 不能作负数次幂（除数不能为 0）");
        out = {0, 1};
        return true;
    }
    if (base.n == 1 && base.d == 1) {
        out = {1, 1};
        return true;
    }
    const cpp_int eAbs = absInt(exp);
    const bool odd = (eAbs % 2) != 0;
    if (base.n == -1 && base.d == 1) {
        out = {odd ? -1 : 1, 1};
        return true;
    }

    // bit length of b^e is about (bitlen(b) - 1) * e + 1 (tighter than bitlen(b) * e).
    const cpp_int needN = cpp_int(bitLen(base.n) - 1) * eAbs + 1;
    const cpp_int needD = cpp_int(bitLen(base.d) - 1) * eAbs + 1;
    if (needN > kMaxExactBits || needD > kMaxExactBits) return false;

    const uint64_t e = eAbs.convert_to<uint64_t>();
    cpp_int pn = powInt(absInt(base.n), e);
    if (base.n < 0 && odd) pn = -pn;
    cpp_int pd = powInt(base.d, e);
    if (exp < 0) {
        if (pn == 0) throw CalcError(L"除数不能为 0");
        out = {pd, pn};
    } else {
        out = {pn, pd};
    }
    return true;
}

// Integer exponent on a floating value (handles negative base and exponent overflow).
Value floatPowerInteger(const BigFloat& baseIn, const cpp_int& exp) {
    if (exp == 0) return makeRational(1, 1);
    if (baseIn == 0) {
        if (exp < 0) throw CalcError(L"0 不能作负数次幂（除数不能为 0）");
        return makeRational(0, 1);
    }
    const bool odd = (absInt(exp) % 2) != 0;
    const bool negResult = baseIn < 0 && odd;
    const BigFloat absBase = absFloat(baseIn);
    if (absBase == 1) return makeFloat(negResult ? BigFloat(-1) : BigFloat(1));

    const BigFloat expF = BigFloat(exp);
    const BigFloat log10Est = expF * log(absBase) / kLn10;
    guardDecimalExponent(log10Est);

    BigFloat res = pow(absBase, expF);
    if (negResult) res = -res;
    return makeFloat(res);
}

Value floatPowerNonInteger(const Value& a, const Value& b) {
    BigFloat base = toFloat(a);
    const BigFloat y = toFloat(b);

    if (y == 0) return makeRational(1, 1);
    if (base == 0) {
        if (y > 0) return makeRational(0, 1);
        throw CalcError(L"0 不能作负数次幂（除数不能为 0）");
    }

    bool resultNeg = false;
    if (base < 0) {
        if (b.impl->approx) {
            // Approximate exponents are only acceptable for negative bases when they
            // are (numerically) integers.
            const BigFloat rounded = floor(y + BigFloat("0.5"));
            if (absFloat(y - rounded) > kSnapEps || absFloat(rounded) > BigFloat("1e12")) {
                throw CalcError(L"负数的非整数次幂在实数范围内无定义");
            }
            return floatPowerInteger(base, rounded.convert_to<cpp_int>());
        }
        const Rational& exponent = b.impl->q;
        if (exponent.d == 1) return floatPowerInteger(base, exponent.n);
        if ((exponent.d % 2) == 0) {
            throw CalcError(L"负数的非整数次幂在实数范围内无定义（结果为复数）");
        }
        resultNeg = ((absInt(exponent.n) % 2) != 0);
        base = -base;
    }

    const BigFloat log10Est = y * log(base) / kLn10;
    guardDecimalExponent(log10Est);

    BigFloat res = pow(base, y);
    if (resultNeg) res = -res;
    return makeFloat(res);
}

Value powerValues(const Value& a, const Value& b) {
    // Integer exponent (the common exact case).
    if (!b.impl->approx && b.impl->q.d == 1) {
        const cpp_int& e = b.impl->q.n;
        if (e == 0) return makeRational(1, 1);
        if (!a.impl->approx) {
            Rational out;
            if (tryExactPower(a.impl->q, e, out)) return makeRational(std::move(out));
            return floatPowerInteger(toFloat(a), e);
        }
        return floatPowerInteger(a.impl->f, e);
    }

    // Rational exponent p/q: try an exact q-th root for small q (sqrt, cbrt, fourth root ...).
    if (!a.impl->approx && !b.impl->approx && b.impl->q.d <= 16 && b.impl->q.d >= 2) {
        const Rational& base = a.impl->q;
        const Rational& exponent = b.impl->q;
        if (base.n != 0 && bitLen(base.n) <= 8000 && bitLen(base.d) <= 8000) {
            const unsigned q = exponent.d.convert_to<unsigned>();
            if (base.n > 0 || (q % 2) == 1) {
                bool exactN = false, exactD = false;
                const cpp_int rn = integerRoot(absInt(base.n), q, exactN);
                const cpp_int rd = integerRoot(base.d, q, exactD);
                if (exactN && exactD) {
                    const bool oddP = (absInt(exponent.n) % 2) != 0;
                    cpp_int rootN = (base.n < 0 && oddP) ? -rn : rn;
                    Rational root{rootN, rd};
                    Rational out;
                    if (tryExactPower(root, exponent.n, out)) return makeRational(std::move(out));
                    return floatPowerInteger(toFloat(makeRational(std::move(root))), exponent.n);
                }
            }
        }
    }

    return floatPowerNonInteger(a, b);
}

// ---------------------------------------------------------------------------------------
// Roots, factorial, trigonometry
// ---------------------------------------------------------------------------------------

Value sqrtValue(const Value& v) {
    if (!v.impl->approx) {
        const Rational& q = v.impl->q;
        if (q.n < 0) throw CalcError(L"负数不能开平方（结果不是实数）");
        bool exactN = false, exactD = false;
        const cpp_int rn = integerRoot(q.n, 2, exactN);
        const cpp_int rd = integerRoot(q.d, 2, exactD);
        if (exactN && exactD) return makeRational(rn, rd);
        return makeFloat(sqrt(toFloat(q)));
    }
    if (v.impl->f < 0) throw CalcError(L"负数不能开平方（结果不是实数）");
    return makeFloat(sqrt(v.impl->f));
}

Value cbrtValue(const Value& v) {
    if (!v.impl->approx) {
        const Rational& q = v.impl->q;
        bool exactN = false, exactD = false;
        const cpp_int rn = integerRoot(absInt(q.n), 3, exactN);
        const cpp_int rd = integerRoot(q.d, 3, exactD);
        if (exactN && exactD) return makeRational(q.n < 0 ? -rn : rn, rd);
        const BigFloat mag = pow(absFloat(toFloat(q)), BigFloat(1) / BigFloat(3));
        return makeFloat(q.n < 0 ? -mag : mag);
    }
    const BigFloat mag = pow(absFloat(v.impl->f), BigFloat(1) / BigFloat(3));
    return makeFloat(v.impl->f < 0 ? -mag : mag);
}

Value factorialValue(const Value& v) {
    if (v.impl->approx) throw CalcError(L"阶乘仅支持非负整数");
    const Rational& q = v.impl->q;
    if (q.d != 1 || q.n < 0) throw CalcError(L"阶乘仅支持非负整数");
    if (q.n <= 1) return makeRational(1, 1);

    const long double nLd = q.n.convert_to<long double>();
    const long double log10n = std::lgammal(nLd + 1.0L) / std::log(10.0L);

    // Small enough: exact integer factorial with cpp_int.
    if (log10n <= static_cast<long double>(kMaxExactDigits) - 0.01L) {
        const uint64_t n = q.n.convert_to<uint64_t>();
        cpp_int result = 1;
        for (uint64_t i = 2; i <= n; ++i) result *= i;
        return makeRational(std::move(result), 1);
    }

    // Larger: 150-digit Stirling/lgamma approximation written in scientific notation.
    if (log10n > static_cast<long double>(kMaxExponent10) - 50.0L) {
        long long e = 0;
        if (std::isfinite(log10n) && std::fabs(log10n) < 9e18L) e = static_cast<long long>(std::floor(log10n));
        throw CalcError(L"阶乘结果约为 10^" + groupThousands(e) +
                        L"，超出可计算范围（指数上限约 ±67,108,864）");
    }
    if (bitLen(q.n) > 63) {
        throw CalcError(L"阶乘参数过大，结果超出可计算范围（指数上限约 ±67,108,864）");
    }
    const uint64_t n = q.n.convert_to<uint64_t>();
    const BigFloat log10f = boost::math::lgamma(BigFloat(n) + 1) / kLn10;
    const long long exponent = floor(log10f).convert_to<long long>();
    const BigFloat mantissa = pow(BigFloat(10), log10f - BigFloat(exponent));
    const BigFloat result = mantissa * pow(BigFloat(10), BigFloat(exponent));
    if (!isFinite(result)) {
        throw CalcError(L"阶乘结果超出可计算范围（指数上限约 ±67,108,864）");
    }
    return makeFloat(result);
}

Value trigValue(wchar_t which, const Value& v, bool degrees) {
    const BigFloat input = toFloat(v);
    BigFloat angle = degrees ? input * kPi / BigFloat(180) : input;

    BigFloat res;
    if (which == L's') {
        res = sin(angle);
    } else if (which == L'c') {
        res = cos(angle);
    } else {
        const BigFloat c = cos(angle);
        if (absFloat(c) < kSnapEps) {
            throw CalcError(L"tan 在该角度无定义（cos = 0）");
        }
        res = sin(angle) / c;
    }

    // Snap values that are mathematically exact (0, +/-1, +/-1/2) to rationals.
    struct Snap {
        const char* text;
        int n;
        int d;
    };
    static const Snap snaps[] = {{"0", 0, 1}, {"1", 1, 1}, {"-1", -1, 1}, {"0.5", 1, 2}, {"-0.5", -1, 2}};
    for (const Snap& s : snaps) {
        if (absFloat(res - BigFloat(s.text)) <= kSnapEps) {
            return makeRational(cpp_int(s.n), cpp_int(s.d));
        }
    }
    return makeFloat(res);
}

// ---------------------------------------------------------------------------------------
// Formatting
// ---------------------------------------------------------------------------------------

size_t groupingSize(DigitGrouping grouping) {
    switch (grouping) {
        case DigitGrouping::Three: return 3;
        case DigitGrouping::Four: return 4;
        case DigitGrouping::None:
        default: return 0;
    }
}

std::wstring groupIntegerDigits(const std::wstring& digits, DigitGrouping grouping) {
    const size_t group = groupingSize(grouping);
    if (group == 0) return digits;
    std::wstring out;
    out.reserve(digits.size() + digits.size() / group);
    const size_t n = digits.size();
    for (size_t i = 0; i < n; ++i) {
        if (i && (n - i) % group == 0) out.push_back(L' ');
        out.push_back(digits[i]);
    }
    return out;
}

std::wstring groupFractionDigits(const std::wstring& digits, DigitGrouping grouping) {
    const size_t group = groupingSize(grouping);
    if (group == 0) return digits;
    std::wstring out;
    out.reserve(digits.size() + digits.size() / group);
    for (size_t i = 0; i < digits.size(); ++i) {
        if (i && i % group == 0) out.push_back(L' ');
        out.push_back(digits[i]);
    }
    return out;
}

std::wstring superscriptInteger(int exponent) {
    std::wstring raw = std::to_wstring(exponent);
    std::wstring out;
    for (wchar_t c : raw) {
        switch (c) {
            case L'0': out.push_back(L'\u2070'); break;
            case L'1': out.push_back(L'\u00B9'); break;
            case L'2': out.push_back(L'\u00B2'); break;
            case L'3': out.push_back(L'\u00B3'); break;
            case L'4': out.push_back(L'\u2074'); break;
            case L'5': out.push_back(L'\u2075'); break;
            case L'6': out.push_back(L'\u2076'); break;
            case L'7': out.push_back(L'\u2077'); break;
            case L'8': out.push_back(L'\u2078'); break;
            case L'9': out.push_back(L'\u2079'); break;
            case L'-': out.push_back(L'\u207B'); break;
            default: out.push_back(c); break;
        }
    }
    return out;
}

int countDigits(const std::wstring& text) {
    int count = 0;
    for (wchar_t c : text) {
        if (c >= L'0' && c <= L'9') ++count;
    }
    return count;
}

// Formats a finite BigFloat. Appends a real ellipsis when the fixed representation is truncated.
void formatFloatCore(const BigFloat& input, bool wantEllipsis, EvalResult& out, DigitGrouping grouping) {
    out = EvalResult{};
    out.approx = true;
    out.scientific = false;

    if (input == 0) {
        out.display = L"0";
        out.plain = L"0";
        out.status = L"近似值 · 结果为 0";
        return;
    }

    const bool negative = input < 0;
    const BigFloat ax = negative ? -input : input;
    std::ostringstream oss;
    oss.imbue(std::locale::classic());
    oss << std::scientific << std::setprecision(kShowDigits - 1) << ax;
    const std::string sci = oss.str();

    const size_t ePos = sci.find('e');
    const std::string mantissa = sci.substr(0, ePos);
    const int exponent = std::stoi(sci.substr(ePos + 1));

    std::string digits;
    digits.reserve(kShowDigits);
    for (char c : mantissa) {
        if (c >= '0' && c <= '9') digits.push_back(c);
    }
    std::string trimmed = digits;
    while (trimmed.size() > 1 && trimmed.back() == '0') trimmed.pop_back();

    const std::wstring signPlain = negative ? L"-" : L"";
    const std::wstring signDisplay = negative ? L"\u2212" : L"";
    const bool useFixed = (exponent >= -7 && exponent <= 16);

    if (useFixed) {
        std::string intPart, fracPart;
        if (exponent >= 0) {
            const size_t take = static_cast<size_t>(exponent) + 1;
            if (digits.size() >= take) {
                intPart = digits.substr(0, take);
                fracPart = digits.substr(take);
            } else {
                intPart = digits + std::string(take - digits.size(), '0');
            }
        } else {
            intPart = "0";
            fracPart = std::string(static_cast<size_t>(-exponent - 1), '0') + digits;
        }
        while (!fracPart.empty() && fracPart.back() == '0') fracPart.pop_back();

        out.plain = signPlain + widen(intPart) + (fracPart.empty() ? L"" : L"." + widen(fracPart));
        std::wstring display = signDisplay + groupIntegerDigits(widen(intPart), grouping);
        if (!fracPart.empty()) display += L"." + groupFractionDigits(widen(fracPart), grouping);
        if (wantEllipsis && !fracPart.empty()) display += L"\u2026";
        out.display = display;
        out.status = L"近似值 · 显示 " + std::to_wstring(trimmed.size()) + L" 位有效数字";
        return;
    }

    const std::string mantOut = trimmed.substr(0, 1) + (trimmed.size() > 1 ? "." + trimmed.substr(1) : "");
    out.plain = signPlain + widen(mantOut) + L"e" + (exponent >= 0 ? L"+" : L"-") +
                std::to_wstring(exponent >= 0 ? exponent : -exponent);
    out.display = signDisplay + widen(mantOut) + L" \u00D7 10" + superscriptInteger(exponent);
    out.scientific = true;
    out.status = L"近似值 · 科学计数 · " + std::to_wstring(trimmed.size()) + L" 位有效数字";
}

void formatRational(const Rational& q, EvalResult& out, DigitGrouping grouping) {
    out = EvalResult{};
    out.approx = false;

    if (q.n == 0) {
        out.display = L"0";
        out.plain = L"0";
        out.status = L"精确整数 · 1 位";
        return;
    }

    if (q.d == 1) {
        const std::wstring raw = widen(q.n.str());
        const bool negative = !raw.empty() && raw[0] == L'-';
        const std::wstring digits = negative ? raw.substr(1) : raw;
        out.plain = raw;
        out.display = (negative ? L"\u2212" : L"") + groupIntegerDigits(digits, grouping);
        out.status = L"精确整数 · " + std::to_wstring(digits.size()) + L" 位";
        return;
    }

    // Terminating decimal? Denominator must be of the form 2^a * 5^b.
    const cpp_int d = q.d;
    const unsigned a = boost::multiprecision::lsb(d);
    cpp_int odd = d >> a;
    unsigned b = 0;
    while ((odd % 5) == 0) {
        odd /= 5;
        ++b;
    }
    const bool terminating = (odd == 1);
    const unsigned k = std::max(a, b);

    if (terminating) {
        const size_t intDigits = widen(absInt(q.n).str()).size();
        const size_t outDigits = std::max<size_t>(intDigits, 1) + k;
        if (outDigits <= static_cast<size_t>(kMaxExactDigits)) {
            cpp_int scaled = absInt(q.n);
            if (k > a) scaled *= powSmall(2, k - a);
            if (k > b) scaled *= powSmall(5, k - b);
            std::wstring digits = widen(scaled.str());
            if (digits.size() <= k) digits = std::wstring(k + 1 - digits.size(), L'0') + digits;
            std::wstring intPart = digits.substr(0, digits.size() - k);
            std::wstring fracPart = digits.substr(digits.size() - k);
            while (!fracPart.empty() && fracPart.back() == L'0') fracPart.pop_back();

            const bool negative = q.n < 0;
            out.plain = (negative ? L"-" : L"") + intPart + (fracPart.empty() ? L"" : L"." + fracPart);
            std::wstring display = (negative ? L"\u2212" : L"") + groupIntegerDigits(intPart, grouping);
            if (!fracPart.empty()) display += L"." + groupFractionDigits(fracPart, grouping);
            out.display = display;
            out.status = L"精确小数 · 共 " + std::to_wstring(countDigits(out.plain)) + L" 位数字";
            return;
        }
    }

    // Repeating decimal or an exact expansion beyond the exact display budget.
    formatFloatCore(toFloat(q), true, out, grouping);
    const std::wstring num = q.n.str().size() <= 22 ? widen(q.n.str()) : L"";
    const std::wstring den = q.d.str().size() <= 22 ? widen(q.d.str()) : L"";
    if (terminating) {
        out.status = L"近似值 · 精确小数超出 30,000 位显示上限";
    } else if (!num.empty() && !den.empty()) {
        out.status = L"近似值 · 精确分数 " + num + L"/" + den;
    } else {
        out.status = L"近似值 · 精确分数（分子分母较长）";
    }
}

EvalResult formatValueImpl(const Value& value, DigitGrouping grouping) {
    EvalResult out;
    if (!value.impl->approx) {
        formatRational(value.impl->q, out, grouping);
    } else {
        formatFloatCore(value.impl->f, true, out, grouping);
        out.status = out.scientific ? L"近似值 · 科学计数 · 100 位精度" : L"近似值 · 100 位有效数字";
    }
    return out;
}

// ---------------------------------------------------------------------------------------
// Parsing numbers
// ---------------------------------------------------------------------------------------

Value floatFromDecimalParts(const cpp_int& num, int fracDigits, long long exp10) {
    if (num == 0) return makeRational(0, 1);
    const BigFloat mant = BigFloat(num) / pow(BigFloat(10), BigFloat(fracDigits));
    BigFloat f = mant;
    if (exp10 != 0) {
        const BigFloat trial = BigFloat(exp10);
        guardDecimalExponent(trial);
        f = mant * pow(BigFloat(10), trial);
    }
    return makeFloat(f);
}

// ---------------------------------------------------------------------------------------
// Recursive descent parser
// ---------------------------------------------------------------------------------------

class Parser {
public:
    Parser(const std::wstring& input, Calculator& owner) : s_(input), owner_(owner) {}

    Value parseAll() {
        skipSpaces();
        if (pos_ >= s_.size()) throw CalcError(L"请输入表达式");
        Value v = parseExpression();
        skipSpaces();
        if (pos_ < s_.size()) {
            if (s_[pos_] == L')') throw CalcError(L"括号不匹配（多了一个右括号）");
            throw CalcError(L"无法识别的符号 “" + std::wstring(1, s_[pos_]) + L"”");
        }
        return v;
    }

private:
    struct DepthGuard {
        int& depth;
        explicit DepthGuard(int& d) : depth(d) {
            if (++depth > 400) {
                --depth;
                throw CalcError(L"表达式嵌套过深");
            }
        }
        ~DepthGuard() { --depth; }
    };

    const std::wstring& s_;
    Calculator& owner_;
    size_t pos_ = 0;
    int depth_ = 0;

    bool atEnd() {
        skipSpaces();
        return pos_ >= s_.size();
    }

    wchar_t peek() {
        skipSpaces();
        return pos_ < s_.size() ? s_[pos_] : L'\0';
    }

    void skipSpaces() {
        while (pos_ < s_.size() && (s_[pos_] == L' ' || s_[pos_] == L'\t' || s_[pos_] == L'\r' || s_[pos_] == L'\n')) {
            ++pos_;
        }
    }

    static bool isDigit(wchar_t c) { return c >= L'0' && c <= L'9'; }
    static bool isAsciiLetter(wchar_t c) { return (c >= L'a' && c <= L'z') || (c >= L'A' && c <= L'Z'); }

    static std::wstring lowerAscii(std::wstring text) {
        for (wchar_t& c : text) {
            if (c >= L'A' && c <= L'Z') c = static_cast<wchar_t>(c - L'A' + L'a');
        }
        return text;
    }

    bool isImplicitStart() {
        skipSpaces();
        if (pos_ >= s_.size()) return false;
        const wchar_t c = s_[pos_];
        return isDigit(c) || c == L'.' || c == L'(' || c == L'\u03C0' || c == L'\u221A' || c == L'\u221B' ||
               isAsciiLetter(c);
    }

    Value parseExpression() {
        DepthGuard guard(depth_);
        return parseAddSub();
    }

    Value parseAddSub() {
        Value left = parseMulDiv();
        for (;;) {
            skipSpaces();
            if (pos_ >= s_.size()) break;
            const wchar_t c = s_[pos_];
            if (c == L'+') {
                ++pos_;
                left = addValues(left, parseMulDiv());
            } else if (c == L'-' || c == L'\u2212') {
                ++pos_;
                left = subValues(left, parseMulDiv());
            } else {
                break;
            }
        }
        return left;
    }

    Value parseMulDiv() {
        Value left = parseUnary();
        for (;;) {
            skipSpaces();
            if (pos_ >= s_.size()) break;
            const wchar_t c = s_[pos_];
            if (c == L'*' || c == L'\u00D7') {
                ++pos_;
                left = mulValues(left, parseUnary());
            } else if (c == L'/' || c == L'\u00F7') {
                ++pos_;
                left = divValues(left, parseUnary());
            } else if (c == L')' || c == L'+' || c == L'-' || c == L'\u2212' || c == L'^' || c == L'!' ||
                       c == L'\u00B2' || c == L'\u00B3') {
                break;
            } else if (isImplicitStart()) {
                left = mulValues(left, parsePower());
            } else {
                break;
            }
        }
        return left;
    }

    Value parseUnary() {
        DepthGuard guard(depth_);
        skipSpaces();
        if (pos_ < s_.size()) {
            const wchar_t c = s_[pos_];
            if (c == L'+') {
                ++pos_;
                return parseUnary();
            }
            if (c == L'-' || c == L'\u2212') {
                ++pos_;
                return negateValue(parseUnary());
            }
        }
        return parsePower();
    }

    Value parsePower() {
        Value base = parsePostfix();
        skipSpaces();
        if (pos_ < s_.size() && s_[pos_] == L'^') {
            ++pos_;
            Value exponent = parseUnary();
            return powerValues(base, exponent);
        }
        return base;
    }

    Value parsePostfix() {
        Value v = parsePrimary();
        for (;;) {
            skipSpaces();
            if (pos_ >= s_.size()) break;
            const wchar_t c = s_[pos_];
            if (c == L'!') {
                ++pos_;
                v = factorialValue(v);
            } else if (c == L'\u00B2') {
                ++pos_;
                v = powerValues(v, makeRational(2, 1));
            } else if (c == L'\u00B3') {
                ++pos_;
                v = powerValues(v, makeRational(3, 1));
            } else {
                break;
            }
        }
        return v;
    }

    // Parses "(" expression ")" where the closing parenthesis may be omitted at end of input.
    Value parseGroup(const wchar_t* what) {
        skipSpaces();
        if (pos_ >= s_.size() || s_[pos_] != L'(') {
            throw CalcError(std::wstring(what) + L" 后需要括号");
        }
        ++pos_;
        if (atEnd()) throw CalcError(L"表达式不完整");
        Value v = parseExpression();
        skipSpaces();
        if (pos_ < s_.size()) {
            if (s_[pos_] == L')') {
                ++pos_;
            } else if (s_[pos_] == L'+' || s_[pos_] == L'-' || s_[pos_] == L'\u2212' || s_[pos_] == L'*' ||
                       s_[pos_] == L'\u00D7' || s_[pos_] == L'/' || s_[pos_] == L'\u00F7' || s_[pos_] == L'^' ||
                       s_[pos_] == L'!' || s_[pos_] == L'\u00B2' || s_[pos_] == L'\u00B3') {
                throw CalcError(L"括号内表达式不完整");
            } else if (s_[pos_] != L')') {
                throw CalcError(L"括号不匹配");
            }
        }
        return v;
    }

    Value parseNumber() {
        const size_t start = pos_;
        bool sawDigit = false;
        while (pos_ < s_.size() && isDigit(s_[pos_])) {
            sawDigit = true;
            ++pos_;
        }
        if (pos_ < s_.size() && s_[pos_] == L'.') {
            ++pos_;
            while (pos_ < s_.size() && isDigit(s_[pos_])) {
                sawDigit = true;
                ++pos_;
            }
        }
        if (!sawDigit) throw CalcError(L"数字格式有误");
        const size_t mantEnd = pos_;

        bool hasExp = false;
        long long exp10 = 0;
        if (pos_ < s_.size() && (s_[pos_] == L'e' || s_[pos_] == L'E')) {
            size_t save = pos_;
            ++pos_;
            bool negExp = false;
            if (pos_ < s_.size() && (s_[pos_] == L'+' || s_[pos_] == L'-')) {
                negExp = s_[pos_] == L'-';
                ++pos_;
            }
            if (pos_ < s_.size() && isDigit(s_[pos_])) {
                hasExp = true;
                while (pos_ < s_.size() && isDigit(s_[pos_])) {
                    if (exp10 < 1000000000LL) exp10 = exp10 * 10 + (s_[pos_] - L'0');
                    ++pos_;
                }
                if (negExp) exp10 = -exp10;
            } else {
                pos_ = save;  // not an exponent: let the caller report the stray letter
            }
        }

        if (hasExp && (exp10 > kMaxExponent10 + 2 || exp10 < -(kMaxExponent10 + 2))) {
            const bool zeroMantissa = (mantEnd == start + 1 && s_[start] == L'0');
            if (!zeroMantissa) {
                if (exp10 > 0) {
                    throw CalcError(L"数值过大：指数 " + groupThousands(exp10) +
                                    L" 超出可表示范围（约 ±67,108,864）");
                }
                throw CalcError(L"数值过小：指数 -" + groupThousands(-exp10) +
                                L" 低于可表示范围（约 ±67,108,864）");
            }
        }

        cpp_int num = 0;
        int fracDigits = 0;
        bool afterDot = false;
        for (size_t i = start; i < mantEnd; ++i) {
            const wchar_t c = s_[i];
            if (c == L'.') {
                afterDot = true;
                continue;
            }
            num *= 10;
            num += static_cast<unsigned>(c - L'0');
            if (afterDot) ++fracDigits;
        }
        if (num == 0) return makeRational(0, 1);

        const long long absExp = exp10 >= 0 ? exp10 : -exp10;
        const size_t mantDigits = widen(num.str()).size();
        const bool exactFits = (mantDigits + static_cast<size_t>(absExp) + static_cast<size_t>(fracDigits) + 2 <=
                                static_cast<size_t>(kMaxExactDigits));
        if (exactFits) {
            cpp_int n = num;
            cpp_int d = powSmall(10, static_cast<uint64_t>(fracDigits));
            if (exp10 > 0) {
                n *= powSmall(10, static_cast<uint64_t>(exp10));
            } else if (exp10 < 0) {
                d *= powSmall(10, static_cast<uint64_t>(-exp10));
            }
            return makeRational(std::move(n), std::move(d));
        }
        return floatFromDecimalParts(num, fracDigits, exp10);
    }

    Value parseIdentifier() {
        const size_t start = pos_;
        while (pos_ < s_.size() && isAsciiLetter(s_[pos_])) ++pos_;
        const std::wstring name = lowerAscii(s_.substr(start, pos_ - start));

        if (name == L"ans") {
            if (!owner_.hasAns()) throw CalcError(L"当前还没有可复用的 Ans 结果");
            return owner_.ans();
        }
        if (name == L"pi") return makeFloat(kPi);
        if (name == L"sin" || name == L"cos" || name == L"tan") {
            const wchar_t which = name[0];
            skipSpaces();
            if (pos_ >= s_.size() || s_[pos_] != L'(') {
                throw CalcError(name + L" 后需要括号");
            }
            Value arg = parseGroup(name.c_str());
            return trigValue(which, arg, owner_.degrees());
        }
        if (name == L"sqrt") {
            Value arg = parseGroup(L"sqrt");
            return sqrtValue(arg);
        }
        if (name == L"cbrt") {
            Value arg = parseGroup(L"cbrt");
            return cbrtValue(arg);
        }
        throw CalcError(L"未知的函数或符号 “" + name + L"”");
    }

    Value parsePrimary() {
        skipSpaces();
        if (pos_ >= s_.size()) throw CalcError(L"表达式不完整");
        const wchar_t c = s_[pos_];

        if (c == L'(') {
            return parseGroup(L"(");
        }
        if (isDigit(c) || c == L'.') {
            return parseNumber();
        }
        if (c == L'\u03C0') {  // pi
            ++pos_;
            return makeFloat(kPi);
        }
        if (c == L'\u221A' || c == L'\u221B') {  // sqrt / cbrt sign
            const bool cube = (c == L'\u221B');
            ++pos_;
            Value arg;
            skipSpaces();
            if (pos_ < s_.size() && s_[pos_] == L'(') {
                arg = parseGroup(cube ? L"∛" : L"√");
            } else {
                arg = parsePower();
            }
            return cube ? cbrtValue(arg) : sqrtValue(arg);
        }
        if (isAsciiLetter(c)) {
            return parseIdentifier();
        }
        if (c == L')') throw CalcError(L"括号不匹配（多了一个右括号）");
        throw CalcError(L"无法识别的符号 “" + std::wstring(1, c) + L"”");
    }
};

}  // namespace

// ---------------------------------------------------------------------------------------
// CalcError / Calculator
// ---------------------------------------------------------------------------------------

CalcError::CalcError(const std::wstring& message) : message_(message) {
    utf8_.reserve(message_.size());
    for (wchar_t c : message_) {
        if (c < 0x80) {
            utf8_.push_back(static_cast<char>(c));
        } else if (c < 0x800) {
            utf8_.push_back(static_cast<char>(0xC0 | (c >> 6)));
            utf8_.push_back(static_cast<char>(0x80 | (c & 0x3F)));
        } else {
            utf8_.push_back(static_cast<char>(0xE0 | (c >> 12)));
            utf8_.push_back(static_cast<char>(0x80 | ((c >> 6) & 0x3F)));
            utf8_.push_back(static_cast<char>(0x80 | (c & 0x3F)));
        }
    }
}

const char* CalcError::what() const noexcept { return utf8_.c_str(); }

Calculator::Calculator() : degrees_(true), hasAns_(false), ans_() {}

void Calculator::setAns(const Value& value) {
    ans_ = value;
    hasAns_ = true;
}

Value Calculator::ans() const { return ans_; }

EvalResult Calculator::formatValue(const Value& value) const { return formatValueImpl(value, grouping_); }

EvalResult Calculator::evaluate(const std::wstring& input, bool updateAns) {
    Parser parser(input, *this);
    Value value = parser.parseAll();
    EvalResult result = formatValueImpl(value, grouping_);
    result.value = value;
    if (updateAns) {
        ans_ = value;
        hasAns_ = true;
    }
    return result;
}

// ---------------------------------------------------------------------------------------
// Display helpers
// ---------------------------------------------------------------------------------------

std::wstring prettyExpression(const std::wstring& input) {
    std::wstring out;
    out.reserve(input.size() + 16);
    bool prevValue = false;

    for (size_t i = 0; i < input.size();) {
        const wchar_t c = input[i];
        if (c == L'a' && input.compare(i, 3, L"ans") == 0) {
            out += L"Ans";
            prevValue = true;
            i += 3;
            continue;
        }
        // Keep scientific-notation exponents such as "1.5e-7" compact inside the literal.
        if ((c == L'e' || c == L'E') && i > 0 && input[i - 1] >= L'0' && input[i - 1] <= L'9') {
            size_t j = i + 1;
            if (j < input.size() && (input[j] == L'+' || input[j] == L'-')) ++j;
            const size_t expDigitsStart = j;
            while (j < input.size() && input[j] >= L'0' && input[j] <= L'9') ++j;
            if (j > expDigitsStart) {
                out.append(input, i, j - i);
                prevValue = true;
                i = j;
                continue;
            }
        }
        // Function names and constants typed from the keyboard: sin, cos, tan, sqrt, cbrt, pi.
        if ((c >= L'a' && c <= L'z') || (c >= L'A' && c <= L'Z')) {
            size_t j = i;
            std::wstring word;
            while (j < input.size() && ((input[j] >= L'a' && input[j] <= L'z') || (input[j] >= L'A' && input[j] <= L'Z'))) {
                wchar_t lc = input[j];
                if (lc >= L'A' && lc <= L'Z') lc = static_cast<wchar_t>(lc - L'A' + L'a');
                word.push_back(lc);
                ++j;
            }
            if (word == L"pi") {
                out += L"\u03C0";
                prevValue = true;
            } else if (word == L"sqrt") {
                out += L"\u221A";
                prevValue = false;
            } else if (word == L"cbrt") {
                out += L"\u221B";
                prevValue = false;
            } else if (word == L"ans") {
                out += L"Ans";
                prevValue = true;
            } else {
                out += word;
                prevValue = false;
            }
            i = j;
            continue;
        }
        switch (c) {
            case L'*':
                out += L" \u00D7 ";
                prevValue = false;
                break;
            case L'/':
                out += L" \u00F7 ";
                prevValue = false;
                break;
            case L'+':
                out += L" + ";
                prevValue = false;
                break;
            case L'-':
                if (prevValue) {
                    out += L" \u2212 ";
                    prevValue = false;
                } else {
                    out += L"\u2212";
                }
                break;
            case L'^':
                out += L"^";
                prevValue = false;
                break;
            case L'(':
                out += L"(";
                prevValue = false;
                break;
            case L')':
                out += L")";
                prevValue = true;
                break;
            case L'\u03C0':  // pi
            case L'\u00B2':
            case L'\u00B3':
            case L'!':
                out += c;
                prevValue = true;
                break;
            case L'\u221A':
            case L'\u221B':
                out += c;
                prevValue = false;
                break;
            case L'.':
                out += c;
                prevValue = true;
                break;
            default:
                if (c >= L'0' && c <= L'9') {
                    out += c;
                    prevValue = true;
                } else {
                    // Function names (sin, cos, tan, sqrt, cbrt) and anything else are copied verbatim.
                    out += c;
                    prevValue = false;
                }
                break;
        }
        ++i;
    }
    return out;
}

std::wstring balanceParentheses(const std::wstring& input) {
    int depth = 0;
    for (wchar_t c : input) {
        if (c == L'(') ++depth;
        else if (c == L')') --depth;
    }
    if (depth > 0) return input + std::wstring(static_cast<size_t>(depth), L')');
    return input;
}

std::wstring compactNumber(const std::wstring& display) {
    std::wstring out;
    out.reserve(display.size());
    for (wchar_t c : display) {
        if (c == L' ' || c == L'\u2026') continue;
        if (c == L'\u2212') out.push_back(L'-');
        else out.push_back(c);
    }
    return out;
}

}  // namespace calc
