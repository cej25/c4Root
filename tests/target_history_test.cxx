// Compares TargetHistory with a plain search through every stored hit, on random clusters.
#undef NDEBUG
#include "../analysis/correlations/TargetHistory.h"

#include <cassert>
#include <cstdint>
#include <iostream>
#include <random>
#include <vector>

struct Target
{
    std::int64_t time;
    int dssd, minX, maxX, minY, maxY;
};

struct Stored
{
    Target hit;
    int id;
};

int main()
{
    using History = TargetHistory<Stored>;
    constexpr std::int64_t window = 1500;
    std::mt19937 random(1);
    const auto pick = [&random](int low, int high) { return std::uniform_int_distribution<int>(low, high)(random); };

    History history;
    std::vector<Stored> plain; // In time order, equal times in the order they were added
    std::int64_t now = 1000;
    std::size_t matches = 0, latestFound = 0, dropped = 0;
    for (int step = 0; step < 20000; ++step)
    {
        now += pick(0, 3); // Often the same time as the previous hit
        Target hit{now - (pick(0, 9) == 0 ? pick(0, 100) : 0), pick(1, 2), 0, 0, 0, 0}; // Sometimes out of order
        if (pick(0, 499) == 0) hit.time = pick(0, 1) ? 1 : now + 1000000;               // Corrupt
        hit.minX = pick(0, 40);
        hit.maxX = hit.minX + (pick(0, 19) ? pick(0, 3) : pick(10, 60));
        hit.minY = pick(-3, 40);
        hit.maxY = hit.minY + pick(0, 3);

        if (pick(0, 1))
        {
            const Stored stored{hit, step};
            assert(history.Add(stored).id == step);
            auto after = plain.begin();
            while (after != plain.end() && after->hit.time <= hit.time) ++after;
            plain.insert(after, stored);
        }
        else
        {
            std::vector<int> expected, found;
            int expectedLatest = -1;
            for (const auto& stored : plain)
            {
                if (!History::Overlaps(stored.hit, hit) || stored.hit.time < hit.time - window) continue;
                if (stored.hit.time < hit.time) expectedLatest = stored.id;
                if (stored.hit.time <= hit.time + window) expected.push_back(stored.id);
            }
            const auto* latest = history.Latest(hit, hit.time - window);
            assert((latest ? latest->id : -1) == expectedLatest);
            for (const auto* stored : history.Matching(hit, hit.time - window, hit.time + window)) found.push_back(stored->id);
            assert(found == expected);
            matches += found.size();
            latestFound += latest != nullptr;
        }

        if (step % 7 == 0)
        {
            std::vector<int> expected, found;
            std::vector<Stored> kept;
            for (const auto& stored : plain)
            {
                if (stored.hit.time > now + window) expected.push_back(stored.id);
            }
            for (const auto& stored : plain)
            {
                if (stored.hit.time < now - window) expected.push_back(stored.id);
                else if (stored.hit.time <= now + window) kept.push_back(stored);
            }
            history.Prune(now - window, now + window, [&found](const Stored& stored) { found.push_back(stored.id); });
            assert(found == expected);
            plain = kept;
            dropped += found.size();
        }
    }
    assert(matches > 10000 && latestFound > 1000 && dropped > 1000);

    std::vector<int> expected, found;
    for (const auto& stored : plain) expected.push_back(stored.id);
    history.Clear([&found](const Stored& stored) { found.push_back(stored.id); });
    assert(!found.empty() && found == expected);
    assert(!history.Latest(Target{now, 1, 0, 100, 0, 100}, 0));

    std::cout << "TargetHistory agrees with a plain search: " << matches << " matches\n";
}
