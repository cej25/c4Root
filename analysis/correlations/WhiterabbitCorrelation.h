#ifndef WHITERABBIT_CORRELATION_H
#define WHITERABBIT_CORRELATION_H

#include "FairTask.h"

#include "TString.h"

#include <cstdint>
#include <functional>
#include <vector>

class EventHeader;
class TDirectory;
class TH1;

// White Rabbit time differences between the detector systems in an event, using the first
// hit of each system. Use WhiterabbitCorrelationOnline or WhiterabbitCorrelationNearline.
class WhiterabbitCorrelation : public FairTask
{
public:
    // "Aida", "Fatima", "FatimaVme", "bPlast", "Germanium" or "Degas", "BB7" and "Frs".
    // Only spectra between the chosen systems are made.
    void SetDetectorSystems(std::vector<TString> systems) { fSystemNames = std::move(systems); }

    InitStatus Init() override;
    void Exec(Option_t* option) override;
    void FinishTask() override;

    void Reset_Histo();

protected:
    WhiterabbitCorrelation(const TString& name, Int_t verbose, bool online);

private:
    using ReadTime = std::function<std::int64_t()>; // 0 if the system has no hit in this event

    // One White Rabbit time. AIDA has two, for implants and for decays.
    struct System
    {
        TString key;   // As used in the histogram names
        TString label; // As used in the titles
        ReadTime read;
        std::int64_t time = 0;
        std::int64_t lastTime = 0;
        TH1* interval = nullptr; // Time since the previous event with this system
    };

    struct Pair
    {
        std::size_t first;
        std::size_t second;
        TH1* all;
        TH1* trigger1;
        TH1* trigger3;
    };

    bool AddSystem(const TString& name);
    void BookHistograms();

    const bool fOnline;
    std::vector<TString> fSystemNames;
    std::vector<System> fSystems; //!
    std::vector<Pair> fPairs;     //!
    const EventHeader* fHeader = nullptr; //!
    TDirectory* fDirectory = nullptr;     //!
    TH1* fTrigger = nullptr;              //!
    Long64_t fEvents = 0;

    ClassDefOverride(WhiterabbitCorrelation, 0);
};

#endif
