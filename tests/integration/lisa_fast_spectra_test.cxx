// Build the lisa_fast_spectra_test target and run it in the configured c4Root environment.
// Fills the spectra of LISA's fast detectors (LaBr and diamond) from a few made-up hits, and checks the energies,
// multiplicities and time differences. Run it with "nearline" or "online", then "labr", "diamond" or "both",
// and optionally "reference" for time differences to one detector.
#undef NDEBUG
#include <cassert>

#include "EventHeader.h"
#include "FairLogger.h"
#include "FairRootFileSink.h"
#include "FairRootManager.h"
#include "FairRunOnline.h"
#include "FairTask.h"
#include "LisaFastCalData.h"
#include "LisaFastNearlineSpectra.h"
#include "LisaFastOnlineSpectra.h"
#include "TClonesArray.h"
#include "TDirectory.h"
#include "TFile.h"
#include "TFolder.h"
#include "TH1.h"
#include "THttpServer.h"
#include "TLisaFastConfiguration.h"
#include "TROOT.h"

#include <cmath>
#include <fstream>
#include <iostream>
#include <map>
#include <string>
#include <unistd.h>

namespace
{
// Every histogram, by its path
void Collect(TDirectory* directory, const std::string& path, std::map<std::string, TH1*>& histograms)
{
    for (TObject* object : *directory->GetList())
    {
        const std::string name = path + object->GetName();
        if (object->InheritsFrom("TDirectory")) Collect(static_cast<TDirectory*>(object), name + "/", histograms);
        else if (object->InheritsFrom("TH1")) histograms[name] = static_cast<TH1*>(object);
    }
}

template <typename Task>
FairTask* MakeTask(bool reference)
{
    auto* task = new Task();
    task->AddDeltaTEnergyGate(779, 344);
    if (reference)
    {
        task->AddRefLaBrForDeltaT(2);
        task->AddRefDiamondForDeltaT(1, 0, 0);
    }
    return task;
}
}

int main(int argc, char** argv)
{
    const std::string mode = argc > 1 ? argv[1] : "nearline", detectors = argc > 2 ? argv[2] : "both";
    const bool reference = argc > 3 && std::string(argv[3]) == "reference";
    const bool online = mode == "online", labr = detectors != "diamond", diamond = detectors != "labr";
    gROOT->SetBatch(true);
    fair::Logger::SetConsoleSeverity("error");

    {
        std::ofstream map("lisa_fast_spectra_test_map.txt");
        if (labr) map << "[LaBr]\n0 1 1\n0 2 2\n0 3 3\n";
        if (diamond) map << "[Diamond]\n1 1 1 0 0 500 A a\n1 2 1 1 0 500 B b\n1 3 2 1 1 500 C c\n";
    }
    TLisaFastConfiguration::SetDetectorConfigurationFile("lisa_fast_spectra_test_map.txt");
    TLisaFastConfiguration::SetEnergy_bin(1000);
    TLisaFastConfiguration::SetEnergy_min(0);
    TLisaFastConfiguration::SetEnergy_max(1000);
    TLisaFastConfiguration::SetSlowToT_bin(100);
    TLisaFastConfiguration::SetSlowToT_min(0);
    TLisaFastConfiguration::SetSlowToT_max(1000);
    TLisaFastConfiguration::SetFastToT_bin(100);
    TLisaFastConfiguration::SetFastToT_min(0);
    TLisaFastConfiguration::SetFastToT_max(100);
    TLisaFastConfiguration::SetdT_bin(4000);
    TLisaFastConfiguration::SetdT_min(-2000);
    TLisaFastConfiguration::SetdT_max(2000);
    TLisaFastConfiguration::SetEnergyGateWidth(20);

    FairRunOnline run;
    run.SetSink(new FairRootFileSink("lisa_fast_spectra_test.root"));
    auto* manager = FairRootManager::Instance();
    manager->Register("EventHeader.", "", new EventHeader(), false);
    auto* hits = new TClonesArray("LisaFastCalData");
    manager->Register("LisaFastCalData", "", hits, false);
    auto* folder = new TFolder("Histograms", "Histograms");
    if (online)
    {
        run.ActivateHttpServer(1, 0);
        manager->Register("Histograms", "", folder, false);
    }

    FairTask* task = online ? MakeTask<LisaFastOnlineSpectra>(reference) : MakeTask<LisaFastNearlineSpectra>(reference);
    task->InitTask();

    int entry = 0;
    const auto add = [&](double time, int type, int id, int layer, int x, int y, double energy)
    {
        // epochs of 0, so the time in the epoch is the time since the start
        new ((*hits)[entry++]) LisaFastCalData(1, type, 1, time, type, id, layer, x, y, 0, time, 0, time + 300, 0, time, 0, time + 20, 20, 300, energy);
    };
    // LaBr 1 with 779 keV 5 ns after LaBr 2 with 344 keV, and the same in the diamonds, with the later one in the next layer.
    // LaBr 3 and the third diamond follow 1 us later, in the next event.
    if (labr) add(100, 0, 2, -1, -1, -1, 344), add(105, 0, 1, -1, -1, -1, 779);
    if (diamond) add(200, 1, -1, 1, 0, 0, 344), add(207, 1, -1, 2, 1, 1, 779);
    task->ExecuteTask("");
    hits->Clear();
    entry = 0;
    if (labr) add(1105, 0, 3, -1, -1, -1, 500);
    if (diamond) add(1207, 1, -1, 1, 1, 0, 500);
    task->ExecuteTask("");

    std::map<std::string, TH1*> histograms;
    if (online)
    {
        auto* directory = dynamic_cast<TDirectory*>(folder->FindObject("LISA_FAST"));
        assert(directory);
        Collect(directory, "", histograms);
    }
    else Collect(manager->GetOutFile()->GetDirectory("LISA_FAST"), "", histograms);

    // The number of entries, and the mean to a bin width
    const auto check = [&](const std::string& name, int entries, double mean = 0)
    {
        const auto found = histograms.find(name);
        const bool ok = found != histograms.end() && found->second->GetEntries() == entries && (entries == 0 || std::abs(found->second->GetMean() - mean) <= 1);
        if (!ok) std::cerr << name << ": " << (found == histograms.end() ? "missing" : std::to_string(found->second->GetEntries()) + " entries, mean " + std::to_string(found->second->GetMean())) << std::endl;
        assert(ok);
    };
    // Time differences are those of a detector with every other one, or with the reference detector only.
    const std::string ref = reference ? "2" : "-1", diamondRef = reference ? "ref_100" : "ref_-1";
    if (labr)
    {
        check("LaBr/Energy_Spectra/h1_lisafast_energy_LaBr_1", 1, 779);
        check("LaBr/Energy_Spectra/h1_lisafast_energy_LaBr_2", 1, 344);
        check("LaBr/Time_Spectra/h1_lisafast_abs_time_LaBr_3", 1, 1105);
        check("LaBr/Hit_Pattern/h1_lisafast_event_multiplicity_LaBr", 2, 1.5);
        const std::string event = "LaBr/dT_event_Coincidences/", window = "LaBr/dT_window_Coincidences/";
        const std::string gate = "_energy_gate_779_344";
        if (!online)
        {
            check(event + "h1_lisafast_dT_coin_LaBr", reference ? 1 : 2, reference ? 5 : 0);
            check(event + "h1_lisafast_dT_det_1_to_" + ref + "_LaBr", 1, 5);
            check(event + "dT_event_Gates/h1_lisafast_deltaT_global" + gate, 1, 5);
            check(window + "h1_lisafast_dTw_coin_labr", reference ? 2 : 3, reference ? 505 : 670);
            check(window + "dTw_event_Gates_LaBr/h1_lisafast_dTw_global" + gate, 1, 5);
        }
        else if (reference) // the online task shows the LaBr time differences only with a reference
        {
            check(event + "h1_lisafast_dT_1_to_2_LaBr", 1, 5);
            check(event + "dT_event_Gates/deltaT_rel_2" + gate + "/h1_lisafast_dT_1_to_2" + gate + "_LaBr", 1, 5);
            check(window + "h1_lisafast_dTw_coin_labr", 2, 505);
        }
    }
    if (diamond)
    {
        check("Diamond/Energy_Spectra/h1_lisafast_energy_Diamond_layer_2", 1, 779);
        check("Diamond/Energy_Spectra/Layer_1/h1_lisafast_energy_Diamond_B_b_110", 1, 500);
        check("Diamond/Hit_Pattern/h1_lisafast_event_multiplicity_Diamond", 2, 1.5);
        const std::string folderName = online ? "Diamond/Coincidences/" : "Diamond/Diamond_Coincidences/";
        const std::string event = folderName + "dT_event_Coincidences/", window = folderName + "dT_window_Coincidences/";
        check(event + "h1_lisafast_deltaT_coin_Diamond_" + diamondRef, reference ? 1 : 2, reference ? 7 : 0);
        check(event + "Single_Diamond/h1_lisafast_deltaT_Diamond_C_c_" + diamondRef + "_211", 1, 7);
        check(window + "h1_lisafast_dTw_coin_Diamond_" + diamondRef, reference ? 2 : 3, reference ? 507 : 671.3);
        // One pair has 400 to 500 keV and 700 to 900 keV. The map is symmetric.
        if (online) check(window + "h2_Diamond_det_coincidence_dTw_gated", 2, 2.5);
        else
        {
            check("Diamond/Layer_Coincidences/dT_event_Coincidences/h1_lisafast_deltaT_Layer_2", 1, 7);
            check("Diamond/Layer_Coincidences/dT_window_Coincidences/h1_lisafast_dTw_coin_Layer", 2, 503.5);
        }
    }
    assert(labr == (histograms.count("LaBr/Energy_Spectra/h1_lisafast_energy_LaBr_1") > 0));
    assert(diamond == (histograms.count("Diamond/Energy_Spectra/h1_lisafast_energy_Diamond_layer_1") > 0));
    std::cout << "LISA fast spectra checks passed: " << mode << ", " << detectors << std::endl;
    _exit(0);
}
