// Precision Calc - arbitrary precision expression engine
// SPDX-License-Identifier: MIT
#pragma once

#include <memory>
#include <stdexcept>
#include <string>

namespace calc {

// User-facing error (division by zero, domain error, overflow, syntax ...).
class CalcError : public std::exception {
public:
    explicit CalcError(const std::wstring& message);
    const std::wstring& message() const noexcept { return message_; }
    const char* what() const noexcept override;

private:
    std::wstring message_;
    mutable std::string utf8_;
};

// Immutable numeric value: either an exact rational (boost::multiprecision::cpp_int
// numerator / denominator) or a 150-digit decimal approximation (cpp_dec_float).
struct Value {
    struct Impl;
    std::shared_ptr<const Impl> impl;

    Value();  // exact zero
    bool isApprox() const noexcept;
};

// Digit grouping used only for presentation ("display"); calculations and "plain" never change.
enum class DigitGrouping {
    None,   // 1234567.89   (default)
    Three,  // 1 234 567.89
    Four,   // 123 4567.89
};

// Fully formatted evaluation result.
struct EvalResult {
    Value value;
    std::wstring display;   // grouped according to the active grouping, display-ready (no leading "≈")
    std::wstring plain;     // ungrouped, machine/reuse friendly
    std::wstring status;    // Chinese precision badge, e.g. "精确整数 · 158 位"
    bool approx = false;    // irrational / rounded result
    bool scientific = false;// display uses scientific notation
};

class Calculator {
public:
    Calculator();

    void setDegrees(bool degrees) noexcept { degrees_ = degrees; }
    bool degrees() const noexcept { return degrees_; }
    void toggleDegrees() noexcept { degrees_ = !degrees_; }

    // Presentation-only; changing it does not alter stored values or "plain".
    void setGrouping(DigitGrouping grouping) noexcept { grouping_ = grouping; }
    DigitGrouping grouping() const noexcept { return grouping_; }

    bool hasAns() const noexcept { return hasAns_; }
    void setAns(const Value& value);
    Value ans() const;

    // Evaluates an expression.
    //   updateAns = true  -> commits the result as Ans (used by "=")
    //   updateAns = false -> live preview only
    // Throws CalcError on invalid expressions / domain errors / overflow.
    EvalResult evaluate(const std::wstring& input, bool updateAns = true);

    // Formats a value without evaluating an expression.
    EvalResult formatValue(const Value& value) const;

private:
    bool degrees_ = true;
    bool hasAns_ = false;
    Value ans_;
    DigitGrouping grouping_ = DigitGrouping::None;
};

// ----- Small helpers shared with the UI -------------------------------------------------

// Display form of an internal expression: "*" -> " × ", "/" -> " ÷ ", binary "-" -> " − ",
// "ans" -> "Ans". Function tokens such as "sin(" are preserved.
std::wstring prettyExpression(const std::wstring& input);

// Appends the closing parentheses needed to make the expression balanced.
std::wstring balanceParentheses(const std::wstring& input);

// Removes grouping spaces from a display number (not used for expressions).
std::wstring compactNumber(const std::wstring& display);

}  // namespace calc
