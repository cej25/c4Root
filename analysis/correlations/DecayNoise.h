#ifndef DecayNoise_H
#define DecayNoise_H

#include "TDirectory.h"
#include "TH1.h"
#include "TH2.h"
#include "TString.h"

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <fstream>
#include <initializer_list>
#include <set>
#include <sstream>
#include <string>
#include <tuple>
#include <vector>

// Removes decay hits on noisy strips, then whole events that still have too many decay hits.
//
// Hit must have the members dssd, minX, maxX, minY and maxY.
class DecayNoise
{
public:
    // Reads the strips marked -1 in a file like AIDA_strips.txt: DSSD, X or Y, strip, -1.
    // DSSD -1 or strip -1 means all of them. Energy thresholds in the file are not used.
    // Returns an empty string, or what is wrong with the file.
    std::string LoadStrips(const std::string& path)
    {
        std::ifstream file(path);
        if (!file) return "cannot open " + path;
        std::string text;
        for (int number = 1; std::getline(file, text); ++number)
        {
            std::istringstream line(text.substr(0, text.find('#')));
            if ((line >> std::ws).eof()) continue;
            int dssd = 0, strip = 0;
            char side = 0;
            double threshold = 0;
            const bool read = static_cast<bool>(line >> dssd >> side >> strip >> threshold);
            side = std::toupper(static_cast<unsigned char>(side));
            if (!read || (side != 'X' && side != 'Y') || dssd == 0 || dssd < -1 || strip < -1)
                return "line " + std::to_string(number) + " of " + path + " should have a DSSD, X or Y, a strip and -1";
            if (threshold < 0) fStrips.emplace(dssd, side, strip);
        }
        if (fStrips.empty()) return "no strip is marked -1 in " + path;
        return {};
    }

    // Zero means no limit.
    void SetMaximumHits(std::size_t hits) { fMaximumHits = hits; }

    void Book(TDirectory* directory)
    {
        TDirectory::TContext context(directory);
        fHitsPerEvent = new TH1D("decay_hits_per_event", "Decay hits per event;Decay hits;Events", 2000, 0.5, 2000.5);
        fStripX = new TH2D("decay_strip_x", "Decay hits that are kept;X strip;DSSD", 512, -0.5, 511.5, 10, 0.5, 10.5);
        fStripY = new TH2D("decay_strip_y", "Decay hits that are kept;Y strip;DSSD", 512, -0.5, 511.5, 10, 0.5, 10.5);
        for (TH1* histogram : std::initializer_list<TH1*>{fHitsPerEvent, fStripX, fStripY})
            histogram->SetDirectory(directory);
    }

    template<class Hit>
    void Clean(std::vector<Hit>& hits)
    {
        if (hits.empty()) return;
        ++fEvents;
        fHits += hits.size();
        if (!fStrips.empty())
        {
            const auto noisy = [this](const Hit& hit) {
                return AnyNoisy(hit.dssd, 'X', hit.minX, hit.maxX) || AnyNoisy(hit.dssd, 'Y', hit.minY, hit.maxY);
            };
            const auto kept = std::remove_if(hits.begin(), hits.end(), noisy);
            fStripHits += hits.end() - kept;
            hits.erase(kept, hits.end());
            if (hits.empty()) return;
        }
        if (fHitsPerEvent) fHitsPerEvent->Fill(hits.size());
        if (fMaximumHits > 0 && hits.size() > fMaximumHits)
        {
            ++fNoisyEvents;
            fNoisyEventHits += hits.size();
            hits.clear();
        }
        if (!fHitsPerEvent) return;
        for (const auto& hit : hits)
        {
            for (int strip = hit.minX; strip <= hit.maxX; ++strip) fStripX->Fill(strip, hit.dssd);
            for (int strip = hit.minY; strip <= hit.maxY; ++strip) fStripY->Fill(strip, hit.dssd);
        }
    }

    // Counts the implants whose decays are lost because every X or every Y strip is noisy.
    template<class Hit>
    void CountImplant(const Hit& hit)
    {
        ++fImplants;
        if (!fStrips.empty() && (AllNoisy(hit.dssd, 'X', hit.minX, hit.maxX) || AllNoisy(hit.dssd, 'Y', hit.minY, hit.maxY)))
            ++fLostImplants;
    }

    std::string Summary() const
    {
        const auto share = [](ULong64_t part, ULong64_t total) {
            return std::string(TString::Format("%llu of %llu (%.2f%%)", part, total, total ? 100. * part / total : 0.));
        };
        return "decay hits on noisy strips: " + share(fStripHits, fHits)
            + ", events with too many decay hits: " + share(fNoisyEvents, fEvents)
            + " with decay hits: " + share(fNoisyEventHits, fHits)
            + ". Stopped implants on noisy strips, whose decays are lost: " + share(fLostImplants, fImplants);
    }

private:
    bool IsNoisy(int dssd, char side, int strip) const
    {
        for (const int layer : {dssd, -1})
            for (const int number : {strip, -1})
                if (fStrips.count({layer, side, number})) return true;
        return false;
    }
    bool AnyNoisy(int dssd, char side, int first, int last) const
    {
        for (int strip = first; strip <= last; ++strip)
            if (IsNoisy(dssd, side, strip)) return true;
        return false;
    }
    bool AllNoisy(int dssd, char side, int first, int last) const
    {
        for (int strip = first; strip <= last; ++strip)
            if (!IsNoisy(dssd, side, strip)) return false;
        return true;
    }

    std::set<std::tuple<int, char, int>> fStrips; // DSSD, side, strip
    std::size_t fMaximumHits = 0;
    TH1D* fHitsPerEvent = nullptr; // Owned by their directory
    TH2D* fStripX = nullptr;
    TH2D* fStripY = nullptr;
    ULong64_t fEvents = 0;
    ULong64_t fNoisyEvents = 0;
    ULong64_t fHits = 0;
    ULong64_t fStripHits = 0;
    ULong64_t fNoisyEventHits = 0;
    ULong64_t fImplants = 0;
    ULong64_t fLostImplants = 0;
};

#endif
