#ifndef TargetHistory_H
#define TargetHistory_H

#include <algorithm>
#include <cstdint>
#include <deque>
#include <map>
#include <unordered_map>
#include <utility>
#include <vector>

// Hits in a strip detector, kept in time order and also sorted into small blocks of strips.
// Finding the hits that share a strip with another hit then only looks at the blocks which
// that hit touches, and not at everything stored.
//
// Hit must have a member called hit with time, dssd, minX, maxX, minY and maxY.
template<class Hit>
class TargetHistory
{
public:
    // Hits with equal times keep the order in which they were added.
    Hit& Add(Hit value)
    {
        const auto time = value.hit.time;
        auto& stored = fHits.emplace(time, Entry{std::move(value), fNext++})->second;
        const Item item{time, stored.order, &stored.value};
        ForEachBlock(BlocksOf(stored.value.hit), [&](std::uint64_t key, int, int) {
            auto& block = fBlocks[key];
            block.insert(std::upper_bound(block.begin(), block.end(), item), item);
        });
        return stored.value;
    }

    // The last stored hit from oldest up to just before target.time that shares strips with target.
    template<class Target>
    const Hit* Latest(const Target& target, std::int64_t oldest) const
    {
        if (fHits.empty()) return nullptr;
        const Item* latest = nullptr;
        ForEachBlock(BlocksOf(target), [&](std::uint64_t key, int, int) {
            const auto block = fBlocks.find(key);
            if (block == fBlocks.end()) return;
            const auto& items = block->second;
            for (auto item = std::lower_bound(items.begin(), items.end(), target.time, Before); item != items.begin();)
            {
                --item;
                if (item->time < oldest || (latest && *item < *latest)) return;
                if (!Overlaps(item->hit->hit, target)) continue;
                latest = &*item;
                return;
            }
        });
        return latest ? latest->hit : nullptr;
    }

    // All stored hits from oldest to newest that share strips with target, in time order.
    // The result is valid until the next call.
    template<class Target>
    const std::vector<Hit*>& Matching(const Target& target, std::int64_t oldest, std::int64_t newest)
    {
        fItems.clear();
        const auto range = BlocksOf(target);
        ForEachBlock(range, [&](std::uint64_t key, int x, int y) {
            const auto block = fBlocks.find(key);
            if (block == fBlocks.end()) return;
            const auto& items = block->second;
            for (auto item = std::lower_bound(items.begin(), items.end(), oldest, Before);
                 item != items.end() && item->time <= newest; ++item)
            {
                if (!Overlaps(item->hit->hit, target)) continue;
                // Two hits can share several blocks. Only the first one counts.
                const auto other = BlocksOf(item->hit->hit);
                if (x == std::max(range.minX, other.minX) && y == std::max(range.minY, other.minY))
                    fItems.push_back(*item);
            }
        });
        std::sort(fItems.begin(), fItems.end());
        fMatches.clear();
        for (const auto& item : fItems) fMatches.push_back(item.hit);
        return fMatches;
    }

    // Drop the hits outside [oldest, newest], after passing each one to finish.
    template<class Finish>
    void Prune(std::int64_t oldest, std::int64_t newest, Finish finish)
    {
        const auto drop = [&](auto first, auto last) {
            for (auto entry = first; entry != last; ++entry)
            {
                finish(entry->second.value);
                Unlist(entry->first, entry->second);
            }
            fHits.erase(first, last);
        };
        drop(fHits.upper_bound(newest), fHits.end());
        drop(fHits.begin(), fHits.lower_bound(oldest));
    }

    // Drop everything, after passing each hit to finish.
    template<class Finish>
    void Clear(Finish finish)
    {
        for (auto& [time, entry] : fHits) finish(entry.value);
        fHits.clear();
        fBlocks.clear();
    }

    template<class Target>
    static bool Overlaps(const Target& a, const Target& b)
    {
        return a.dssd == b.dssd
            && a.minX <= b.maxX && b.minX <= a.maxX
            && a.minY <= b.maxY && b.minY <= a.maxY;
    }

private:
    static constexpr int kBlockShift = 2; // Blocks of 4 x 4 strips

    struct Entry
    {
        Hit value;
        std::uint64_t order;
    };

    struct Item
    {
        std::int64_t time;
        std::uint64_t order;
        Hit* hit;

        bool operator<(const Item& other) const
        {
            return time != other.time ? time < other.time : order < other.order;
        }
    };

    struct Blocks
    {
        int dssd, minX, maxX, minY, maxY;
    };

    static bool Before(const Item& item, std::int64_t time) { return item.time < time; }

    template<class Target>
    static Blocks BlocksOf(const Target& hit)
    {
        return {static_cast<int>(hit.dssd),
                std::min(hit.minX, hit.maxX) >> kBlockShift, std::max(hit.minX, hit.maxX) >> kBlockShift,
                std::min(hit.minY, hit.maxY) >> kBlockShift, std::max(hit.minY, hit.maxY) >> kBlockShift};
    }

    template<class Function>
    static void ForEachBlock(const Blocks& blocks, Function function)
    {
        for (int x = blocks.minX; x <= blocks.maxX; ++x)
            for (int y = blocks.minY; y <= blocks.maxY; ++y)
                function((std::uint64_t(blocks.dssd & 0xFFFF) << 40) | (std::uint64_t(x & 0xFFFFF) << 20)
                             | std::uint64_t(y & 0xFFFFF), x, y);
    }

    void Unlist(std::int64_t time, const Entry& entry)
    {
        const Item item{time, entry.order, nullptr};
        ForEachBlock(BlocksOf(entry.value.hit), [&](std::uint64_t key, int, int) {
            auto& block = fBlocks[key];
            // Almost always the oldest one in the block
            block.erase(std::lower_bound(block.begin(), block.end(), item));
        });
    }

    std::multimap<std::int64_t, Entry> fHits;
    std::unordered_map<std::uint64_t, std::deque<Item>> fBlocks;
    std::uint64_t fNext = 0;
    std::vector<Item> fItems;
    std::vector<Hit*> fMatches;
};

#endif
