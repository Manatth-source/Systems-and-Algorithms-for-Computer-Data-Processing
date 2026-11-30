#include <iostream>
#include <string>
#include <vector>
#include <fstream>
#include <stdexcept>
#include <cstddef>
#include <functional>

#ifdef _WIN32
#include <Windows.h>
#endif

#pragma execution_character_set("utf-8")

#include "HashTable.hpp"
#include "BloomFilter.hpp"

using namespace structure;

using Id = std::string;
using BlockedTable = HashTable<Id, bool, std::hash<Id>, std::equal_to<Id>>;


int runAllTests();
int runBench(std::size_t maxN, bool csv);


static std::vector<Id> readIdsCsv(const std::string& path)
{
    std::ifstream in(path);
    if (!in) throw std::runtime_error("Не удалось открыть файл: " + path);

    std::vector<Id> ids;
    std::string line;
    bool firstLine = true;

    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;

        if (firstLine && (line == "id" || line == "ID" || line == "Id")) {
            firstLine = false;
            continue;
        }
        firstLine = false;

        const auto comma = line.find(',');
        Id id = line.substr(0, comma);
        if (id.size() >= 2 && id.front() == '"' && id.back() == '"')
            id = id.substr(1, id.size() - 2);
        if (!id.empty()) ids.push_back(std::move(id));
    }
    return ids;
}

static int runApplication(const std::string& blockedPath,
    const std::string& checksPath,
    std::size_t bitCount,
    std::size_t hashCount)
{
    const std::vector<Id> blocked = readIdsCsv(blockedPath);
    const std::vector<Id> checks = readIdsCsv(checksPath);

    BloomFilter filter(bitCount, hashCount);
    BlockedTable exact;


    for (const Id& id : blocked) {
        filter.add(id);
        exact.put(id, true);
    }

    std::size_t tableLookups = 0;
    std::size_t falsePositives = 0;
    std::size_t confirmedBlocked = 0;
    std::size_t rejectedByFilter = 0;

    std::cout << "Проверка ID:\n";
    for (const Id& id : checks) {
        if (!filter.might_contain(id)) {
            ++rejectedByFilter;
            std::cout << id << ": NOT BLOCKED (отсечён фильтром)\n";
            continue;
        }

        ++tableLookups;
        if (exact.contains(id)) {
            ++confirmedBlocked;
            std::cout << id << ": BLOCKED (подтверждено таблицей)\n";
        }
        else {
            ++falsePositives;
            std::cout << id << ": NOT BLOCKED (ложноположительное срабатывание фильтра)\n";
        }
    }

    std::cout << "\nИтоги:\n"
        << "Загружено ID (с повторами): " << blocked.size() << '\n'
        << "Уникальных заблокированных ID: " << exact.size() << '\n'
        << "Проверок: " << checks.size() << '\n'
        << "Обращений к точной таблице: " << tableLookups << '\n'
        << "Отсечено фильтром: " << rejectedByFilter << '\n'
        << "Подтверждено заблокированных: " << confirmedBlocked << '\n'
        << "Ложноположительных ответов (по проверкам): " << falsePositives << '\n'
        << "Память битового массива, байт: " << filter.memory_bytes() << '\n';
    return 0;
}


int main(int argc, char** argv)
{
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
#endif

    try {
        if (argc > 1 && std::string(argv[1]) == "--test")
            return runAllTests();

        if (argc > 1 && std::string(argv[1]) == "--bench") {
            const std::size_t maxN = argc > 2 ? std::stoull(argv[2]) : 32768;
            const bool csv = argc > 3 && std::string(argv[3]) == "csv";
            return runBench(maxN, csv);
        }

        // Обычный запуск: ./program [blocked.csv] [checks.csv] [m] [d]
        const std::string blockedPath = argc > 1 ? argv[1] : "data/blocked.csv";
        const std::string checksPath = argc > 2 ? argv[2] : "data/checks.csv";
        const std::size_t m = argc > 3 ? std::stoull(argv[3]) : 8192;
        const std::size_t d = argc > 4 ? std::stoull(argv[4]) : 5;

        return runApplication(blockedPath, checksPath, m, d);
    }
    catch (const std::exception& e) {
        std::cerr << "Ошибка: " << e.what() << '\n';
        return 1;
    }
}
