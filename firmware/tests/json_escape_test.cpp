#include <cstdlib>
#include <iostream>
#include <stackchan/json/json_escape.h>

using namespace stackchan;
static void expect(bool ok, const char* l) { if (!ok) { std::cerr << "FAIL: " << l << '\n'; std::exit(1); } }

int main()
{
    expect(jsonEscape("plain") == "plain", "plain text untouched");
    expect(jsonEscape("say \"hi\"") == "say \\\"hi\\\"", "quotes");
    expect(jsonEscape("a\\b") == "a\\\\b", "backslash");
    expect(jsonEscape("l1\nl2\t") == "l1\\nl2\\t", "newline and tab");
    expect(jsonEscape(std::string("x\x01y")) == "x\\u0001y", "control char");
    expect(jsonEscape("caf\xc3\xa9") == "caf\xc3\xa9", "utf-8 passes through");
    std::cout << "ok\n";
}
