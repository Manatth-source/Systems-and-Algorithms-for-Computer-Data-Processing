#include <algorithm>
#include <functional>
#include <iostream>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>

#include "HashTable.hpp"
#include "BloomFilter.hpp"

using namespace structure;

// ====================================================================
// Мини-фреймворк тестов
// ====================================================================
static int g_checks = 0;
static int g_failed = 0;

#define CHECK(cond)                                                                  \
    do {                                                                             \
        ++g_checks;                                                                  \
        if (!(cond)) {                                                               \
            ++g_failed;                                                              \
            std::cerr << "    FAIL " << __FILE__ << ":" << __LINE__                 \
                      << "  " #cond "\n";                                           \
        }                                                                            \
    } while (0)

#define CHECK_THROWS(expr)                                                           \
    do {                                                                             \
        ++g_checks;                                                                  \
        bool thrown_ = false;                                                        \
        try { (void)(expr); } catch (const std::invalid_argument&) { thrown_ = true; }\
        if (!thrown_) {                                                              \
            ++g_failed;                                                              \
            std::cerr << "    FAIL " << __FILE__ << ":" << __LINE__                 \
                      << "  ожидалось std::invalid_argument: " #expr "\n";          \
        }                                                                            \
    } while (0)

struct TestCase { const char* name; void (*fn)(); };

static std::vector<TestCase>& registry()
{
    static std::vector<TestCase> tests;
    return tests;
}

struct Registrar {
    Registrar(const char* name, void (*fn)()) { registry().push_back({name, fn}); }
};

#define TEST(name)                                  \
    static void name();                            \
    static Registrar registrar_##name(#name, name);\
    static void name()

struct ConstantHash {
    std::size_t operator()(const std::string&) const { return 0; }
};

using ExactTable = HashTable<std::string, bool, std::hash<std::string>,
                             std::equal_to<std::string>>;
using CollisionTable = HashTable<std::string, bool, ConstantHash,
                                 std::equal_to<std::string>>;

// ====================================================================
// Bloom filter
// ====================================================================

TEST(bloom_empty_filter)
{
    BloomFilter bf(128, 3);
    CHECK(!bf.might_contain("not-present"));
    CHECK(bf.memory_bytes() == 16);
}

TEST(bloom_rejects_invalid_parameters)
{
    CHECK_THROWS(BloomFilter(0, 1));
    CHECK_THROWS(BloomFilter(100, 0));
}

TEST(bloom_one_element)
{
    BloomFilter bf(1024, 4);
    bf.add("one");
    CHECK(bf.might_contain("one"));
    CHECK(bf.memory_bytes() == 128);
}

TEST(bloom_many_elements_no_false_negatives)
{
    BloomFilter bf(32768, 5);
    for (int i = 0; i < 1000; ++i)
        bf.add("user-" + std::to_string(i));

    for (int i = 0; i < 1000; ++i)
        CHECK(bf.might_contain("user-" + std::to_string(i)));
}

TEST(bloom_duplicate_ids)
{
    BloomFilter bf(2048, 4);
    bf.add("same");
    bf.add("same");
    bf.add("same");
    CHECK(bf.might_contain("same"));
}

TEST(bloom_no_false_negatives_after_random_insertions)
{
    std::mt19937 rnd(123);
    BloomFilter bf(1u << 20, 7);
    std::vector<std::string> inserted;
    for (int i = 0; i < 5000; ++i) {
        std::string id = "id-" + std::to_string(rnd());
        inserted.push_back(id);
        bf.add(id);
    }
    for (const auto& id : inserted)
        CHECK(bf.might_contain(id));
}

// ====================================================================
// Точная хеш-таблица
// ====================================================================

TEST(table_empty_and_missing)
{
    ExactTable table;
    CHECK(table.size() == 0);
    CHECK(!table.contains("missing"));
    CHECK(table.get("missing") == nullptr);
}

TEST(table_one_element)
{
    ExactTable table;
    CHECK(table.put("one", true));
    CHECK(table.size() == 1);
    CHECK(table.contains("one"));
    const bool* value = table.get("one");
    CHECK(value != nullptr && *value);
}

TEST(table_duplicate_replaces_value_without_growing)
{
    ExactTable table;
    CHECK(table.put("id", true));
    CHECK(!table.put("id", false));
    CHECK(table.size() == 1);
    const bool* value = table.get("id");
    CHECK(value != nullptr && !*value);
}

TEST(table_collisions_and_growth)
{
    CollisionTable table(ConstantHash{}, std::equal_to<std::string>{}, 2, 0.5, 2);
    for (int i = 0; i < 100; ++i)
        table.put("key-" + std::to_string(i), true);

    CHECK(table.size() == 100);
    for (int i = 0; i < 100; ++i)
        CHECK(table.contains("key-" + std::to_string(i)));
    CHECK(!table.contains("not-there"));
    CHECK(table.capacity() >= 100);
    CHECK(table.max_chain_length() == 100);
}

TEST(table_repeated_ids_do_not_increase_size)
{
    ExactTable table;
    table.put("x", true);
    table.put("x", true);
    table.put("x", true);
    CHECK(table.size() == 1);
}

// ====================================================================
// Конвейер фильтр -> точная таблица
// ====================================================================

TEST(pipeline_empty_blocked_list)
{
    BloomFilter filter(4096, 5);
    ExactTable exact;
    std::size_t lookups = 0;
    for (const std::string id : {"a", "b", "a", "unknown"}) {
        if (filter.might_contain(id)) {
            ++lookups;
            CHECK(exact.contains(id));
        }
    }
    CHECK(lookups == 0);
    CHECK(exact.size() == 0);
}

TEST(pipeline_duplicates_count_per_check)
{
    BloomFilter filter(4096, 5);
    ExactTable exact;
    for (const std::string id : {"blocked-1", "blocked-2", "blocked-1"}) {
        filter.add(id);
        exact.put(id, true);
    }

    const std::vector<std::string> checks = {
        "blocked-1", "not-blocked", "blocked-1", "blocked-2"
    };
    std::size_t tableLookups = 0, confirmed = 0, falsePositives = 0;
    for (const auto& id : checks) {
        if (filter.might_contain(id)) {
            ++tableLookups;
            if (exact.contains(id)) ++confirmed;
            else ++falsePositives;
        }
    }

    CHECK(confirmed == 3); // blocked-1 проверялся дважды
    CHECK(tableLookups == confirmed + falsePositives);
    CHECK(falsePositives <= 1); // неизвестный ID может дать FP, но не блокируется
}

TEST(pipeline_false_positive_never_blocks)
{
    BloomFilter filter(8, 8);
    ExactTable exact;
    exact.put("real-blocked", true);
    filter.add("real-blocked");

    // Подбираем ID, который Bloom считает возможным, но точная таблица отвергает.
    bool foundFalsePositive = false;
    for (int i = 0; i < 100000 && !foundFalsePositive; ++i) {
        const std::string id = "candidate-" + std::to_string(i);
        if (filter.might_contain(id) && !exact.contains(id)) {
            foundFalsePositive = true;
            const bool blocked = exact.contains(id);
            CHECK(!blocked);
        }
    }
    CHECK(foundFalsePositive);
}

TEST(pipeline_no_false_negatives)
{
    BloomFilter filter(1u << 18, 6);
    ExactTable exact;
    std::vector<std::string> blocked;
    for (int i = 0; i < 2000; ++i) {
        std::string id = "blocked-" + std::to_string(i);
        blocked.push_back(id);
        filter.add(id);
        exact.put(id, true);
    }

    for (const auto& id : blocked) {
        CHECK(filter.might_contain(id));
        CHECK(exact.contains(id));
    }
}

// ====================================================================
// Запуск
// ====================================================================

int runAllTests()
{
    g_checks = 0;
    g_failed = 0;
    int failedTests = 0;

    for (const auto& test : registry()) {
        const int before = g_failed;
        try {
            test.fn();
        } catch (const std::exception& e) {
            ++g_failed;
            std::cerr << "    FAIL неожиданное исключение: " << e.what() << "\n";
        }

        const bool ok = (g_failed == before);
        if (!ok) ++failedTests;
        std::cout << (ok ? "[ OK ]  " : "[FAIL]  ") << test.name << "\n";
    }

    std::cout << "\nтестов: " << registry().size()
              << ", проверок: " << g_checks
              << ", упавших тестов: " << failedTests << "\n";
    return failedTests ? 1 : 0;
}
