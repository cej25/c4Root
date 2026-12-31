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
    // Also save every stopped ion with its betas and gammas to a small file of its own, whatever the
    // gates. New gates can then be applied to that file. Nearline only.
    void SaveIonTable(const std::string& path) { fTablePath = path; }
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
    std::string fNoisyStripPath;
    std::size_t fMaximumDecayHits = 0;
    std::chrono::nanoseconds fBetaWindow{0}; //! Configured implant-to-beta interval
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
