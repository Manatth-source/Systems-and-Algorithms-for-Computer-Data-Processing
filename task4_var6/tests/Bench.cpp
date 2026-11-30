// Замеры: Bloom filter + точная хеш-таблица против одной точной таблицы.
// Запуск: --bench [maxN] [csv]
// Замеряется только проверка одного ID. Время — тики процессора (rdtsc).
#include <algorithm>
#include <cstdint>
#include <iostream>
#include <string>
#include <vector>
#include <functional>
#include <limits>

#include "HashTable.hpp"
#include "BloomFilter.hpp"

#if defined(_MSC_VER)
#include <intrin.h>
#else
#include <x86intrin.h>
#endif

using namespace structure;
using Table = HashTable<std::string, bool, std::hash<std::string>, std::equal_to<std::string>>;

static uint64_t g_overhead = 0;
static volatile uint64_t g_sink = 0;

static inline uint64_t ticksBegin()
{
    _mm_lfence();
    uint64_t t = __rdtsc();
    _mm_lfence();
    return t;
}

static inline uint64_t ticksEnd()
{
    _mm_lfence();
    uint64_t t = __rdtsc();
    _mm_lfence();
    return t;
}

static uint64_t measureOverhead()
{
    uint64_t best = std::numeric_limits<uint64_t>::max();
    for (int i = 0; i < 100000; ++i) {
        uint64_t a = ticksBegin();
        uint64_t b = ticksEnd();
        if (b - a < best) best = b - a;
    }
    return best;
}

struct QueryResult {
    uint64_t ticks = 0;
    uint64_t lookups = 0;
    uint64_t positives = 0;
    uint64_t checksum = 0;
};

static std::vector<std::string> makeIds(std::size_t n, const std::string& prefix)
{
    std::vector<std::string> ids;
    ids.reserve(n);
    for (std::size_t i = 0; i < n; ++i)
        ids.push_back(prefix + std::to_string(i));
    return ids;
}

static QueryResult runBloom(const BloomFilter& filter, const Table& exact,
    const std::vector<std::string>& queries)
{
    QueryResult result;
    for (const auto& id : queries) {
        const uint64_t t1 = ticksBegin();
        const bool maybe = filter.might_contain(id);
        const bool blocked = maybe && exact.contains(id);
        const uint64_t t2 = ticksEnd();

        result.ticks += (t2 - t1 > g_overhead ? t2 - t1 - g_overhead : 0);
        if (maybe) ++result.lookups;
        if (blocked) ++result.positives;
        result.checksum += static_cast<uint64_t>(blocked) + static_cast<uint64_t>(maybe) * 3;
    }
    g_sink = g_sink + result.checksum;
    return result;
}

static QueryResult runExact(const Table& exact, const std::vector<std::string>& queries)
{
    QueryResult result;
    for (const auto& id : queries) {
        const uint64_t t1 = ticksBegin();
        const bool blocked = exact.contains(id);
        const uint64_t t2 = ticksEnd();

        result.ticks += (t2 - t1 > g_overhead ? t2 - t1 - g_overhead : 0);
        ++result.lookups;
        if (blocked) ++result.positives;
        result.checksum += static_cast<uint64_t>(blocked);
    }
    g_sink = g_sink + result.checksum;
    return result;
}

static double median(std::vector<double> values)
{
    std::sort(values.begin(), values.end());
    return values[values.size() / 2];
}

struct Medians {
    double bloomTicks = 0;
    double exactTicks = 0;
    uint64_t bloomLookups = 0;
    uint64_t positives = 0;
};

static Medians measure(std::size_t n, int reps, int absentPercent)
{
    const std::size_t m = std::max<std::size_t>(1024, n * 12);
    BloomFilter filter(m, 5);
    Table exact;

    const auto blocked = makeIds(n, "blocked-");
    const auto present = makeIds(n, "blocked-");
    const auto absent = makeIds(n * 2, "other-");

    for (const auto& id : blocked) {
        filter.add(id);
        exact.put(id, true);
    }

    // Всего 2*n проверок. Доля отсутствующих ID задаётся сценарием.
    // Запросы отсутствующих ID не пересекаются со списком blocked.
    std::vector<std::string> queries;
    queries.reserve(n * 2);
    const std::size_t totalChecks = n * 2;
    const std::size_t absentCount = totalChecks * static_cast<std::size_t>(absentPercent) / 100;
    std::size_t presentIndex = 0;
    std::size_t absentIndex = 0;
    for (std::size_t i = 0; i < totalChecks; ++i) {
        const bool isAbsent = (i < absentCount);
        if (isAbsent)
            queries.push_back(absent[absentIndex++]);
        else
            queries.push_back(present[presentIndex++ % present.size()]);
    }

    // Прогрев на тех же структурах и запросах.
    for (int i = 0; i < 8; ++i) {
        (void)runBloom(filter, exact, queries);
        (void)runExact(exact, queries);
    }

    std::vector<double> bloomRuns, exactRuns;
    uint64_t lookups = 0, positives = 0;
    for (int i = 0; i < reps; ++i) {
        QueryResult b = runBloom(filter, exact, queries);
        QueryResult e = runExact(exact, queries);
        bloomRuns.push_back(static_cast<double>(b.ticks));
        exactRuns.push_back(static_cast<double>(e.ticks));
        lookups = b.lookups;
        positives = b.positives;
    }

    return { median(bloomRuns), median(exactRuns), lookups, positives };
}

int runBench(std::size_t maxN, bool csv)
{
    constexpr int REPS = 25;
    constexpr std::size_t MIN_N = 256;
    if (maxN < MIN_N) {
        std::cerr << "maxN должен быть не меньше " << MIN_N << "\n";
        return 1;
    }

    g_overhead = measureOverhead();

    if (csv) {
        std::cout << "absent_percent,N,checks,bloom_pipeline_total_ticks,exact_total_ticks,"
            "bloom_pipeline_ticks_per_check,exact_ticks_per_check,"
            "exact_table_lookups,blocked_confirmed\n";
    }
    else {
        std::cout << "============================================================\n"
            << " Bloom filter + точная таблица  против  точной таблицы\n"
            << " Единица: тики процессора (rdtsc), сумма по всем проверкам\n"
            << " Повторов: " << REPS << ", медиана; прогрев: 8 запусков\n"
            << " Накладные расходы пары rdtsc: " << g_overhead << " тиков\n"
            << " Каждый вызов проверки измеряется отдельно: t1 -> метод -> t2\n"
            << "============================================================\n";
    }

    const int absentScenarios[] = { 100, 90, 50, 0 };
    for (int absentPercent : absentScenarios) {
        if (!csv)
            std::cout << "\n################ Сценарий: " << absentPercent
            << "% отсутствующих ID ################\n";
        for (std::size_t n = MIN_N; n <= maxN; n *= 2) {
            const Medians r = measure(n, REPS, absentPercent);
            const std::size_t checks = n * 2;
            if (csv) {
                std::cout << absentPercent << ',' << n << ',' << checks << ','
                    << static_cast<uint64_t>(r.bloomTicks) << ','
                    << static_cast<uint64_t>(r.exactTicks) << ','
                    << r.bloomTicks / checks << ',' << r.exactTicks / checks << ','
                    << r.bloomLookups << ',' << r.positives << '\n';
            }
            else {
                const double ratio = r.bloomTicks > 0 ? r.exactTicks / r.bloomTicks : 0;
                std::cout << "\nN = " << n << " заблокированных ID, проверок = " << checks << '\n'
                    << "  Bloom + table: " << static_cast<uint64_t>(r.bloomTicks)
                    << " ticks total, " << r.bloomTicks / checks << " ticks/check\n"
                    << "  Exact table : " << static_cast<uint64_t>(r.exactTicks)
                    << " ticks total, " << r.exactTicks / checks << " ticks/check\n"
                    << "  Обращений к точной таблице через Bloom: " << r.bloomLookups
                    << " из " << checks << '\n'
                    << "  Подтверждено заблокированных: " << r.positives << '\n'
                    << "  Отношение exact/Bloom: " << ratio
                    << (ratio > 1.0 ? " (Bloom быстрее)" : " (эталон быстрее или равно)") << '\n';
            }
            if (n > maxN / 2) break;
        }
    }

    const uint64_t sinkValue = g_sink;
    if (!csv)
        std::cout << "\nКонтрольная сумма (защита от удаления вычислений оптимизатором): "
        << sinkValue << '\n';
    return 0;
}
