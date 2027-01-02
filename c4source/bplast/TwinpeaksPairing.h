#ifndef TWINPEAKS_PAIRING_H
#define TWINPEAKS_PAIRING_H

#include <cstddef>
#include <utility>
#include <vector>

// Which slow pulse belongs to which fast pulse, within one channel of one event.
// Takes the leading edge times of the pulses, both in time order. Returns pairs of positions.
// A slow pulse belongs to a fast one if it starts at least `earliest` and at most `latest` after it. Each pulse
// is used once, in time order, and as many pairs as possible are made. Other pulses stay without a partner.
inline std::vector<std::pair<std::size_t, std::size_t>> PairTwinpeaks(const std::vector<double>& fast,
                                                                      const std::vector<double>& slow,
                                                                      double earliest, double latest)
{
    std::vector<std::pair<std::size_t, std::size_t>> pairs;
    for (std::size_t i = 0, j = 0; i < fast.size() && j < slow.size();)
    {
        const double delay = slow[j] - fast[i];
        if (delay < earliest) ++j;    // Too early for this fast pulse, so also for the later ones
        else if (delay > latest) ++i; // Too late for this fast pulse, and so are the later slow ones
        else pairs.emplace_back(i++, j++);
    }
    return pairs;
}

#endif
