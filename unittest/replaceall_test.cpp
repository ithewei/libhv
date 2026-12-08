#include "hstring.h"

#include <cstdio>

int main() {
    const struct {
        const char* name;
        const char* input;
        const char* search;
        const char* replacement;
        const char* expected;
    } cases[] = {
        {"empty search and replacement", "abc", "", "", "abc"},
        {"empty search", "abc", "", "x", "abc"},
        {"empty input and search", "", "", "x", ""},
        {"all empty", "", "", "", ""},
        {"normal replacement", "cat cat", "cat", "dog", "dog dog"},
        {"adjacent matches", "aaaa", "aa", "b", "bb"},
        {"deletion", "a-b-c", "-", "", "abc"},
        {"no match", "abc", "z", "x", "abc"},
        {"empty input", "", "a", "b", ""},
        {"replacement contains search", "a", "a", "aa", "aa"},
    };

    int failures = 0;

    for (const auto& test : cases) {
        const std::string actual = hv::replaceAll(test.input, test.search, test.replacement);

        if (actual != test.expected) {
            std::fprintf(stderr, "FAIL (%s): expected \"%s\", got \"%s\"\n", test.name, test.expected, actual.c_str());
            ++failures;
        }
    }

    if (failures != 0) {
        std::fprintf(stderr, "replaceall_test: %d case(s) failed\n", failures);
        return 1;
    }

    std::puts("replaceall_test: all cases passed");
    return 0;
}
