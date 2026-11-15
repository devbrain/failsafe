#include <doctest/doctest.h>
#include <failsafe/enforce.hh>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>

namespace {
    // A move-only value: an lvalue optional of it must be checked without a copy.
    struct move_only {
        explicit move_only(int v) : value(v) {}
        move_only(move_only&&) = default;
        move_only& operator=(move_only&&) = default;
        move_only(const move_only&) = delete;
        move_only& operator=(const move_only&) = delete;
        int value;
    };

    struct counting_deleter {
        int* deletes;
        void operator()(int* p) const {
            ++*deletes;
            delete p;
        }
    };
}

TEST_SUITE("Nullable enforcement") {
    TEST_CASE("optional lvalues are checked in place") {
        std::optional<move_only> engaged{std::in_place, 42};
        CHECK_NOTHROW(ENFORCE(engaged));
        CHECK_NOTHROW(ENFORCE(engaged, "engaged optional"));
        CHECK(&ENFORCE(engaged).get() == &*engaged);
        CHECK(ENFORCE(engaged, "value").get().value == 42);
        REQUIRE(engaged.has_value());
        CHECK(engaged->value == 42);

        ENFORCE(engaged).get().value = 7;
        CHECK(engaged->value == 7);

        const std::optional<int> constant = 5;
        CHECK(ENFORCE(constant).get() == 5);
        const int converted = ENFORCE(constant);
        CHECK(converted == 5);

        std::optional<move_only> empty;
        CHECK_THROWS_WITH_AS(ENFORCE(empty), doctest::Contains("Optional must have a value"),
                             std::runtime_error);
        CHECK_THROWS_WITH_AS(ENFORCE(empty), doctest::Contains("empty"), std::runtime_error);
        CHECK_THROWS_WITH_AS(ENFORCE(empty, "no texture at slot", 3),
                             doctest::Contains("no texture at slot 3"), std::runtime_error);
        CHECK_THROWS_AS(ENFORCE(empty).get(), std::runtime_error);
    }

    TEST_CASE("optional rvalues are moved into the enforcer") {
        CHECK(ENFORCE(std::optional<int>(5)).get() == 5);
        CHECK(ENFORCE(std::optional<move_only>(std::in_place, 9), "temporary").get().value == 9);
        const int converted = ENFORCE(std::optional<int>(11));
        CHECK(converted == 11);

        CHECK_THROWS_WITH_AS(ENFORCE(std::optional<int>()),
                             doctest::Contains("Optional must have a value"), std::runtime_error);
        CHECK_THROWS_AS(ENFORCE(std::optional<move_only>()).get(), std::runtime_error);
    }

    TEST_CASE("unique_ptr lvalues are checked in place") {
        auto owned = std::make_unique<int>(42);
        const int* raw = owned.get();
        CHECK_NOTHROW(ENFORCE(owned));
        CHECK_NOTHROW(ENFORCE(owned, "owned pointer"));
        CHECK(ENFORCE(owned).get().get() == raw);
        CHECK(&ENFORCE(owned).get() == &owned);
        REQUIRE(owned != nullptr);
        CHECK(*owned == 42);

        std::unique_ptr<int> null;
        CHECK_THROWS_WITH_AS(ENFORCE(null), doctest::Contains("Pointer must not be null"),
                             std::runtime_error);
        CHECK_THROWS_WITH_AS(ENFORCE(null, "slot", 4, "is free"),
                             doctest::Contains("slot 4 is free"), std::runtime_error);
        CHECK_THROWS_WITH_AS(ENFORCE_NOT_NULL(null), doctest::Contains("Null pointer: null"),
                             std::runtime_error);
    }

    TEST_CASE("unique_ptr rvalues are moved into the enforcer") {
        CHECK(*ENFORCE(std::make_unique<int>(4)).get() == 4);

        int deletes = 0;
        {
            std::unique_ptr<int, counting_deleter> custom(new int(3), counting_deleter{&deletes});
            CHECK(*ENFORCE(custom).get() == 3);
            CHECK(deletes == 0);
            CHECK(*ENFORCE(std::move(custom), "moved").get() == 3);
            CHECK(deletes == 1); // the enforcer owned it and released it
        }
        CHECK(deletes == 1);

        CHECK_THROWS_WITH_AS(ENFORCE(std::unique_ptr<int>()),
                             doctest::Contains("Pointer must not be null"), std::runtime_error);
    }

    TEST_CASE("shared_ptr lvalues keep their use count") {
        auto shared = std::make_shared<std::string>("payload");
        CHECK_NOTHROW(ENFORCE(shared));
        CHECK(ENFORCE(shared).get().use_count() == 1);
        CHECK(*ENFORCE(shared, "shared").get() == "payload");
        CHECK(shared.use_count() == 1);

        const std::shared_ptr<std::string> copy = ENFORCE(shared);
        CHECK(copy == shared);
        CHECK(shared.use_count() == 2);

        std::shared_ptr<int> null;
        CHECK_THROWS_WITH_AS(ENFORCE(null), doctest::Contains("Pointer must not be null"),
                             std::runtime_error);
        CHECK_THROWS_WITH_AS(ENFORCE(std::shared_ptr<int>()),
                             doctest::Contains("Pointer must not be null"), std::runtime_error);
        CHECK(*ENFORCE(std::make_shared<int>(8)).get() == 8);
    }

    TEST_CASE("ENFORCE_THROW and ENFORCE_TRAP accept nullable types") {
        std::optional<int> empty;
        CHECK_THROWS_AS(ENFORCE_THROW(empty, std::invalid_argument), std::invalid_argument);
        CHECK_THROWS_WITH_AS(ENFORCE_THROW(empty, std::invalid_argument, "bad argument"),
                             doctest::Contains("bad argument"), std::invalid_argument);
        std::unique_ptr<int> null;
        CHECK_THROWS_AS(ENFORCE_THROW(null, std::logic_error), std::logic_error);

        std::optional<int> engaged = 1;
        auto owned = std::make_unique<int>(2);
        CHECK(ENFORCE_THROW(engaged, std::invalid_argument).get() == 1);
        CHECK(ENFORCE_TRAP(engaged).get() == 1);
        CHECK(*ENFORCE_TRAP(owned, "trap").get() == 2);
    }

    TEST_CASE("other types keep the truth predicate") {
        int value = 3;
        int* ptr = ENFORCE(&value);
        CHECK(ptr == &value);
        CHECK_THROWS_WITH_AS(ENFORCE(false), doctest::Contains("Expression must be true"),
                             std::runtime_error);
    }
}
