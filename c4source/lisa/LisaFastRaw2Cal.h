#ifndef LisaFastRaw2Cal_H
#define LisaFastRaw2Cal_H

#include "FairTask.h"
#include "LisaFastCalData.h"
#include "TString.h"

#include <array>
#include <cstdint>
#include <map>
#include <utility>
#include <vector>

class TamexRawData;
class TClonesArray;
class TLisaFastConfiguration;

// Turns the TAMEX words of LISA's fast detectors (LaBr and diamond), read by LisaReader, into calibrated hits.
class LisaFastRaw2Cal : public FairTask
{
    public:
        LisaFastRaw2Cal();
        LisaFastRaw2Cal(const TString& name, Int_t verbose);
        ~LisaFastRaw2Cal();

        void PrintDetectorMap();
        void PrintDetectorCal();

        // The fine-time calibration: read it from a file, or make it from the first events and save it.
        // One of the two is needed. Hits are only built once the calibration is ready.
        void SetInputFileFineTimeHistos(const TString& file) { fFineTimeInput = file; }
        void DoFineTimeCalOnline(const TString& output_file, std::uint64_t events_to_collect);

        InitStatus Init() override;
        void Exec(Option_t* option) override;
        void FinishEvent() override;
        void FinishTask() override;

        void SetOnline(Bool_t set_online) { fOnline = set_online; }
        void SetMultiplicityFilter(bool v, int s) { ApplyMultiplicityCondition = v; MultiplicityGate = s; }

    private:
        struct Pulse;

        void CollectFineTimes();
        void CalculateFineTimes();
        void BuildHits(const TamexRawData& board);
        void AddHit(const TamexRawData& board, const Pulse& fast, const Pulse& slow);
        double RunTime(std::size_t board, std::uint32_t epoch, std::uint16_t coarse, double fine);
        int CountMultiplicity() const;

        TLisaFastConfiguration const* lisafast_configuration = nullptr; //!
        const std::vector<TamexRawData>* fBoards = nullptr; //! LisaTamexData
        TClonesArray* fcal_data; //! LisaFastCalData
        std::map<std::pair<int, int>, int> fLaBr; //! (board, channel pair) -> detector
        std::map<std::pair<int, int>, std::array<int, 3>> fDiamonds; //! (board, channel pair) -> layer, x, y
        std::vector<LisaFastCalData> fHits; //! this event's hits, before they are sorted
        Bool_t fOnline = kFALSE;

        TString fFineTimeInput;
        TString fFineTimeOutput;
        std::uint64_t fEventsToCollect = 0;
        std::uint64_t fEventsCollected = 0;
        bool fCalibrationReady = false;
        std::vector<std::array<std::uint64_t, 1024>> fFineCounts; //! per board*33 + channel
        std::vector<std::array<double, 1024>> fFineTimes; //! per board*33 + channel, in ns

        std::vector<std::int64_t> fLastEpoch; //! per board, counting on past the wrap. -1: not seen yet
        std::int64_t fLatestEpoch = std::int64_t{1} << 28; //! of any board. One range up, so that it stays above 0
        std::int64_t fFirstEpoch = -1; //!
        double fFirstTime = 0; //! after fFirstEpoch, in ns

        bool ApplyMultiplicityCondition = false;
        int MultiplicityGate = 2;

        std::uint64_t fNHits = 0;
        std::uint64_t fNUnmapped = 0;
        std::uint64_t fNUnpaired = 0;

    public:
        ClassDefOverride(LisaFastRaw2Cal, 1);
};

#endif
