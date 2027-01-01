#ifndef SpillPauses_H
#define SpillPauses_H

#include "Rtypes.h"
#include "TString.h"

#include <algorithm>
#include <array>
#include <iterator>
#include <map>
#include <string>
#include <utility>
#include <vector>

// Finds the pauses between beam spills from the implants, which arrive only during a spill.
//
// Time is closed from a margin before to a margin after every implant. It is open in between, as
// long as data were recorded. All times are in ns.
class SpillPauses
{
public:
    using Ranges = std::vector<std::pair<Double_t, Double_t>>;

    void SetMargins(Long64_t before, Long64_t after)
    {
        fBefore = before;
        fAfter = after;
    }

    void AddImplant(Long64_t time) { Join(fClosed, time - fBefore, time + fAfter); }

    // Call once per event with target hits. One event with a corrupt time leaves no hole.
    void AddEvent(Long64_t time)
    {
        for (const auto earlier : fEvents)
            if (earlier > 0 && time > earlier && time - earlier <= kLongestSilence) Join(fRecorded, earlier, time);
        fEvents = {fEvents[1], time};
    }

    // Whether the implants seen so far close this time. The next spill is not known yet.
    bool IsClosed(Long64_t time) const
    {
        const auto next = fClosed.upper_bound(time);
        return next != fClosed.begin() && time <= std::prev(next)->second;
    }

    // The distances in seconds from time, up to window, that are open both before and after it.
    Ranges OpenTimes(Long64_t time, Long64_t window) const
    {
        Ranges closed;
        // first and last are relative to time. The part before it is mirrored.
        const auto close = [&closed](Long64_t first, Long64_t last) {
            if (last > 0) closed.emplace_back(std::max<Long64_t>(first, 0) / 1e9, last / 1e9);
            if (first < 0) closed.emplace_back(std::max<Long64_t>(-last, 0) / 1e9, -first / 1e9);
        };
        const auto oldest = time - window, newest = time + window;
        for (auto spill = FirstAfter(fClosed, oldest); spill != fClosed.end() && spill->first < newest; ++spill)
            close(spill->first - time, spill->second - time);
        auto recordedUntil = oldest;
        for (auto part = FirstAfter(fRecorded, oldest); part != fRecorded.end() && part->first < newest; ++part)
        {
            if (part->first > recordedUntil) close(recordedUntil - time, part->first - time);
            recordedUntil = part->second;
        }
        if (recordedUntil < newest) close(recordedUntil - time, newest - time);

        std::sort(closed.begin(), closed.end());
        Ranges open;
        double from = 0;
        for (const auto& [first, last] : closed)
        {
            if (first > from) open.emplace_back(from, first);
            from = std::max(from, last);
        }
        if (window / 1e9 > from) open.emplace_back(from, window / 1e9);
        return open;
    }

    static bool Contains(const Ranges& ranges, double time)
    {
        return std::any_of(ranges.begin(), ranges.end(),
                           [time](const auto& range) { return range.first <= time && time <= range.second; });
    }

    // Forget what ended before oldest.
    void Prune(Long64_t oldest)
    {
        while (!fClosed.empty() && fClosed.begin()->second < oldest)
        {
            Count(*fClosed.begin());
            fClosed.erase(fClosed.begin());
        }
        while (!fRecorded.empty() && fRecorded.begin()->second < oldest)
        {
            fRecordedTime += fRecorded.begin()->second - fRecorded.begin()->first;
            fRecorded.erase(fRecorded.begin());
        }
    }

    // At the end of the run
    std::string Summary()
    {
        for (const auto& spill : fClosed) Count(spill);
        for (const auto& [first, last] : fRecorded) fRecordedTime += last - first;
        fClosed.clear();
        fRecorded.clear();
        return std::string(TString::Format("%llu spills, and %.1f s of %.1f s (%.0f%%) between them", fSpills,
                                           (fRecordedTime - fClosedTime) / 1e9, fRecordedTime / 1e9,
                                           fRecordedTime > 0 ? 100. * (fRecordedTime - fClosedTime) / fRecordedTime : 0.));
    }

private:
    using Intervals = std::map<Long64_t, Long64_t>; // Start and end, without overlaps

    // Without any target hit for longer than this, nothing was being recorded.
    static constexpr Long64_t kLongestSilence = 5000000000;

    static void Join(Intervals& intervals, Long64_t first, Long64_t last)
    {
        auto next = intervals.upper_bound(first);
        if (next != intervals.begin() && std::prev(next)->second >= first) --next;
        while (next != intervals.end() && next->first <= last)
        {
            first = std::min(first, next->first);
            last = std::max(last, next->second);
            next = intervals.erase(next);
        }
        intervals.emplace_hint(next, first, last);
    }

    static Intervals::const_iterator FirstAfter(const Intervals& intervals, Long64_t time)
    {
        const auto next = intervals.upper_bound(time);
        return next != intervals.begin() && std::prev(next)->second > time ? std::prev(next) : next;
    }

    // Only counts a spill that was recorded, and not one from a corrupt time.
    void Count(const Intervals::value_type& spill)
    {
        Long64_t recorded = 0;
        for (auto part = FirstAfter(fRecorded, spill.first); part != fRecorded.end() && part->first < spill.second; ++part)
            recorded += std::min(part->second, spill.second) - std::max(part->first, spill.first);
        fClosedTime += recorded;
        if (recorded > 0) ++fSpills;
    }

    Long64_t fBefore = 0;
    Long64_t fAfter = 0;
    Intervals fClosed;
    Intervals fRecorded;
    std::array<Long64_t, 2> fEvents{}; // Times of the last two events
    ULong64_t fSpills = 0;
    Long64_t fClosedTime = 0;
    Long64_t fRecordedTime = 0;
};

#endif
