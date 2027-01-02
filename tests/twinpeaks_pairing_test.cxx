// Checks PairTwinpeaks by hand-made cases, and its number of pairs against every possible pairing of random pulses.
#undef NDEBUG
#include "../c4source/bplast/TwinpeaksPairing.h"

#include <algorithm>
#include <cassert>
#include <iostream>
#include <random>

using Pairs = std::vector<std::pair<std::size_t, std::size_t>>;

constexpr double latest = 50;

// Most pairs possible, in order
std::size_t Most(const std::vector<double>& fast, const std::vector<double>& slow, std::size_t i = 0, std::size_t j = 0)
{
    if (i == fast.size()) return 0;
    std::size_t most = Most(fast, slow, i + 1, j); // This fast pulse alone
    for (; j < slow.size(); ++j)
        if (slow[j] >= fast[i] && slow[j] <= fast[i] + latest) most = std::max(most, 1 + Most(fast, slow, i + 1, j + 1));
    return most;
}

int main()
{
    const auto pair = [](const std::vector<double>& fast, const std::vector<double>& slow) {
        return PairTwinpeaks(fast, slow, 0, latest);
    };
    assert(pair({10}, {25}) == (Pairs{{0, 0}}));
    assert(pair({10}, {10}) == (Pairs{{0, 0}}));
    assert(pair({10}, {60}) == (Pairs{{0, 0}}));
    assert(pair({10}, {61}).empty());
    assert(pair({10}, {5}).empty());                                // The slow pulse cannot come first
    assert(pair({10, 400}, {25, 415}) == (Pairs{{0, 0}, {1, 1}}));
    assert(pair({10, 400}, {25}) == (Pairs{{0, 0}}));               // Afterpulse in the fast branch
    assert(pair({10, 400}, {415}) == (Pairs{{1, 0}}));
    assert(pair({400}, {25, 415}) == (Pairs{{0, 1}}));
    assert(pair({10, 400}, {415, 900}) == (Pairs{{1, 0}}));         // Equal numbers, but from different pulses
    assert(pair({10, 20}, {}).empty());
    assert(pair({}, {10}).empty());

    std::mt19937 random(1);
    std::size_t total = 0;
    for (int step = 0; step < 20000; ++step)
    {
        std::vector<double> fast(random() % 6), slow(random() % 6);
        for (auto* times : {&fast, &slow})
        {
            for (auto& time : *times) time = random() % 300;
            std::sort(times->begin(), times->end());
        }
        const auto pairs = pair(fast, slow);
        for (std::size_t i = 0; i < pairs.size(); ++i)
        {
            const double delay = slow[pairs[i].second] - fast[pairs[i].first];
            assert(delay >= 0 && delay <= latest);
            if (i > 0) assert(pairs[i - 1].first < pairs[i].first && pairs[i - 1].second < pairs[i].second);
        }
        assert(pairs.size() == Most(fast, slow));
        total += pairs.size();
    }
    std::cout << "Checked " << total << " pairs\n";
}
