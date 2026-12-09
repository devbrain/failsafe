// Uses every header-only dependency an installed failsafe ships:
// tl::expected (failsafe::expected before C++23), utf8cpp (string conversion),
// termcolor (the cerr backend).
#include <failsafe/failsafe.hh>
#include <failsafe/logger/backend/cerr_backend.hh>

#include <string>

namespace {
    failsafe::expected<int, std::string> half(int value) {
        if (value % 2 != 0) {
            return failsafe::make_unexpected(std::string("odd"));
        }
        return value / 2;
    }
}

int main() {
    failsafe::logger::set_backend(failsafe::logger::backends::make_cerr_backend());
    LOG_INFO("installed failsafe, expected from", failsafe::expected_implementation());

    const auto even = half(4);
    const auto odd = half(3);
    ENFORCE(even.has_value() && *even == 2);
    ENFORCE(!odd.has_value() && odd.error() == "odd");
    return 0;
}
