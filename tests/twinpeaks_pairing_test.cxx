// Checks PairTwinpeaks by hand-made cases, and against every possible pairing on random pulses.
#undef NDEBUG
#include "../c4source/bplast/TwinpeaksPairing.h"

#include <algorithm>
#include <cassert>
#include <iostream>
#include <limits>
#include <random>

using Pairs = std::vector<std::pair<std::size_t, std::size_t>>;

double Sum(const Pairs& pairs, const std::vector<double>& fast, const std::vector<double>& slow)
{
    double sum = 0;
    for (const auto& pair : pairs) sum += std::abs(fast[pair.first] - slow[pair.second]);
    return sum;
}

// Least sum with each of the few paired, in order
double Least(const std::vector<double>& few, const std::vector<double>& many, std::size_t i = 0, std::size_t j = 0)
{
    if (i == few.size()) return 0;
    double least = std::numeric_limits<double>::infinity();
    for (; j < many.size(); ++j) least = std::min(least, std::abs(few[i] - many[j]) + Least(few, many, i + 1, j + 1));
    return least;
}

int main()
{
    assert(PairTwinpeaks({10}, {15}) == (Pairs{{0, 0}}));
    assert(PairTwinpeaks({10, 400}, {15, 30}) == (Pairs{{0, 0}, {1, 1}})); // Equal numbers: in order
    assert(PairTwinpeaks({10, 400}, {15}) == (Pairs{{0, 0}}));             // Afterpulse in the fast branch
    assert(PairTwinpeaks({10, 400}, {405}) == (Pairs{{1, 0}}));
    assert(PairTwinpeaks({400}, {15, 405}) == (Pairs{{0, 1}}));
    assert(PairTwinpeaks({10, 50, 400}, {15, 405}) == (Pairs{{0, 0}, {2, 1}}));
    assert(PairTwinpeaks({10, 20}, {}).empty());
    assert(PairTwinpeaks({}, {10}).empty());

    std::mt19937 random(1);
    std::size_t unequal = 0;
    for (int step = 0; step < 20000; ++step)
    {
        std::vector<double> fast(random() % 6), slow(random() % 6);
        for (auto* times : {&fast, &slow})
        {
            for (auto& time : *times) time = random() % 1000;
            std::sort(times->begin(), times->end());
        }
        const auto pairs = PairTwinpeaks(fast, slow);
        assert(pairs.size() == std::min(fast.size(), slow.size()));
        for (std::size_t i = 1; i < pairs.size(); ++i)
            assert(pairs[i - 1].first < pairs[i].first && pairs[i - 1].second < pairs[i].second);
        if (fast.size() == slow.size()) continue;
        ++unequal;
        assert(Sum(pairs, fast, slow) == (fast.size() < slow.size() ? Least(fast, slow) : Least(slow, fast)));
    }
    std::cout << "Checked " << unequal << " channels with unequal numbers of pulses\n";
}
