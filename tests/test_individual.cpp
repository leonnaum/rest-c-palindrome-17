#include "../src/modules/individual/variant_mine.hpp"
#include <iostream>
int main() {
    using namespace TaskVariant;
    int total = 0, failed = 0;
    auto check = [&](const std::string& name, const Input& input, bool valid,
                     bool palindrome = false, const std::string& processed = "") {
        std::string error = validate(input);
        bool ok = error.empty() == valid;
        if (valid && error.empty()) {
            auto out = calculate(input);
            ok = ok && out.palindrome == palindrome && out.processed == processed &&
                 out.length == decode_utf8(processed).size();
        }
        ++total;
        if (!ok) ++failed;
        std::cout << (ok ? "PASS " : "FAIL ") << total << " " << name << "\n";
    };
    check("Russian example", {"А роза упала на лапу Азора","русский",""}, true,true,"арозаупаланалапуазора");
    check("English example", {"Hello World","английский",""}, true,false,"helloworld");
    check("Mixed case", {"RaCeCaR","английский",""},true,true,"racecar");
    check("Punctuation", {"То-пот!","русский",""},true,true,"топот");
    check("Yo letter", {"ЁжЖё","русский",""},true,true,"ёжжё");
    check("Single", {"А","авто",""},true,true,"а");
    check("Empty", {"","авто",""},false);
    check("Separators", {" ... ","авто",""},false);
    check("Unknown mode", {"aba","none",""},false);
    check("Wrong alphabet", {"aba","русский",""},false);
    check("Auto mixed", {"АbА","авто",""},true,true,"аbа");
    check("Digits", {"1 2 1","авто",""},true,true,"121");
    check("999 characters", {std::string(999,'a'),"авто",""},true,true,std::string(999,'a'));
    check("1000 characters", {std::string(1000,'a'),"авто",""},true,true,std::string(1000,'a'));
    check("1001 characters", {std::string(1001,'a'),"авто",""},false);
    std::string russian;
    for (int i=0;i<1000;++i) russian += "я";
    check("1000 Russian letters", {russian,"русский",""},true,true,russian);
    check("Missing field", parse(R"({"text":"aba"})"),false);
    check("Wrong type", parse(R"({"text":17,"language":"авто"})"),false);
    check("Unicode escape", parse(R"({"text":"\u0442\u043e\u043f\u043e\u0442","language":"русский"})"),true,true,"топот");
    check("Broken UTF8", {std::string("\xc0\xaf"),"авто",""},false);
    check("Duplicate key", parse(R"({"text":"a","text":"b","language":"авто"})"),false);
    check("Quotes", parse(R"({"text":"\"aba\"","language":"авто"})"),true,true,"aba");
    check("Emoji", parse(R"({"text":"\ud83d\ude00","language":"авто"})"),false);
    check("Trailing data", parse(R"({"text":"a","language":"авто"} {})"),false);
    std::cout << total-failed << "/" << total << " passed\n";
    return failed ? 1 : 0;
}
