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
 ******************************************************************************
 *                       C.E. Jones, J.P. Bormans                             *
 *                              17.12.24                                      *
 ******************************************************************************/

#include "WhiterabbitCorrelation.h"

#include "AidaHitData.h"
#include "AnalysisTools.h"
#include "BB7VmeCalData.h"
#include "DegasCalData.h"
#include "EventHeader.h"
#include "FatimaTwinpeaksCalData.h"
#include "FatimaVmeCalData.h"
#include "FrsHitData.h"
#include "GermaniumCalData.h"
#include "bPlastTwinpeaksCalData.h"
#include "c4Logger.h"

#include "FairRootManager.h"
#include "FairRunOnline.h"
#include "TCanvas.h"
#include "TClonesArray.h"
#include "TDirectory.h"
#include "TFile.h"
#include "TFolder.h"
#include "TH1.h"
#include "THttpServer.h"

#include <algorithm>

namespace
{
struct PairSettings
{
    const char* first;
    const char* second;
    double range;    // Largest time difference shown, in ns
    bool byTrigger;  // Also make spectra for triggers 1 and 3
};

// The spectra show the time of the first system minus the time of the second.
const std::vector<PairSettings> kPairs{
    {"aida", "fatima", 5e4, true},
    {"aida", "fatimavme", 5e4, true},
    {"aida", "bplast", 5e4, true},
    {"aida", "germanium", 5e4, true},
    {"fatima", "fatimavme", 1e3, true},
    {"fatima", "bplast", 1e3, true},
    {"fatima", "germanium", 1e3, true},
    {"fatimavme", "bplast", 1e3, true},
    {"fatimavme", "germanium", 1e3, true},
    {"bplast", "germanium", 1e3, true},
    {"aida_implant", "frs", 5e4, false},
    {"fatima", "frs", 1e3, false},
    {"bplast", "frs", 1e3, false},
    {"germanium", "frs", 1e3, false},
    {"bb7", "frs", 1e3, false},
    {"bb7", "fatima", 5e3, false},
    {"bb7", "fatimavme", 5e3, false},
    {"bb7", "germanium", 5e3, false},
    {"bb7", "bplast", 5e3, false},
};

// Histogram names from before the systems were listed in one table
TString PairName(const PairSettings& pair)
{
    const TString first = pair.first;
    const TString second = pair.second;
    const bool shortGermanium = second == "germanium" && (first.BeginsWith("fatima") || first == "bplast");
    return (first == "aida_implant" ? TString("aida") : first) + "_" + (shortGermanium ? TString("ge") : second);
}

std::int64_t TimeOf(const AidaHit& hit) { return hit.Time; }

template<class Hit>
std::int64_t TimeOf(const Hit& hit) { return hit.Get_wr_t(); }

template<class Hit>
std::function<std::int64_t()> ReadVector(const char* branch)
{
    const auto* hits = FairRootManager::Instance()->InitObjectAs<const std::vector<Hit>*>(branch);
    if (!hits) return {};
    return [hits] { return hits->empty() ? 0 : TimeOf(hits->front()); };
}

template<class Hit>
std::function<std::int64_t()> ReadArray(const char* branch)
{
    const auto* hits = dynamic_cast<const TClonesArray*>(FairRootManager::Instance()->GetObject(branch));
    if (!hits || hits->GetClass() != Hit::Class()) return {};
    return [hits] {
        const auto* hit = hits->GetEntriesFast() > 0 ? static_cast<const Hit*>(hits->At(0)) : nullptr;
        return hit ? TimeOf(*hit) : 0;
    };
}

// All canvases show the same pairs in the same order.
void DrawCanvas(TDirectory* directory, const char* name, const char* title, const std::vector<TH1*>& histograms)
{
    if (histograms.empty()) return;
    directory->cd();
    auto* canvas = new TCanvas(name, title, 10, 10, 800, 700);
    const int columns = std::min<int>(histograms.size(), 5);
    canvas->Divide(columns, (histograms.size() + columns - 1) / columns);
    for (std::size_t i = 0; i < histograms.size(); ++i)
    {
        canvas->cd(i + 1);
        histograms[i]->Draw();
    }
    canvas->cd(0);
    directory->Append(canvas);
}
}

WhiterabbitCorrelation::WhiterabbitCorrelation(const TString& name, Int_t verbose, bool online)
    : FairTask(name, verbose), fOnline(online)
{
}

bool WhiterabbitCorrelation::AddSystem(const TString& name)
{
    const auto add = [this, &name](const char* key, const char* label, ReadTime read) {
        if (!read)
        {
            c4LOG(error, "White Rabbit correlations: no " << label << " data found for " << name << ", so it is left out");
            return;
        }
        const auto sameKey = [key](const System& system) { return system.key == key; };
        if (std::any_of(fSystems.begin(), fSystems.end(), sameKey))
        {
            c4LOG(warn, "White Rabbit correlations: " << label << " is already in use, so " << name << " is left out");
            return;
        }
        fSystems.push_back({key, label, std::move(read)});
    };

    if (name == "Aida")
    {
        add("aida", "AIDA", ReadVector<AidaHit>("AidaDecayHits"));
        add("aida_implant", "AIDA implant", ReadVector<AidaHit>("AidaImplantHits"));
    }
    else if (name == "Fatima") add("fatima", "FATIMA (TAMEX)", ReadArray<FatimaTwinpeaksCalData>("FatimaTwinpeaksCalData"));
    else if (name == "FatimaVme") add("fatimavme", "FATIMA (VME)", ReadVector<FatimaVmeTDCCalItem>("FatimaVmeTDCCalData"));
    else if (name == "bPlast") add("bplast", "bPlast", ReadArray<bPlastTwinpeaksCalData>("bPlastTwinpeaksCalData"));
    else if (name == "Degas") add("germanium", "DEGAS", ReadArray<DegasCalData>("DegasCalData"));
    else if (name == "Germanium") add("germanium", "Germanium", ReadArray<GermaniumCalData>("GermaniumCalData"));
    else if (name == "BB7") add("bb7", "BB7", ReadVector<BB7VmeDecayItem>("BB7DecayData"));
    else if (name == "Frs") add("frs", "FRS", ReadVector<FrsHitItem>("FrsHitData"));
    else return false;
    return true;
}

InitStatus WhiterabbitCorrelation::Init()
{
    auto* manager = FairRootManager::Instance();
    c4LOG_IF(fatal, !manager, "FairRootManager not found");

    fHeader = dynamic_cast<const EventHeader*>(manager->GetObject("EventHeader."));
    if (!fHeader)
    {
        c4LOG(error, "Branch EventHeader. not found");
        return kFATAL;
    }

    fSystems.clear();
    fPairs.clear();
    for (const auto& name : fSystemNames)
    {
        if (!AddSystem(name)) c4LOG(fatal, "Unknown detector system: " << name);
    }

    const TDirectory::TContext context(nullptr);
    if (fOnline)
    {
        auto* histograms = dynamic_cast<TFolder*>(manager->GetObject("Histograms"));
        if (!histograms)
        {
            c4LOG(error, "The Histograms folder was not found");
            return kFATAL;
        }
        fDirectory = new TDirectory("White Rabbit", "White Rabbit", "", nullptr);
        manager->Register("White Rabbit", "White Rabbit Directory", fDirectory, false); // For other tasks
        histograms->Add(fDirectory);
    }
    else
    {
        auto* file = manager->GetSink() ? manager->GetOutFile() : nullptr;
        if (!file)
        {
            c4LOG(error, "White Rabbit correlations need an output file");
            return kFATAL;
        }
        fDirectory = file->mkdir("White Rabbit");
    }
    BookHistograms();

    auto* run = fOnline ? FairRunOnline::Instance() : nullptr;
    if (auto* server = run ? run->GetHttpServer() : nullptr)
    {
        server->Register("", this);
        server->RegisterCommand("Reset_Whiterabbit_Histos", Form("/Objects/%s/->Reset_Histo()", GetName()));
    }
    return kSUCCESS;
}

void WhiterabbitCorrelation::BookHistograms()
{
    auto* allTriggers = fDirectory->mkdir("Trigger 1 & 3");
    auto* trigger1 = fDirectory->mkdir("Trigger 1");
    auto* trigger3 = fDirectory->mkdir("Trigger 3");
    auto* intervals = fDirectory->mkdir("Time Differences");

    const auto find = [this](const TString& key) {
        return std::find_if(fSystems.begin(), fSystems.end(), [&key](const System& system) { return system.key == key; });
    };
    std::vector<TH1*> drawn, drawn1, drawn3;
    for (const auto& settings : kPairs)
    {
        const auto first = find(settings.first);
        const auto second = find(settings.second);
        if (first == fSystems.end() || second == fSystems.end()) continue;

        const auto name = PairName(settings);
        const auto systems = first->label + " - " + second->label;
        const auto book = [&](TDirectory* directory, const char* stem, const TString& title) {
            return MakeTH1(directory, "I", Form("h1_whiterabbit_%s_%s", stem, name.Data()), title, 1000,
                           -settings.range, settings.range, "Time difference (" + systems + ") [ns]", kMagenta, kBlue + 2);
        };
        Pair pair{};
        pair.first = first - fSystems.begin();
        pair.second = second - fSystems.begin();
        pair.all = book(allTriggers, "correlation", systems + " WR dT");
        drawn.push_back(pair.all);
        if (settings.byTrigger)
        {
            pair.trigger1 = book(trigger1, "trigger1", "White Rabbit Trigger 1 " + systems);
            pair.trigger3 = book(trigger3, "trigger3", "White Rabbit Trigger 3 " + systems);
            drawn1.push_back(pair.trigger1);
            drawn3.push_back(pair.trigger3);
        }
        fPairs.push_back(pair);
    }

    for (auto& system : fSystems)
    {
        if (system.key.BeginsWith("aida") || system.key == "frs") continue;
        system.interval = MakeTH1(intervals, "I", "h1_whiterabbit_dt_" + system.key,
                                  "Time between successive WR times in " + system.label, 1000, 0, 5e5, "dT [ns]",
                                  kViolet, kBlue + 2);
    }
    fTrigger = MakeTH1(fDirectory, "I", "h1_whiterabbit_trigger", "White Rabbit Trigger ID", 5, 0, 5, "Trigger ID",
                       kRed - 3, kBlack);

    if (!fOnline) return;
    DrawCanvas(allTriggers, "c_whiterabbit_correlation", "White Rabbit Correlation", drawn);
    DrawCanvas(trigger1, "c_whiterabbit_trigger1", "White Rabbit Trigger 1", drawn1);
    DrawCanvas(trigger3, "c_whiterabbit_trigger3", "White Rabbit Trigger 3", drawn3);
}

void WhiterabbitCorrelation::Exec(Option_t*)
{
    for (auto& system : fSystems)
    {
        system.time = system.read();
        if (system.time <= 0 || system.time == system.lastTime) continue;
        if (system.interval && system.lastTime > 0) system.interval->Fill(system.time - system.lastTime);
        system.lastTime = system.time;
    }

    const auto trigger = fHeader->GetTrigger();
    for (const auto& pair : fPairs)
    {
        const auto first = fSystems[pair.first].time;
        const auto second = fSystems[pair.second].time;
        if (first <= 0 || second <= 0) continue;
        const auto difference = first - second;
        pair.all->Fill(difference);
        if (trigger == 1 && pair.trigger1) pair.trigger1->Fill(difference);
        if (trigger == 3 && pair.trigger3) pair.trigger3->Fill(difference);
    }
    fTrigger->Fill(trigger);
    ++fEvents;
}

void WhiterabbitCorrelation::Reset_Histo()
{
    if (!fDirectory) return;
    AnalysisTools_H::ResetHistogramsInDirectory(fDirectory);
    c4LOG(info, "White Rabbit histograms reset.");
}

void WhiterabbitCorrelation::FinishTask()
{
    if (!fDirectory) return;
    if (!fOnline)
    {
        const TDirectory::TContext context(fDirectory->GetMotherDir());
        fDirectory->Write();
    }
    c4LOG(info, "White Rabbit correlations: processed " << fEvents << " events.");
}

ClassImp(WhiterabbitCorrelation)
