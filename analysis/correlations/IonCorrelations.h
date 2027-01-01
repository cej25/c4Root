#ifndef ION_CORRELATIONS_H
#define ION_CORRELATIONS_H

#include "FairTask.h"

#include <chrono>
#include <cstddef>
#include <initializer_list>
#include <memory>
#include <string>
#include <vector>

class FrsGate;

// Gate and target settings are applied during Init. FrsGate objects are borrowed.
class IonCorrelations : public FairTask
{
public:
    ~IonCorrelations() override;

    void SetGates(const std::vector<FrsGate*>& gates) { fGates = gates; }
    void RequireFrs(bool required = true) { fRequireFrs = required; }
    void CorrelateTargetStack(const std::string& target) { fTarget = target; }
    void CorrelateTarget(const std::string& target) { CorrelateTargetStack(target); }
    void CorrelateImplants() { fUseImplants = true; }
    void CorrelateImplantBetas(std::chrono::nanoseconds window);
    // Also pair betas with implants that arrive after them, and subtract those random pairs.
    void SubtractRandomBackground() { fSubtractBackground = true; }
    // Only use decays between beam spills, off by default. Spills are found from the implants, and the
    // time from before the first to after the last implant of a spill is left out. A pair counts only
    // if the same time on the other side of the implant is also between spills, so this includes
    // SubtractRandomBackground().
    void UseDecaysBetweenSpills(std::chrono::nanoseconds before = std::chrono::milliseconds{100},
                                std::chrono::nanoseconds after = std::chrono::milliseconds{300});
    // Also save every stopped ion with its betas and gammas to a small file of its own, whatever the
    // gates. New gates can then be applied to that file. Nearline only.
    void SaveIonTable(const std::string& path) { fTablePath = path; }
    // The same for an online run, as a series of small files in a folder of its own. New gates can be
    // applied to them while the run goes on. The oldest files are deleted to stay below the maximum size.
    void SaveLiveIonTable(const std::string& folder, std::size_t maximumMegabytes = 1000,
                          std::chrono::nanoseconds interval = std::chrono::seconds{30});
    // Cuts on noise in the decay detector, all off by default. PlotDecayNoise() shows what to cut.
    // Skip the decays of events with more than this many decay hits.
    void SkipNoisyEvents(std::size_t maximumDecayHits);
    // Skip decay hits on the strips marked -1 in a file with the format of AIDA_strips.txt.
    void SkipNoisyStrips(const std::string& path);
    void PlotDecayNoise() { fPlotNoise = true; }
    void CorrelateGammas(const std::string& detector);
    void CorrelateGammas(std::initializer_list<std::string> detectors);
    void CorrelateGammas(const std::string& first, const std::string& second)
    {
        CorrelateGammas({first, second});
    }
    void CorrelatePlastic() { fPlastic = true; }

    InitStatus Init() override;
    void Exec(Option_t*) override;
    void FinishTask() override;

protected:
    IonCorrelations(const char* name, bool online);

private:
    struct State;
    std::unique_ptr<State> fState; //! Runtime branches, histograms and implant history
    std::vector<FrsGate*> fGates; //! Borrowed PID gates
    std::vector<std::string> fGammas;
    std::string fTarget;
    std::string fTablePath;
    std::string fLiveTableFolder;
    std::size_t fLiveTableMegabytes = 0;
    std::chrono::nanoseconds fLiveTableInterval{0};
    std::string fNoisyStripPath;
    std::size_t fMaximumDecayHits = 0;
    std::chrono::nanoseconds fBetaWindow{0}; //! Configured implant-to-beta interval
    std::chrono::nanoseconds fBeforeSpill{0}; //! Left out before the first implant of a spill
    std::chrono::nanoseconds fAfterSpill{0}; //! Left out after the last implant of a spill
    bool fBetweenSpills = false;
    bool fUseBetas = false;
    bool fUseImplants = false;
    bool fSubtractBackground = false;
    bool fPlastic = false;
    bool fSkipNoisyEvents = false;
    bool fSkipNoisyStrips = false;
    bool fPlotNoise = false;
    bool fRequireFrs = true;
    bool fOnline;

    ClassDefOverride(IonCorrelations, 0);
};

#endif
