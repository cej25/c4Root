// Build the despec_hits_test target and run it in the configured c4Root environment.
#undef NDEBUG
#include <cassert>

#include "BGOTwinpeaksCalData.h"
#include "DegasBGONearlineSpectra.h"
#include "DegasCalData.h"
#include "EventHeader.h"
#include "FairRootFileSink.h"
#include "FairRootManager.h"
#include "FairRunAna.h"
#include "FatimaRaw2Cal.h"
#include "FatimaTwinpeaksCalData.h"
#include "FatimaTwinpeaksData.h"
#include "TBGOTwinpeaksConfiguration.h"
#include "TClonesArray.h"
#include "TDegasConfiguration.h"
#include "TFatimaTwinpeaksConfiguration.h"
#include "TFile.h"
#include "TH1.h"
#include "TbPlastConfiguration.h"
#include "TimeMachineData.h"
#include "bPlastRaw2Cal.h"
#include "bPlastTwinpeaksCalData.h"
#include "bPlastTwinpeaksData.h"

#include <cmath>
#include <fstream>
#include <iostream>
#include <string>

namespace
{
std::string Write(const std::string& name, const std::string& text)
{
    std::ofstream(name) << text;
    return name;
}

// The fast channel of a detector is 2n-1 and the slow one 2n.
void AddPair(TClonesArray& hits, int channel, unsigned epoch, unsigned coarse)
{
    for (int side = 1; side >= 0; --side)
        new (hits[hits.GetEntriesFast()]) FatimaTwinpeaksData(1, 0, 2 * channel - side, 0, epoch, 0, 0,
            epoch, coarse, 0, epoch, coarse + 20, 0, 0x100, 1000);
}

void TestFatima()
{
    TFatimaTwinpeaksConfiguration::SetDetectorConfigurationFile(Write("fatima_map.txt",
        "0 1 5\n0 2 -1\nTimeMachineU 0 3 20\nTimeMachineD 0 4 21\n"));

    auto* manager = FairRootManager::Instance();
    auto* raw = new TClonesArray("FatimaTwinpeaksData");
    manager->Register("FatimaTwinpeaksData", "Test", raw, false);
    FatimaRaw2Cal task;
    task.SetOnline(true);
    assert(task.Init() == kSUCCESS);
    auto* cal = static_cast<TClonesArray*>(manager->GetObject("FatimaTwinpeaksCalData"));
    auto* times = static_cast<TClonesArray*>(manager->GetObject("FatimaTimeMachineData"));
    assert(cal && times);

    AddPair(*raw, 1, 7, 100);  // detector 5
    AddPair(*raw, 2, 7, 100);  // mapped to -1
    AddPair(*raw, 9, 7, 100);  // not in the map
    AddPair(*raw, 3, 7, 2000); // 10000 ns into epoch 7
    AddPair(*raw, 4, 8, 100);  // 500 ns into epoch 8, so 740 ns later
    task.Exec("");

    std::cout << "FATIMA hits:";
    for (int i = 0; i < cal->GetEntriesFast(); ++i)
        std::cout << ' ' << static_cast<FatimaTwinpeaksCalData*>(cal->At(i))->Get_detector_id();
    std::cout << '\n';
    assert(cal->GetEntriesFast() == 3);
    assert(static_cast<FatimaTwinpeaksCalData*>(cal->At(0))->Get_detector_id() == 5);

    assert(times->GetEntriesFast() == 2);
    const double difference = static_cast<TimeMachineData*>(times->At(1))->Get_delayed_time()
                            - static_cast<TimeMachineData*>(times->At(0))->Get_undelayed_time();
    std::cout << "Time machine difference: " << difference << " ns\n";
    assert(std::abs(difference - 740) < 1e-3);
}

void AddPlastic(TClonesArray& hits, int board, int tdcChannel, unsigned coarse)
{
    new (hits[hits.GetEntriesFast()]) bPlastTwinpeaksData(1, board, tdcChannel, 0, 7, 0, 0,
        7, coarse, 0, 7, coarse + 20, 0, 0x500, 1000);
}

// A slow pulse goes with the fast one just before it. Fast pulses without a slow one have a branch of their own.
void TestPlastic()
{
    TbPlastConfiguration::SetDetectorMapFile(Write("bplast_map.txt",
        "0 1 1 U T\n0 2 2 U T\n0 3 3 U T\n1 1 65 D T\n"));
    auto* manager = FairRootManager::Instance();
    auto* raw = new TClonesArray("bPlastTwinpeaksData");
    manager->Register("bPlastTwinpeaksData", "Test", raw, false);
    bPlastRaw2Cal task;
    task.SetOnline(true);
    assert(task.Init() == kSUCCESS);
    auto* cal = static_cast<TClonesArray*>(manager->GetObject("bPlastTwinpeaksCalData"));
    auto* fastOnly = static_cast<TClonesArray*>(manager->GetObject("bPlastFastOnlyCalData"));
    assert(cal && fastOnly);

    AddPlastic(*raw, 0, 1, 100); // detector 1: the fast branch fires again after the ion
    AddPlastic(*raw, 0, 1, 180);
    AddPlastic(*raw, 0, 2, 102);
    AddPlastic(*raw, 0, 3, 100); // detector 2: two of each
    AddPlastic(*raw, 0, 3, 300);
    AddPlastic(*raw, 0, 4, 102);
    AddPlastic(*raw, 0, 4, 302);
    AddPlastic(*raw, 0, 5, 100); // detector 3: no slow pulse. The next one is from another board
    AddPlastic(*raw, 1, 1, 200); // detector 65: one of each
    AddPlastic(*raw, 1, 2, 202);
    task.Exec("");

    const int detectors[] = {1, 2, 2, 65};
    const double fast[] = {500, 500, 1500, 1000};
    std::cout << "bPlast hits: " << cal->GetEntriesFast() << '\n';
    assert(cal->GetEntriesFast() == 4);
    for (int i = 0; i < 4; ++i)
    {
        const auto* hit = static_cast<bPlastTwinpeaksCalData*>(cal->At(i));
        assert(hit->Get_detector_id() == detectors[i]);
        assert(hit->Get_fast_lead_time() == fast[i] && hit->Get_slow_lead_time() == fast[i] + 10);
    }

    const int lonely[] = {1, 3};
    const double lonelyTimes[] = {900, 500};
    std::cout << "bPlast hits without a slow pulse: " << fastOnly->GetEntriesFast() << '\n';
    assert(fastOnly->GetEntriesFast() == 2);
    for (int i = 0; i < 2; ++i)
    {
        const auto* hit = static_cast<bPlastTwinpeaksCalData*>(fastOnly->At(i));
        assert(hit->Get_detector_id() == lonely[i] && hit->Get_fast_lead_time() == lonelyTimes[i]);
        assert(hit->Get_fast_ToT() == 100 && hit->Get_slow_ToT() == 0 && hit->Get_slow_lead_epoch() == 0);
    }
    task.FinishEvent();
    assert(cal->GetEntriesFast() == 0 && fastOnly->GetEntriesFast() == 0);

    // Equal numbers, but the slow pulse is far from the fast one. Then a fast pulse alone in the event.
    raw->Clear();
    AddPlastic(*raw, 0, 1, 100);
    AddPlastic(*raw, 0, 2, 150);
    task.Exec("");
    assert(cal->GetEntriesFast() == 0 && fastOnly->GetEntriesFast() == 1);
    task.FinishEvent();
    raw->Clear();
    AddPlastic(*raw, 0, 1, 100);
    task.Exec("");
    assert(cal->GetEntriesFast() == 0 && fastOnly->GetEntriesFast() == 1);
}

void TestDegasBGO()
{
    TDegasConfiguration::SetDetectorConfigurationFile(Write("degas_map.txt", "0 1 1 0\n0 2 2 0\n"));
    TBGOTwinpeaksConfiguration::SetDetectorConfigurationFile(Write("bgo_map.txt", "0 1 1 0\n0 2 2 0\n"));

    auto* manager = FairRootManager::Instance();
    auto* degas = new TClonesArray("DegasCalData");
    auto* bgo = new TClonesArray("BGOTwinpeaksCalData");
    manager->Register("DegasCalData", "Test", degas, false);
    manager->Register("BGOTwinpeaksCalData", "Test", bgo, false);
    DegasBGONearlineSpectra task;
    assert(task.Init() == kSUCCESS);

    // One DEGAS hit in detector 1. The shield of detector 2 fires first, then the one of detector 1.
    auto* gamma = static_cast<DegasCalData*>(degas->ConstructedAt(0));
    gamma->Set_detector_id(1);
    gamma->Set_crystal_id(0);
    gamma->Set_channel_energy(500);
    gamma->Set_wr_t(100000);
    gamma->Set_absolute_event_time(100000 + TBGOTwinpeaksConfiguration::GetInstance()->Offset());
    for (int i = 0; i < 2; ++i)
    {
        auto* shield = static_cast<BGOTwinpeaksCalData*>(bgo->ConstructedAt(i));
        shield->Set_detector_id(2 - i);
        shield->Set_crystal_id(0);
        shield->Set_wr_t(100000);
    }
    task.Exec("");

    auto entries = [](const char* folder, const char* name) {
        auto* file = FairRootManager::Instance()->GetOutFile();
        auto* spectrum = file->Get<TH1>(Form("DEGAS-BGO/%s/%s", folder, name));
        assert(spectrum);
        return spectrum->GetEntries();
    };
    const double vetoed = entries("BGO veto true Degas spectra", "h1_degas_bgo_vetotrue_energy_1_0");
    std::cout << "DEGAS hits with their shield: " << vetoed << '\n';
    assert(vetoed == 1);
    assert(entries("BGO vetoed Degas spectra", "h1_degas_bgo_veto_energy_1_0") == 0);
}
}

int main()
{
    FairRunAna run;
    run.SetSink(new FairRootFileSink("despec_hits_test.root"));
    static EventHeader header;
    FairRootManager::Instance()->Register("EventHeader.", "EventHeader", &header, false);
    TestFatima();
    TestPlastic();
    TestDegasBGO();
}
