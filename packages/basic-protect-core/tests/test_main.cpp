#include "test_framework.h"

#include <exception>

int main(int argc, char **argv)
{
    // Optional filter: run only tests whose name contains argv[1].
    const std::string filter = argc > 1 ? argv[1] : "";
    int ran = 0;
    for (const auto &test : testing::registry()) {
        if (!filter.empty() && test.name.find(filter) == std::string::npos) {
            continue;
        }
        ++ran;
        const int before = testing::failures();
        try {
            test.run();
        }
        catch (const std::exception &error) {
            std::cerr << test.name << " threw: " << error.what() << "\n";
            ++testing::failures();
        }
        catch (...) {
            std::cerr << test.name << " threw an unknown exception\n";
            ++testing::failures();
        }
        std::cout << (testing::failures() == before ? "[ ok ] " : "[FAIL] ") << test.name << "\n";
    }
    if (ran == 0) {
        std::cerr << "no tests matched\n";
        return 1;
    }
    return testing::failures() == 0 ? 0 : 1;
}
