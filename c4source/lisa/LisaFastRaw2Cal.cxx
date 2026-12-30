/******************************************************************************
 *   Copyright (C) 2024 GSI Helmholtzzentrum für Schwerionenforschung GmbH    *
 *   Copyright (C) 2024 Members of HISPEC/DESPEC Collaboration                *
 *                                                                            *
 *             This software is distributed under the terms of the            *
 *                 GNU General Public Licence (GPL) version 3,                *
 *                    copied verbatim in the file "LICENSE".                  *
 *                                                                            *
 * In applying this license GSI does not waive the privileges and immunities  *
 * granted to it by virtue of its status as an Intergovernmental Organization *
 * or submit itself to any jurisdiction.                                      *
 ******************************************************************************/

#include "LisaFastRaw2Cal.h"

#include "FairRootManager.h"
#include "FairRunOnline.h"
#include "TClonesArray.h"
#include "TLisaFastConfiguration.h"
#include "TamexFineTimeCalibration.h"
#include "TamexPulseBuilder.h"
#include "TamexRawData.h"
#include "c4Logger.h"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace
{
constexpr std::size_t channels_per_board = tamex::Tamex4Format::channel_count;
constexpr std::size_t max_boards = 12; // Standard TAMEX unpacker capacity
constexpr std::int64_t epoch_ns = 10240;
constexpr std::int64_t epoch_range = std::int64_t{1} << 28; // the epoch counter restarts after 45.8 minutes

double Time(const tamex::TimedEdge& edge) { return edge.coarse * 5.0 - edge.fine_ns; }
std::int64_t Epoch(const tamex::TimedEdge& edge) { return edge.epoch * epoch_ns; }

double ToT(const tamex::PairedPulse& pulse)
{
    // A pulse can end after the epoch counter has restarted.
    const auto epochs = (pulse.trail.epoch - pulse.lead.epoch) & tamex::Tamex4Format::epoch_mask;
    return static_cast<double>(epochs * epoch_ns)
         + (pulse.trail.coarse - pulse.lead.coarse) * 5.0 - (pulse.trail.fine_ns - pulse.lead.fine_ns);
}
}

struct LisaFastRaw2Cal::Pulse
{
    tamex::PairedPulse edges;
    double run_time;
};

LisaFastRaw2Cal::LisaFastRaw2Cal()
    : LisaFastRaw2Cal("LisaFastRaw2Cal", 1)
{
}

LisaFastRaw2Cal::LisaFastRaw2Cal(const TString& name, Int_t verbose)
    : FairTask(name, verbose)
    , lisafast_configuration(TLisaFastConfiguration::GetInstance())
    , fcal_data(new TClonesArray("LisaFastCalData"))
{
}

LisaFastRaw2Cal::~LisaFastRaw2Cal()
{
    delete fcal_data;
}

void LisaFastRaw2Cal::DoFineTimeCalOnline(const TString& output_file, std::uint64_t events_to_collect)
{
    fFineTimeOutput = output_file;
    fEventsToCollect = events_to_collect;
}

InitStatus LisaFastRaw2Cal::Init()
{
    FairRootManager* mgr = FairRootManager::Instance();
    c4LOG_IF(fatal, NULL == mgr, "FairRootManager not found");

    fBoards = mgr->InitObjectAs<std::vector<TamexRawData> const*>("LisaTamexData");
    if (!fBoards)
    {
        c4LOG(error, "Branch LisaTamexData not found. LisaReader makes it from a TAMEX input");
        return kFATAL;
    }

    if (fEventsToCollect > 0)
    {
        fFineCounts.resize(max_boards * channels_per_board);
    }
    else if (!fFineTimeInput.IsNull())
    {
        try
        {
            fFineTimes = tamex::ReadFineTimeHistograms(fFineTimeInput, max_boards);
        }
        catch (const std::runtime_error& error)
        {
            c4LOG(error, "LISA TAMEX fine-time calibration: " << error.what());
            return kFATAL;
        }
        fCalibrationReady = true;
        c4LOG(info, "LISA TAMEX fine-time calibration read from " << fFineTimeInput);
    }
    else
    {
        c4LOG(error, "Give a fine-time calibration with SetInputFileFineTimeHistos or DoFineTimeCalOnline");
        return kFATAL;
    }

    c4LOG_IF(error, !lisafast_configuration->MappingLoaded(), "No map of LISA's fast detectors: every hit will be skipped");
    fLaBr = lisafast_configuration->LaBr_Mapping();
    for (const auto& [address, info] : lisafast_configuration->Diamond_Mapping())
        fDiamonds[address] = {info.first.first, info.first.second.first, info.first.second.second};
    fLastEpoch.assign(max_boards, -1);

    mgr->Register("LisaFastCalData", "LisaFastCalDataFolder", fcal_data, !fOnline);
    fcal_data->Clear();

    return kSUCCESS;
}

void LisaFastRaw2Cal::CollectFineTimes()
{
    for (const auto& board : *fBoards)
    {
        if (board.Board() >= max_boards) continue;
        for (const auto& word : board.Words())
        {
            if (word.kind != TamexRawWord::Edge || !word.leading || (word.flags & TamexRawWord::InvalidFine)) continue;
            ++fFineCounts[board.Board() * channels_per_board + word.channel][word.fine];
        }
    }
}

void LisaFastRaw2Cal::CalculateFineTimes()
{
    fFineTimes.clear();
    for (const auto& counts : fFineCounts)
    {
        tamex::FineTimeCalibration<> calibration;
        calibration.SetCounts(counts);
        calibration.Calculate();
        fFineTimes.push_back(calibration.Times());
    }
    fCalibrationReady = true;
    c4LOG(info, "LISA TAMEX fine-time calibration made from " << fEventsCollected << " events");

    if (fFineTimeOutput.IsNull()) return;
    try
    {
        tamex::WriteFineTimeHistograms(fFineTimeOutput, fFineCounts);
        c4LOG(info, "Fine-time histograms written to " << fFineTimeOutput);
    }
    catch (const std::runtime_error& error)
    {
        c4LOG(error, "LISA TAMEX fine-time calibration: " << error.what());
    }
}

void LisaFastRaw2Cal::Exec(Option_t*)
{
    if (!fCalibrationReady)
    {
        // The first events only make the calibration. Hits start with the event after them.
        CollectFineTimes();
        if (++fEventsCollected == fEventsToCollect) CalculateFineTimes();
        return;
    }

    fHits.clear();
    for (const auto& board : *fBoards) BuildHits(board);

    std::sort(fHits.begin(), fHits.end(),
        [](const LisaFastCalData& a, const LisaFastCalData& b) { return a.Get_run_time() < b.Get_run_time(); });
    for (const auto& hit : fHits) new ((*fcal_data)[fcal_data->GetEntriesFast()]) LisaFastCalData(hit);

    if (ApplyMultiplicityCondition) FairRunOnline::Instance()->MarkFill(CountMultiplicity() >= MultiplicityGate);
}

// Each detector has a fast channel (odd) and a slow one (the next). Their pulses are paired in time order.
void LisaFastRaw2Cal::BuildHits(const TamexRawData& board)
{
    if ((board.Board() + 1) * channels_per_board > fFineTimes.size())
    {
        c4LOG(error, "No fine-time calibration for TAMEX board " << board.Board());
        return;
    }

    std::array<std::vector<Pulse>, channels_per_board> pulses;
    const auto fine_time = [&](std::uint16_t channel, std::uint32_t fine)
    {
        return fFineTimes[board.Board() * channels_per_board + channel][fine];
    };

    tamex::LegacyPulseBuilder builder;
    for (const auto& word : board.Words())
    {
        builder.Process(word, true, fine_time, [&](const tamex::PairedPulse& pulse)
        {
            const auto& lead = pulse.lead;
            pulses[pulse.channel].push_back({pulse, RunTime(board.Board(), lead.epoch, lead.coarse, lead.fine_ns)});
        });
    }

    for (std::size_t channel = 1; channel + 1 < channels_per_board; channel += 2)
    {
        const auto& fast = pulses[channel];
        const auto& slow = pulses[channel + 1];
        if (fast.size() != slow.size())
        {
            // It is not known which pulses belong together.
            fNUnpaired += fast.size() + slow.size();
            continue;
        }
        for (std::size_t i = 0; i < fast.size(); i++) AddHit(board, fast[i], slow[i]);
    }
}

// Time in ns since the first pulse of the run. It goes on when the epoch counter restarts.
double LisaFastRaw2Cal::RunTime(std::size_t board, std::uint32_t epoch, std::uint16_t coarse, double fine)
{
    constexpr std::int64_t backwards = std::int64_t{1} << 20; // pulses are out of order by far less than these 10 s
    auto& last = fLastEpoch[board];
    if (last < 0)
    {
        last = fLatestEpoch / epoch_range * epoch_range + epoch;
    }
    else
    {
        auto step = static_cast<std::int64_t>(epoch) - last % epoch_range;
        if (step < -backwards) step += epoch_range;
        else if (step > epoch_range - backwards) step -= epoch_range;
        last += step;
    }
    fLatestEpoch = last;

    const double time = coarse * 5.0 - fine;
    if (fFirstEpoch < 0)
    {
        fFirstEpoch = last;
        fFirstTime = time;
    }
    return static_cast<double>((last - fFirstEpoch) * epoch_ns) + (time - fFirstTime);
}

void LisaFastRaw2Cal::AddHit(const TamexRawData& board, const Pulse& fast, const Pulse& slow)
{
    const auto& f = fast.edges;
    const auto& s = slow.edges;
    const std::pair<int, int> address{board.Board(), (f.channel + 1) / 2};

    int detector_type = -1; // 0 = LaBr, 1 = diamond
    int detector_id = -1;
    int layer = -1, x = -1, y = -1;
    if (const auto labr = fLaBr.find(address); labr != fLaBr.end() && labr->second != -1)
    {
        detector_type = 0;
        detector_id = labr->second;
    }
    else if (const auto diamond = fDiamonds.find(address); labr == fLaBr.end() && diamond != fDiamonds.end())
    {
        detector_type = 1;
        layer = diamond->second[0];
        x = diamond->second[1];
        y = diamond->second[2];
    }
    else
    {
        fNUnmapped++;
        return;
    }

    // An epoch of 0 means that the board sent none.
    if (f.lead.epoch == 0 || f.trail.epoch == 0 || s.lead.epoch == 0 || s.trail.epoch == 0) return;

    // Only the LaBr detectors are shifted in time.
    const double shift = detector_type == 0 ? lisafast_configuration->GetTimeshiftCoefficient(detector_id) : 0;

    const double slow_ToT = ToT(s);
    double energy = slow_ToT;
    std::vector<double> a;
    if (detector_type == 0 ? lisafast_configuration->GetLaBrCalibration(detector_id, a)
                           : lisafast_configuration->GetDiamondCalibration(layer, x, y, a))
    {
        energy = a.at(0) + a.at(1) * slow_ToT + a.at(2) * slow_ToT * slow_ToT;
    }

    fHits.emplace_back(
        board.Trigger(), board.Board(), address.second, fast.run_time + shift,
        detector_type, detector_id, layer, x, y,
        Epoch(s.lead), Time(s.lead), Epoch(s.trail), Time(s.trail),
        Epoch(f.lead), Time(f.lead) + shift, Epoch(f.trail), Time(f.trail) + shift,
        ToT(f), slow_ToT, energy);
    fNHits++;
}

// The largest number of hits within 1 us of each other. Auxiliary signals are left out.
int LisaFastRaw2Cal::CountMultiplicity() const
{
    int largest = 0;
    for (const auto& first : fHits)
    {
        if (lisafast_configuration->IsDetectorAuxilliary(first.Get_detector_id())) continue;
        int multiplicity = 0;
        for (const auto& other : fHits)
        {
            if (lisafast_configuration->IsDetectorAuxilliary(other.Get_detector_id())) continue;
            const double difference = static_cast<double>(first.Get_fast_lead_epoch() - other.Get_fast_lead_epoch())
                                    + (first.Get_fast_lead_time() - other.Get_fast_lead_time());
            if (std::abs(difference) < 1e3) multiplicity++; // counts the hit itself too
        }
        largest = std::max(largest, multiplicity);
    }
    return largest;
}

void LisaFastRaw2Cal::PrintDetectorMap()
{
    if (!lisafast_configuration->MappingLoaded()) c4LOG(info, "Detector map is not loaded.");
    for (const auto& [address, id] : lisafast_configuration->LaBr_Mapping())
        std::cout << "TAMEX board " << address.first << " channel " << address.second << ": LaBr " << id << "\n";
    for (const auto& [address, info] : lisafast_configuration->Diamond_Mapping())
        std::cout << "TAMEX board " << address.first << " channel " << address.second << ": diamond layer " << info.first.first
                  << " x " << info.first.second.first << " y " << info.first.second.second << "\n";
}

void LisaFastRaw2Cal::PrintDetectorCal()
{
    if (!lisafast_configuration->CalibrationCoefficientsLoaded()) c4LOG(info, "Calibration is not loaded.");
    const auto print = [](const std::vector<double>& a)
    {
        std::cout << " a0 " << a.at(0) << " a1 " << a.at(1) << " a2 " << a.at(2) << "\n";
    };
    for (const auto& [id, a] : lisafast_configuration->LaBrCalibrationCoefficients())
    {
        std::cout << "LaBr " << id << ":";
        print(a);
    }
    for (const auto& [position, a] : lisafast_configuration->DiamondCalibrationCoefficients())
    {
        std::cout << "Diamond layer " << std::get<0>(position) << " x " << std::get<1>(position) << " y " << std::get<2>(position) << ":";
        print(a);
    }
}

void LisaFastRaw2Cal::FinishEvent()
{
    fcal_data->Clear();
}

void LisaFastRaw2Cal::FinishTask()
{
    c4LOG_IF(warn, !fCalibrationReady && fEventsToCollect > 0, "Only " << fEventsCollected << " of the " << fEventsToCollect
             << " events for the fine-time calibration were read: no calibration and no hits");
    c4LOG(info, "Wrote " << fNHits << " hits. Not written: " << fNUnmapped << " hits with no detector in the map, "
             << fNUnpaired << " pulses with unequal numbers in the fast and slow channels.");
}

ClassImp(LisaFastRaw2Cal)
