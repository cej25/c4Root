#ifndef TWINPEAKS_PAIRING_H
#define TWINPEAKS_PAIRING_H

#include <cmath>
#include <cstddef>
#include <utility>
#include <vector>

// Which fast pulse belongs to which slow pulse, within one channel of one event.
// Takes the leading edge times of the pulses, both in time order. Returns pairs of positions.
// With as many fast as slow pulses, the first goes with the first, the second with the second, and so on.
// Otherwise every pulse of the shorter list gets a partner, in time order, such that the time differences
// between the leading edges add up to the least. The pulses left over stay without a partner.
inline std::vector<std::pair<std::size_t, std::size_t>> PairTwinpeaks(const std::vector<double>& fast,
                                                                      const std::vector<double>& slow)
{
    std::vector<std::pair<std::size_t, std::size_t>> pairs;
    if (fast.size() == slow.size())
    {
        for (std::size_t i = 0; i < fast.size(); ++i) pairs.emplace_back(i, i);
        return pairs;
    }

    const bool moreFast = fast.size() > slow.size();
    const auto& many = moreFast ? fast : slow;
    const auto& few = moreFast ? slow : fast;
    if (few.empty()) return pairs;

    // best[i][j]: least sum with the first i of the few paired to some of the first j of the many
    std::vector<std::vector<double>> best(few.size() + 1, std::vector<double>(many.size() + 1, 0.));
    const auto withPair = [&](std::size_t i, std::size_t j) {
        return best[i - 1][j - 1] + std::abs(few[i - 1] - many[j - 1]);
    };
    for (std::size_t i = 1; i <= few.size(); ++i)
        for (std::size_t j = i; j <= many.size(); ++j)
        {
            best[i][j] = withPair(i, j);
            if (j > i && best[i][j - 1] <= best[i][j]) best[i][j] = best[i][j - 1];
        }

    pairs.resize(few.size());
    for (std::size_t i = few.size(), j = many.size(); i > 0; --j)
    {
        if (j > i && best[i][j - 1] <= withPair(i, j)) continue; // Left over
        pairs[i - 1] = moreFast ? std::make_pair(j - 1, i - 1) : std::make_pair(i - 1, j - 1);
        --i;
    }
    return pairs;
}

#endif
