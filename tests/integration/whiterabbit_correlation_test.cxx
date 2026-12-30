// Build the whiterabbit_correlation_test target and run it in the configured c4Root environment.
#undef NDEBUG
#include <cassert>

#include "AidaHitData.h"
#include "BB7VmeCalData.h"
#include "DegasCalData.h"
#include "EventHeader.h"
#include "FairRootFileSink.h"
#include "FairRootManager.h"
#include "FairRunAna.h"
#include "FatimaVmeCalData.h"
#include "FrsHitData.h"
#include "WhiterabbitCorrelationNearline.h"
#include "bPlastTwinpeaksCalData.h"

#include "TClonesArray.h"
#include "TDirectory.h"
#include "TFile.h"
#include "TH1.h"
#include "TROOT.h"

#include <iostream>
#include <memory>
#include <vector>

namespace
{
constexpr Long64_t start = 1'700'000'000'000'000'000; // A real White Rabbit time in ns

// Entries of a histogram, all of them in the bin of value
void Check(const char* path, double value, int entries = 1)
{
    const auto* histogram = FairRootManager::Instance()->GetOutFile()->Get<TH1>((std::string("White Rabbit/") + path).c_str());
    assert(histogram && histogram->GetEntries() == entries);
    assert(histogram->GetBinContent(histogram->GetXaxis()->FindFixBin(value)) == entries);
}

bool Exists(const char* path)
{
    return FairRootManager::Instance()->GetOutFile()->Get<TH1>((std::string("White Rabbit/") + path).c_str());
}
}

int main()
{
    gROOT->SetBatch();
    FairRunAna run;
    run.SetSink(new FairRootFileSink("whiterabbit_correlation_test.root"));
    auto* manager = FairRootManager::Instance();

    auto* header = new EventHeader;
    auto* decays = new std::vector<AidaHit>;
    auto* implants = new std::vector<AidaHit>;
    auto* bb7 = new std::vector<BB7VmeDecayItem>;
    auto* vme = new std::vector<FatimaVmeTDCCalItem>;
    auto* frs = new std::vector<FrsHitItem>;
    auto* degas = new TClonesArray("DegasCalData");
    auto* plastic = new TClonesArray("bPlastTwinpeaksCalData");
    manager->Register("EventHeader.", "Test", header, false);
    manager->RegisterAny("AidaDecayHits", decays, false);
    manager->RegisterAny("AidaImplantHits", implants, false);
    manager->RegisterAny("BB7DecayData", bb7, false);
    manager->RegisterAny("FatimaVmeTDCCalData", vme, false);
    manager->RegisterAny("FrsHitData", frs, false);
    manager->Register("DegasCalData", "Test", degas, false);
    manager->Register("bPlastTwinpeaksCalData", "Test", plastic, false);

    const auto addDegas = [&](Long64_t time) { static_cast<DegasCalData*>(degas->ConstructedAt(degas->GetEntriesFast()))->Set_wr_t(time); };
    const auto addPlastic = [&](Long64_t time) { static_cast<bPlastTwinpeaksCalData*>(plastic->ConstructedAt(plastic->GetEntriesFast()))->Set_wr_t(time); };
    const auto clear = [&] {
        for (auto* hits : {decays, implants}) hits->clear();
        bb7->clear();
        vme->clear();
        frs->clear();
        degas->Clear();
        plastic->Clear();
    };

    {
        // Without AIDA, and one system that has no data in this run
        auto task = std::make_unique<WhiterabbitCorrelationNearline>();
        task->SetDetectorSystems({"bPlast", "Degas", "Fatima"});
        assert(task->Init() == kSUCCESS);
        header->SetTrigger(1);
        addPlastic(start + 100);
        addDegas(start);
        addDegas(start + 500); // Only the first hit of a system counts
        task->Exec("");
        clear();
        addPlastic(start + 100 + 5'000); // The other system has no hit, so there is no pair
        task->Exec("");
        clear();
        addPlastic(start + 30 + (Long64_t(1) << 32)); // Same time modulo 2^32 ns, but 4.3 s apart
        addDegas(start);
        task->Exec("");
        clear();

        auto* all = manager->GetOutFile()->Get<TH1>("White Rabbit/Trigger 1 & 3/h1_whiterabbit_correlation_bplast_ge");
        assert(all && all->GetBinContent(all->FindBin(100)) == 1);
        assert(all->GetBinContent(all->FindBin(30)) == 0);
        assert(all->GetBinContent(all->GetNbinsX() + 1) == 1); // Overflow
        // The first event has nothing to compare with
        auto* interval = manager->GetOutFile()->Get<TH1>("White Rabbit/Time Differences/h1_whiterabbit_dt_bplast");
        assert(interval && interval->GetEntries() == 2 && interval->GetBinContent(interval->FindBin(5'000)) == 1);
        assert(!Exists("Trigger 1 & 3/h1_whiterabbit_correlation_fatima_bplast"));
        assert(!Exists("Trigger 1 & 3/h1_whiterabbit_correlation_aida_bplast"));
        manager->GetOutFile()->Delete("White Rabbit;*");
    }

    auto task = std::make_unique<WhiterabbitCorrelationNearline>();
    task->SetDetectorSystems({"Aida", "bPlast", "Degas", "FatimaVme", "BB7", "Frs"});
    assert(task->Init() == kSUCCESS);
    header->SetTrigger(3);
    implants->emplace_back().Time = start + 14'000;
    frs->emplace_back().SetMetaData(start, 0, "", 0);
    addPlastic(start + 200);
    task->Exec(""); // An implant: compared with the FRS only
    clear();
    decays->emplace_back().Time = start + 1'020'000;
    addPlastic(start + 1'000'000);
    addDegas(start + 1'000'300);
    vme->emplace_back().SetAll(start + 1'000'500, 1, 0, 0);
    bb7->emplace_back().SetAll(start + 1'002'000, 1, 0, 0, 0);
    task->Exec("");
    clear();

    Check("Trigger 1 & 3/h1_whiterabbit_correlation_aida_frs", 14'000);
    Check("Trigger 1 & 3/h1_whiterabbit_correlation_bplast_frs", 200);
    Check("Trigger 1 & 3/h1_whiterabbit_correlation_aida_bplast", 20'000);
    Check("Trigger 3/h1_whiterabbit_trigger3_aida_bplast", 20'000);
    Check("Trigger 1/h1_whiterabbit_trigger1_aida_bplast", 0, 0);
    Check("Trigger 1 & 3/h1_whiterabbit_correlation_aida_germanium", 19'700);
    Check("Trigger 3/h1_whiterabbit_trigger3_bplast_ge", -300);
    Check("Trigger 3/h1_whiterabbit_trigger3_fatimavme_bplast", 500);
    Check("Trigger 1 & 3/h1_whiterabbit_correlation_bb7_bplast", 2'000);
    Check("Trigger 1 & 3/h1_whiterabbit_correlation_bb7_fatimavme", 1'500);
    Check("h1_whiterabbit_trigger", 3, 2);
    task->FinishTask();
    task.reset(); // Must leave the input alone

    std::cout << "All White Rabbit correlation tests passed" << std::endl;
}
