// Precision Calc - engine regression tests
#include "../src/engine.h"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <iostream>
#include <string>

using namespace calc;

static int g_failed = 0;
static int g_passed = 0;

static std::string toUtf8(const std::wstring& w) {
    if (w.empty()) return {};
    int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    std::string s(n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), &s[0], n, nullptr, nullptr);
    return s;
}

static void fail(const std::string& name, const std::string& detail) {
    ++g_failed;
    std::cout << "  [FAIL] " << name << " : " << detail << "\n";
}

static void check(const std::string& name, bool ok, const std::string& detail = {}) {
    if (ok) ++g_passed;
    else fail(name, detail);
}

static EvalResult eval(Calculator& c, const std::wstring& input, bool updateAns = true) {
    return c.evaluate(input, updateAns);
}

static void expect(const std::string& name, const std::wstring& input, const std::wstring& display) {
    Calculator c;
    try {
        EvalResult r = c.evaluate(input, true);
        if (r.display == display) {
            ++g_passed;
        } else {
            fail(name, "input=[" + toUtf8(input) + "] expected [" + toUtf8(display) + "] got [" + toUtf8(r.display) +
                           "] plain=[" + toUtf8(r.plain) + "] status=[" + toUtf8(r.status) + "]");
        }
    } catch (const CalcError& e) {
        fail(name, "input=[" + toUtf8(input) + "] unexpected CalcError: " + toUtf8(e.message()));
    }
}

static void expectError(const std::string& name, const std::wstring& input, const std::wstring& contains,
                        bool degrees = true) {
    Calculator c;
    c.setDegrees(degrees);
    try {
        EvalResult r = c.evaluate(input, true);
        fail(name, "input=[" + toUtf8(input) + "] expected error containing [" + toUtf8(contains) + "] got [" +
                       toUtf8(r.display) + "]");
    } catch (const CalcError& e) {
        if (e.message().find(contains) != std::wstring::npos) ++g_passed;
        else fail(name, "input=[" + toUtf8(input) + "] error [" + toUtf8(e.message()) + "] missing [" + toUtf8(contains) + "]");
    }
}

int main() {
    SetConsoleOutputCP(CP_UTF8);
    std::cout << "Precision Calc engine tests\n";

    // ---- basic arithmetic / precedence / parentheses / decimals / negatives ----
    expect("add", L"1+2", L"3");
    expect("precedence", L"1+2*3", L"7");
    expect("parentheses", L"(1+2)*3", L"9");
    expect("unary minus", L"-3+5", L"2");
    expect("unary times negative", L"2*-3", L"\u22126");
    expect("double minus", L"2--3", L"5");
    expect("decimal exact", L"0.1+0.2", L"0.3");
    expect("decimal multiply", L"1.25*0.8", L"1");
    expect("division terminating", L"1\u00F78", L"0.125");
    expect("division by 1000", L"5/1000", L"0.005");
    expect("negative product", L"(-2)*(-3)", L"6");
    expect("whitespace", L"  7 * ( 1 + 2 ) ", L"21");
    expect("exact thirds sum", L"1/3+1/3+1/3", L"1");
    expect("exact sevenths sum", L"1/7+6/7", L"1");
    expect("no grouping by default", L"123456789*1000000", L"123456789000000");
    expect("decimal formatting", L"1/40", L"0.025");
    expect("small exact decimal", L"1/1024", L"0.0009765625");

    // ---- implicit multiplication / auto-closing ----
    expect("implicit bracket", L"2(3+4)", L"14");
    expect("implicit two brackets", L"(2+3)(4+5)", L"45");
    expect("implicit function", L"2sin(30)", L"1");
    expect("auto close paren", L"2*(3+4", L"14");
    expect("auto close function", L"sin(30", L"0.5");
    expect("unicode multiply divide", L"6\u00D77\u00F72", L"21");
    expect("unicode minus", L"5\u22123", L"2");
    expect("unicode sqrt", L"\u221A(81)", L"9");

    // ---- powers and roots ----
    expect("square", L"12\u00B2", L"144");
    expect("cube", L"5\u00B3", L"125");
    expect("square negative", L"(-4)\u00B2", L"16");
    expect("power right assoc", L"2^3^2", L"512");
    expect("negative base power", L"(-2)^10", L"1024");
    expect("negative exponent", L"2^-3", L"0.125");
    expect("unary precedence", L"-2^2", L"\u22124");
    expect("factorial precedence", L"2^3!", L"64");
    expect("sqrt perfect", L"\u221A(144)", L"12");
    expect("sqrt zero", L"\u221A(0)", L"0");
    {
        Calculator c;
        EvalResult r = eval(c, L"\u221A(4/9)");
        check("sqrt rational 4/9", r.approx && r.display.rfind(L"0.666666666666", 0) == 0 && r.status == L"近似值 · 精确分数 2/3",
              toUtf8(r.display.substr(0, 30)) + " | " + toUtf8(r.status));
    }
    expect("cbrt perfect", L"\u221B(27)", L"3");
    expect("cbrt negative", L"\u221B(-8)", L"\u22122");
    expect("cbrt rational", L"\u221B(8/125)", L"0.4");
    expect("fractional power half", L"4^0.5", L"2");
    expect("fractional power third", L"8^(1/3)", L"2");
    expect("fractional power negative base", L"(-8)^(1/3)", L"\u22122");
    expect("fractional power three quarters", L"16^(3/4)", L"8");
    expect("reciprocal", L"1/(2+3)", L"0.2");
    expectError("sqrt negative", L"\u221A(-4)", L"负数不能开平方");
    expectError("negative base fractional", L"(-4)^0.5", L"无定义");
    expectError("zero to negative power", L"0^-1", L"除数不能为 0");

    // ---- factorial ----
    expect("0!", L"0!", L"1");
    expect("5!", L"5!", L"120");
    expect("double factorial", L"3!!", L"720");
    expect("20!", L"20!", L"2432902008176640000");
    expect("factorial of division", L"(10/2)!", L"120");
    expectError("negative factorial", L"(-1)!", L"阶乘仅支持非负整数");
    expectError("fraction factorial", L"2.5!", L"阶乘仅支持非负整数");
    {
        Calculator c;
        EvalResult r = eval(c, L"100!");
        check("100! length", r.plain.size() == 158 && r.status == L"精确整数 · 158 位",
              "len=" + std::to_string(r.plain.size()) + " status=" + toUtf8(r.status));
        check("100! prefix/suffix", r.plain.rfind(L"93326215443944152681699238856266700490715968264381621468592963895217599993229915608941463976156518286253697920827223758251185210916864", 0) == 0 &&
                                         r.plain.size() >= 24 && r.plain.substr(r.plain.size() - 24) == L"000000000000000000000000",
              "plain=" + toUtf8(r.plain.substr(0, 30)) + "...");
        EvalResult r2 = eval(c, L"1000!");
        check("1000! digits", r2.plain.size() == 2568 && r2.status == L"精确整数 · 2568 位",
              "len=" + std::to_string(r2.plain.size()) + " status=" + toUtf8(r2.status));
        EvalResult r3 = eval(c, L"5000!");
        check("5000! digits", r3.plain.size() == 16326, "len=" + std::to_string(r3.plain.size()));
    }

    // ---- trigonometry (DEG default) ----
    expect("sin30", L"sin(30)", L"0.5");
    expect("cos60", L"cos(60)", L"0.5");
    expect("tan45", L"tan(45)", L"1");
    expect("sin90", L"sin(90)", L"1");
    expect("cos180", L"cos(180)", L"\u22121");
    expect("sin180", L"sin(180)", L"0");
    expect("tan0", L"tan(0)", L"0");
    expect("trig sum", L"sin(30)+cos(60)", L"1");
    expectError("tan90 undefined", L"tan(90)", L"tan 在该角度无定义");
    expectError("tan270 undefined", L"tan(270)", L"tan 在该角度无定义");
    {
        Calculator c;
        c.setDegrees(false);
        EvalResult r = eval(c, L"sin(\u03C0)");
        check("sin(pi) rad = 0", r.display == L"0", toUtf8(r.display));
        r = eval(c, L"cos(\u03C0)");
        check("cos(pi) rad = -1", r.display == L"\u22121", toUtf8(r.display));
        r = eval(c, L"sin(\u03C0/2)");
        check("sin(pi/2) rad = 1", r.display == L"1", toUtf8(r.display));
        bool threw = false;
        try { eval(c, L"tan(\u03C0/2)"); } catch (const CalcError&) { threw = true; }
        check("tan(pi/2) rad undefined", threw);
        r = eval(c, L"sin(1)");
        check("sin(1 rad) approx", r.approx && r.display.rfind(L"0.841470984", 0) == 0, toUtf8(r.display.substr(0, 24)));
    }

    // ---- repeating decimals & approximation badges ----
    {
        Calculator c;
        EvalResult r = eval(c, L"1/3");
        check("1/3 approx flag", r.approx, "");
        check("1/3 status fraction", r.status == L"近似值 · 精确分数 1/3", toUtf8(r.status));
        check("1/3 display long", r.display.rfind(L"0.333333333333", 0) == 0 && r.display.size() > 100,
              toUtf8(r.display.substr(0, 40)));
        check("1/3 plain parse-friendly", r.plain.rfind(L"0.3333333333", 0) == 0, toUtf8(r.plain.substr(0, 20)));
        EvalResult r2 = eval(c, L"1/3", false);
        check("preview does not commit ans", c.hasAns(), "");
        Calculator c2;
        c2.evaluate(L"1/3", false);
        check("preview-only leaves ans unset", !c2.hasAns(), "");
    }
    {
        Calculator c;
        EvalResult r = eval(c, L"\u221A(2)");
        check("sqrt2 approx", r.approx && r.display.rfind(L"1.414213562373095", 0) == 0, toUtf8(r.display.substr(0, 40)));
        check("sqrt2 plain", r.plain.rfind(L"1.414213562373095", 0) == 0, toUtf8(r.plain.substr(0, 30)));
        EvalResult r2 = eval(c, L"\u221B(2)");
        check("cbrt2 approx", r2.approx && r2.display.rfind(L"1.259921049894873", 0) == 0, toUtf8(r2.display.substr(0, 40)));
    }

    // ---- huge exact integers and fallback scientific ----
    {
        Calculator c;
        EvalResult r = eval(c, L"2^100");
        check("2^100 exact", r.display == L"1267650600228229401496703205376" && !r.approx, toUtf8(r.display));
        EvalResult r2 = eval(c, L"2^1000");
        check("2^1000 digits", r2.plain.size() == 302 && r2.status == L"精确整数 · 302 位", toUtf8(r2.status));
        EvalResult r3 = eval(c, L"2^90000");
        check("2^90000 exact 27093 digits", !r3.approx && r3.plain.size() == 27093, "len=" + std::to_string(r3.plain.size()) + " approx=" + std::to_string(r3.approx) + " status=" + toUtf8(r3.status));
        EvalResult r4 = eval(c, L"2^100000");
        check("2^100000 fallback scientific", r4.approx && r4.scientific && r4.display.find(L" \u00D7 10") != std::wstring::npos,
              toUtf8(r4.display.substr(0, 50)));
        check("2^100000 scientific prefix", r4.display.rfind(L"9.9900", 0) == 0, toUtf8(r4.display.substr(0, 40)));
        EvalResult r5 = eval(c, L"10^1000000");
        check("10^1000000 display", r5.display == L"1 \u00D7 10\u00B9\u2070\u2070\u2070\u2070\u2070\u2070", toUtf8(r5.display));
        check("10^1000000 plain", r5.plain == L"1e+1000000", toUtf8(r5.plain));
        check("10^1000000 status", r5.status.find(L"1000000") != std::wstring::npos || r5.status.find(L"科学计数") != std::wstring::npos, toUtf8(r5.status));
    }
    {
        Calculator c;
        EvalResult r = eval(c, L"1000000!");
        check("1000000! approx scientific", r.approx && r.scientific && r.display.find(L" \u00D7 10") != std::wstring::npos,
              toUtf8(r.display.substr(0, 60)) + " status=" + toUtf8(r.status));
        check("1000000! approximate value", r.display.rfind(L"8.2639", 0) == 0, toUtf8(r.display.substr(0, 30)));
        bool overflowThrew = false;
        try {
            eval(c, L"1000000000000!");
        } catch (const CalcError& e) {
            overflowThrew = e.message().find(L"超出可计算范围") != std::wstring::npos;
        }
        check("1e12! overflow message", overflowThrew, "");
        bool powOverflowThrew = false;
        try {
            eval(c, L"9^9^9");
        } catch (const CalcError& e) {
            powOverflowThrew = e.message().find(L"369,693") != std::wstring::npos;
            std::cout << "  info: 9^9^9 -> " << toUtf8(e.message()) << "\n";
        }
        check("9^9^9 overflow with estimate", powOverflowThrew, "");
    }

    // ---- raw keyboard-style function names and pretty printing ----
    expect("raw sqrt name", L"sqrt(16)", L"4");
    expect("raw cbrt name", L"cbrt(27)", L"3");
    expect("raw implicit sqrt", L"2sqrt(9)", L"6");
    expect("factorial then square", L"5!\u00B2", L"14400");
    check("pretty function names", prettyExpression(L"sin(30)+sqrt(16)") == L"sin(30) + \u221A(16)",
          toUtf8(prettyExpression(L"sin(30)+sqrt(16)")));
    check("pretty pi", prettyExpression(L"2*pi+1") == L"2 \u00D7 \u03C0 + 1", toUtf8(prettyExpression(L"2*pi+1")));
    check("pretty sci literal", prettyExpression(L"1.5e-10*2") == L"1.5e-10 \u00D7 2",
          toUtf8(prettyExpression(L"1.5e-10*2")));
    check("balance parens", balanceParentheses(L"sin(30") == L"sin(30)", toUtf8(balanceParentheses(L"sin(30")));

    // ---- more huge / fallback cases ----
    {
        Calculator c;
        EvalResult r = eval(c, L"2pi");
        check("2pi approx value", r.approx && r.display.rfind(L"6.283185307", 0) == 0, toUtf8(r.display.substr(0, 30)));
        EvalResult r2 = eval(c, L"2^0.5");
        check("2^0.5 approx", r2.approx && r2.display.rfind(L"1.414213562373095", 0) == 0, toUtf8(r2.display.substr(0, 30)));
        EvalResult r3 = eval(c, L"(-2)^(1/3)");
        check("(-2)^(1/3) approx negative", r3.approx && r3.display.rfind(L"\u22121.259921049", 0) == 0, toUtf8(r3.display.substr(0, 30)));
        EvalResult r4 = eval(c, L"(10^20000)*(10^20000)");
        check("huge product fallback", r4.approx && r4.scientific && r4.display == L"1 \u00D7 10\u2074\u2070\u2070\u2070\u2070",
              toUtf8(r4.display.substr(0, 40)) + " sci=" + std::to_string(r4.scientific) + " approx=" + std::to_string(r4.approx));
        EvalResult r5 = eval(c, L"1/0.000000000000000000000000000001");
        check("divide by tiny exact", !r5.approx && r5.plain == L"1000000000000000000000000000000", toUtf8(r5.plain));
        EvalResult r6 = eval(c, L"1e50000");
        check("1e50000 fallback", r6.approx && r6.scientific && r6.plain == L"1e+50000", toUtf8(r6.display.substr(0, 30)) + " plain=" + toUtf8(r6.plain));
        EvalResult r7 = eval(c, L"1e-50000");
        check("1e-50000 fallback", r7.approx && r7.scientific && r7.plain == L"1e-50000", toUtf8(r7.display.substr(0, 30)) + " plain=" + toUtf8(r7.plain));
        EvalResult r8 = eval(c, L"50000!");
        check("50000! approx scientific", r8.approx && r8.scientific && r8.display.find(L" \u00D7 10") != std::wstring::npos,
              toUtf8(r8.display.substr(0, 30)) + " status=" + toUtf8(r8.status));
        bool literalOverflow = false;
        try {
            eval(c, L"1e999999999");
        } catch (const CalcError& e) {
            literalOverflow = e.message().find(L"超出可表示范围") != std::wstring::npos;
        }
        check("1e999999999 literal overflow", literalOverflow, "");
        bool literalUnderflow = false;
        try {
            eval(c, L"1e-999999999");
        } catch (const CalcError& e) {
            literalUnderflow = e.message().find(L"低于可表示范围") != std::wstring::npos;
        }
        check("1e-999999999 literal underflow", literalUnderflow, "");
    }

    // ---- digit grouping: default none, three-digit, four-digit ----
    {
        Calculator c;
        check("default grouping is none", c.grouping() == DigitGrouping::None, "default must be ungrouped");
        EvalResult r = eval(c, L"123456789*1000000");
        check("default grouping integer display", r.display == L"123456789000000" && r.plain == L"123456789000000", toUtf8(r.display));
        r = eval(c, L"1234567.89+0");
        check("default grouping decimal display", r.display == L"1234567.89", toUtf8(r.display));

        c.setGrouping(DigitGrouping::Three);
        check("three grouping flag", c.grouping() == DigitGrouping::Three, "");
        r = eval(c, L"123456789*1000000");
        check("three-digit integer grouping", r.display == L"123 456 789 000 000" && r.plain == L"123456789000000", toUtf8(r.display));
        r = eval(c, L"1/1024");
        check("three-digit fraction grouping", r.display == L"0.000 976 562 5", toUtf8(r.display));
        r = eval(c, L"1234567.89+0");
        check("three-digit decimal grouping", r.display == L"1 234 567.89", toUtf8(r.display));
        r = eval(c, L"1/3");
        check("three-digit repeating decimal", r.approx && r.display.rfind(L"0.333 333 333", 0) == 0 && r.status == L"近似值 · 精确分数 1/3",
              toUtf8(r.display.substr(0, 30)) + " | " + toUtf8(r.status));

        c.setGrouping(DigitGrouping::Four);
        check("four grouping flag", c.grouping() == DigitGrouping::Four, "");
        r = eval(c, L"123456789*1000000");
        check("four-digit integer grouping", r.display == L"1234 5678 9000 0000" && r.plain == L"123456789000000", toUtf8(r.display));
        r = eval(c, L"1234567.89+0");
        check("four-digit decimal grouping", r.display == L"123 4567.89", toUtf8(r.display));
        r = eval(c, L"1024");
        check("four-digit short integer unchanged", r.display == L"1024", toUtf8(r.display));
        r = eval(c, L"12345678/1000000");
        check("four-digit small fraction", r.display == L"12.3456 78", toUtf8(r.display));
        r = eval(c, L"123456789/1000000000");
        check("four-digit long fraction grouping", r.display == L"0.1234 5678 9", toUtf8(r.display));

        // Scientific notation and precision metadata must not depend on grouping.
        r = eval(c, L"1000000!");
        check("scientific display independent of grouping", r.approx && r.display.rfind(L"8.2639", 0) == 0 && r.display.find(L" \u00D7 10") != std::wstring::npos,
              toUtf8(r.display.substr(0, 40)));
        r = eval(c, L"sqrt(2)");
        check("approx status preserved under grouping", r.approx && r.status == L"近似值 · 100 位有效数字", toUtf8(r.status));
        r = eval(c, L"2^100");
        check("exact integer status under four grouping", r.status == L"精确整数 · 31 位" && r.display == L"126 7650 6002 2822 9401 4967 0320 5376",
              toUtf8(r.display) + " | " + toUtf8(r.status));

        c.setGrouping(DigitGrouping::None);
        r = eval(c, L"123456789*1000000");
        check("back to ungrouped", r.display == L"123456789000000", toUtf8(r.display));
    }
    return 0;
}
