// Time cuts on gammas in the DEGAS and FATIMA spectra, online and nearline, with made-up events.
// Build the gamma_time_cuts_test target and run it in the configured c4Root environment.
#undef NDEBUG
#include <cassert>

#include "DegasCalData.h"
#include "DegasNearlineSpectra.h"
#include "DegasOnlineSpectra.h"
#include "EventHeader.h"
#include "FairRootFileSink.h"
#include "FairRootManager.h"
#include "FairRunOnline.h"
#include "FatimaNearlineSpectra.h"
#include "FatimaOnlineSpectra.h"
#include "FatimaTwinpeaksCalData.h"
#include "FrsDegasCorrelations.h"
#include "FrsDegasCorrelationsNearline.h"
#include "FrsFatimaCorrelations.h"
#include "FrsFatimaCorrelationsNearline.h"
#include "FrsGate.h"
#include "FrsHitData.h"
#include "TClonesArray.h"
#include "TCutG.h"
#include "TDegasConfiguration.h"
#include "TFatimaTwinpeaksConfiguration.h"
#include "TFile.h"
#include "TFolder.h"
#include "TH1.h"
#include "TKey.h"
#include "TROOT.h"
#include "THttpServer.h"

#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <set>
#include <string>
#include <vector>

namespace
{
constexpr Long64_t ion = 1000000;   // White Rabbit time of the ion
constexpr double degasSci41 = 2000; // time of SC41 in the DEGAS readout
bool allGood = true;

void Check(const std::string& what, double value, double expected)
{
    const bool good = value == expected;
    allGood = allGood && good;
    std::cout << (good ? "ok     " : "WRONG  ") << what << ": " << value;
    if (!good) std::cout << ", expected " << expected;
    std::cout << '\n';
}

std::string Write(const std::string& name, const std::string& text)
{
    std::ofstream(name) << text;
    return name;
}

// A box in time and energy, as drawn around the prompt flash.
std::string WriteCut(const std::string& file, const char* name, double from, double to, double low, double high)
{
    TFile output(file.c_str(), "RECREATE");
    const double x[] = {from, to, to, from, from}, y[] = {low, low, high, high, low};
    TCutG cut(name, 5, x, y);
    cut.Write(name);
    return file;
}

// Finds a histogram in a folder in memory.
TH1* Find(TDirectory* directory, const std::string& name)
{
    TIter next(directory->GetList());
    while (auto* object = next())
    {
        if (auto* inner = dynamic_cast<TDirectory*>(object))
        {
            if (auto* found = Find(inner, name)) return found;
        }
        else if (name == object->GetName() && object->InheritsFrom(TH1::Class())) return static_cast<TH1*>(object);
    }
    return nullptr;
}

double Entries(TDirectory* directory, const std::string& name)
{
    auto* spectrum = directory ? Find(directory, name) : nullptr;
    if (!spectrum)
    {
        std::cout << "No histogram " << name << '\n';
        std::exit(1);
    }
    return spectrum->GetEntries();
}

// Objects that are in a folder more than once. ROOT deletes those twice at the end of a run and crashes.
int Repeated(TDirectory* directory)
{
    int repeated = 0;
    std::set<TObject*> seen;
    for (auto* object : *directory->GetList())
    {
        if (!seen.insert(object).second) ++repeated;
        else if (auto* inner = dynamic_cast<TDirectory*>(object)) repeated += Repeated(inner);
    }
    return repeated;
}

const std::vector<double> degasShift{0, 300, 290}, fatimaShift{0, 0, -6.8, 48};

// time: true time after SC41. The detector adds its own shift.
void AddDegas(TClonesArray* hits, int detector, double time, double energy)
{
    auto* hit = static_cast<DegasCalData*>(hits->ConstructedAt(hits->GetEntriesFast()));
    hit->Set_detector_id(detector);
    hit->Set_crystal_id(0);
    hit->Set_channel_energy(energy);
    hit->Set_channel_trigger_time(degasSci41 + time + (detector < 3 ? degasShift[detector] : 0));
    hit->Set_wr_t(ion);
    hit->Set_absolute_event_time(ion + time);
}

void AddFatima(TClonesArray* hits, int detector, double time, double energy)
{
    auto* hit = static_cast<FatimaTwinpeaksCalData*>(hits->ConstructedAt(hits->GetEntriesFast()));
    hit->Set_detector_id(detector);
    hit->Set_energy(energy);
    hit->Set_fast_lead_epoch(ion);
    hit->Set_fast_lead_time(time + (detector < 4 ? fatimaShift[detector] : 0));
    hit->Set_wr_t(ion);
    hit->Set_absolute_event_time(ion + time - (detector == 37 ? 100 : 0));
}

void TestConfiguration(bool withCut)
{
    TDegasConfiguration::SetDetectorConfigurationFile(Write("cuts_degas.txt", "0 1 1 0\n0 2 2 0\nSC41L_D 0 3 15 0\nSC41R_D 0 4 16 0\n"));
    TDegasConfiguration::SetDetectorTimeshiftsFile(Write("cuts_degas_shifts.txt", "1 0 300\n2 0 290\n"));
    TFatimaTwinpeaksConfiguration::SetDetectorConfigurationFile(
        Write("cuts_fatima.txt", "0 1 1\n0 2 2\n0 3 3\nSC41L_D 3 1 37\nSC41R_D 3 2 38\nFRS_ACCEPT 3 7 41\n"));

    Check("DEGAS, no cut file: gamma counted as flash", TDegasConfiguration::GetInstance()->IsInsidePromptFlashCut(0, 100), 0);
    Check("FATIMA, no cut file: gamma counted as flash", TFatimaTwinpeaksConfiguration::GetInstance()->IsInsidePromptFlashCut(0, 100), 0);

    // Two columns, as in config/s100: relative to detector 1. Three columns: every pair.
    for (const std::string text : {"# comment\n1 0\n2 -6.8\n3 48\n\n", "1 2 -6.8\n1 3 48\n2 3 54.8\n"})
    {
        TFatimaTwinpeaksConfiguration::SetDetectorTimeshiftsFile(Write("cuts_fatima_shifts.txt", text));
        TFatimaTwinpeaksConfiguration::Create();
        const auto* fatima = TFatimaTwinpeaksConfiguration::GetInstance();
        const auto shift = [&](int a, int b) { return std::round(fatima->GetTimeshiftCoefficient(a, b) * 1000) / 1000; };
        const std::string columns = text[0] == '#' ? "2 columns" : "3 columns";
        Check("FATIMA shift 1 to 2, " + columns, shift(1, 2), -6.8);
        Check("FATIMA shift 2 to 3, " + columns, shift(2, 3), 54.8);
        Check("FATIMA shift 3 to 2, " + columns, shift(3, 2), -54.8);
        Check("FATIMA shift 1 to SC41, " + columns, shift(1, 37), 0);
    }

    if (withCut) TDegasConfiguration::SetPromptFlashCut(WriteCut("cuts_degas_flash.root", "ge_prompt_flash_cut", -100, 500, 0, 1000));
    TFatimaTwinpeaksConfiguration::SetPromptFlashCutFile(WriteCut("cuts_fatima_flash.root", "fatima_prompt_flash_cut", -100, 100, 0, 2000));
    TDegasConfiguration::Create();
    TFatimaTwinpeaksConfiguration::Create();
}

template<class Task>
void Prepare(Task& task, double energy)
{
    task.AddGammaEnergyOfInterest(energy, 5);
    task.SetShortLifetimeCollectionWindow(5000);
    task.SetLongLifetimeCollectionWindow(1000, 10000);
    assert(task.Init() == kSUCCESS);
    task.Exec("");
}
}

// With any argument it only tests the DEGAS spectra, without a flash cut file.
int main(int argc, char**)
{
    gROOT->SetBatch(true);
    fair::Logger::SetConsoleSeverity("error");
    FairRunOnline run;
    run.SetSink(new FairRootFileSink("gamma_time_cuts_test.root"));
    run.ActivateHttpServer(1, 0);
    TestConfiguration(argc < 2);

    auto* manager = FairRootManager::Instance();
    manager->Register("EventHeader.", "", new EventHeader(), false);
    auto* folder = new TFolder("Histograms", "Histograms");
    manager->Register("Histograms", "", folder, false);
    auto* degas = new TClonesArray("DegasCalData");
    auto* fatima = new TClonesArray("FatimaTwinpeaksCalData");
    manager->Register("DegasCalData", "", degas, false);
    manager->Register("FatimaTwinpeaksCalData", "", fatima, false);
    auto* frs = new std::vector<FrsHitItem>;
    auto* multi = new std::vector<FrsMultiHitItem>;
    manager->RegisterAny("FrsHitData", frs, false);
    manager->RegisterAny("FrsMultiHitData", multi, false);

    // One ion. The gate is drawn around its TAC values without the angle correction (A/Q 2.5, corrected 2.7).
    // The multihit TDC gives others.
    auto& tac = frs->emplace_back();
    tac.SetMetaData(ion, 0, "", 0);
    Float_t four[4] = {};
    tac.SetIDs(0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 2.5f, 2.7f, 60, 0, 0, 0, 0, four, four);
    const std::vector<Float_t> one{1};
    multi->emplace_back().SetS2S4(one, one, one, one, one, one, one, one, one, one, one, one, one);
    WriteCut("cuts_gate.root", "cut_Z41_AoQs2s4", 2.4, 2.6, 59, 61);
    FrsGate online("online", "cuts_gate.root"), nearline("nearline", "cuts_gate.root");

    // Two gammas of the flash, a true pair of delayed gammas, and a pair after the long window.
    AddDegas(degas, 15, 0, 10);
    AddDegas(degas, 1, -300, 50); // delayed, but before SC41
    AddDegas(degas, 1, 50, 100);
    AddDegas(degas, 2, 80, 110);
    AddDegas(degas, 1, 1500, 200);
    AddDegas(degas, 2, 1500, 300);
    AddDegas(degas, 1, 12000, 400);
    AddDegas(degas, 2, 12000, 410);

    AddFatima(fatima, 37, 0, 10);
    AddFatima(fatima, 38, 0, 10);
    AddFatima(fatima, 41, 0, 10);
    AddFatima(fatima, 2, 50, 100);
    AddFatima(fatima, 3, 80, 110); // the shift of detector 3 takes this one out of the cut, unless it is corrected
    AddFatima(fatima, 2, 1500, 344);
    AddFatima(fatima, 3, 1500, 778);

    {
        DegasOnlineSpectra task;
        assert(task.Init() == kSUCCESS);
        task.Exec("");
        auto* spectra = static_cast<TDirectory*>(folder->FindObject("DEGAS"));
        Check("DEGAS online, energies after the cut", Entries(spectra, "h1_degas_energy_summed_vs_tsci41_cut"), argc < 2 ? 3 : 4);
        Check("DEGAS online, pairs after the cut", Entries(spectra, "h2_degas_energy_energy_sci41_cut"), argc < 2 ? 1 : 2);
    }
    {
        DegasNearlineSpectra task;
        assert(task.Init() == kSUCCESS);
        task.Exec("");
        auto* spectra = manager->GetOutFile()->GetDirectory("DEGAS");
        Check("DEGAS nearline, energies after the cut", Entries(spectra, "h1_degas_energy_summed_vs_tsci41_cut"), argc < 2 ? 3 : 4);
        Check("DEGAS nearline, pairs after the cut", Entries(spectra, "h2_degas_energy_energy_sci41_cut"), argc < 2 ? 1 : 2);
    }
    if (argc > 1)
    {
        std::cout << (allGood ? "Right without a cut file" : "WRONG without a cut file") << std::endl;
        std::_Exit(allGood ? 0 : 1);
    }
    {
        FatimaOnlineSpectra task;
        task.SetDetectorsToPlot({1, 2, 3});
        assert(task.Init() == kSUCCESS);
        task.Exec("");
        auto* spectra = static_cast<TDirectory*>(folder->FindObject("FATIMA"));
        Check("FATIMA online, energies after the cut", Entries(spectra, "h1_fatima_energy_summed_vs_tsci41_cut"), 2);
        Check("FATIMA online, pairs after the cut", Entries(spectra, "h2_fatima_energy_energy_sci41_cut"), 1);
    }
    {
        FatimaNearlineSpectra task;
        task.SetDetectorsToPlot({1, 2, 3});
        assert(task.Init() == kSUCCESS);
        task.Exec("");
        auto* spectra = manager->GetOutFile()->GetDirectory("FATIMA");
        Check("FATIMA nearline, energies after the cut", Entries(spectra, "h1_fatima_energy_summed_vs_tsci41_cut"), 2);
        Check("FATIMA nearline, pairs after the cut", Entries(spectra, "h2_fatima_energy_energy_sci41_cut"), 1);
    }

    const auto correlations = [&] { return static_cast<TDirectory*>(manager->GetObject("Correlations")); };
    const auto checkDegas = [&](const std::string& gate) {
        const std::string end = "_frs_gate_" + gate, name = "FRS-DEGAS " + gate + ", ";
        auto* spectra = gate == "online" ? static_cast<TDirectory*>(manager->GetObject("FRS-DEGAS")) : correlations();
        Check(name + "short, energies", Entries(spectra, "h1_degas_energy_promptflash_cut" + end), 3);
        Check(name + "short, pairs", Entries(spectra, "h2_degas_energy_energy_promptflash_cut" + end), 1);
        Check(name + "long, energies", Entries(spectra, "h1_degas_energy_promptflash_cut_long" + end), 2);
        Check(name + "long, pairs", Entries(spectra, "h2_degas_energy_energy_promptflash_cut_long" + end), 1);
        Check(name + "long, gated on 200 keV", Entries(spectra, "h1_degas_energy_promptflash_cut_long_energy_gated_200" + end), 1);
    };
    const auto checkFatima = [&](const std::string& gate) {
        const std::string end = "_frs_gate_" + gate, name = "FRS-FATIMA " + gate + ", ";
        auto* spectra = correlations();
        Check(name + "short, energies", Entries(spectra, "h1_fatima_energy_promptflash_cut" + end), 2);
        Check(name + "short, pairs", Entries(spectra, "h2_fatima_energy_energy_promptflash_cut" + end), 1);
        Check(name + "short, gated on 344 keV", Entries(spectra, "h1_fatima_energy_promptflash_cut_energy_gated_344" + end), 1);
        Check(name + "long, multiplicity 2", Entries(spectra, "h1_fatima_energy_promptflash_cut_long_mult2" + end), 2);
        Check(name + "long, gated on 344 keV", Entries(spectra, "h1_fatima_energy_promptflash_cut_long_energy_gated_344" + end), 1);
    };
    FrsDegasCorrelations degasOnline(&online);
    Prepare(degasOnline, 200);
    checkDegas("online");
    FrsDegasCorrelationsNearline degasNearline(&nearline);
    Prepare(degasNearline, 200);
    checkDegas("nearline");
    FrsFatimaCorrelations fatimaOnline(&online);
    Prepare(fatimaOnline, 344);
    checkFatima("online");
    FrsFatimaCorrelationsNearline fatimaNearline(&nearline);
    fatimaNearline.SetWriteOutput(false);
    Prepare(fatimaNearline, 344);
    checkFatima("nearline");

    // The gate does not fit the values of the multihit TDC.
    degasOnline.SetMultiHit(true);
    degasOnline.Exec("");
    Check("FRS-DEGAS online, ions with TAC but not with multihit TDC",
          Entries(static_cast<TDirectory*>(manager->GetObject("FRS-DEGAS")), "h2_frs_degas_Z_vs_AoQ_gated_online"), 1);
    degasNearline.SetMultiHit(true);
    degasNearline.Exec("");
    Check("FRS-DEGAS nearline, ions with TAC but not with multihit TDC", Entries(correlations(), "h2_frs_degas_Z_vs_AoQ_gated_nearline"), 1);

    // FATIMA: an ion that the multihit TDC puts elsewhere, one it does not see, and one that fits the gate.
    fatimaOnline.SetMultiHit(true);
    fatimaNearline.SetMultiHit(true);
    const std::vector<Float_t> none, aoq{2.5}, z{60};
    const auto checkIon = [&](const std::string& what, double ions, double energies) {
        fatimaOnline.Exec("");
        fatimaNearline.Exec("");
        for (const std::string gate : {"online", "nearline"})
        {
            Check("FRS-FATIMA " + gate + ", ions, " + what, Entries(correlations(), "h2_frs_fatima_Z_vs_AoQ_gated_" + gate), ions);
            Check("FRS-FATIMA " + gate + ", long, " + what,
                  Entries(correlations(), "h1_fatima_energy_promptflash_cut_long_frs_gate_" + gate), energies);
        }
    };
    checkIon("multihit TDC outside the gate", 1, 2);
    multi->front().SetS2S4(none, none, none, none, none, none, none, none, none, none, none, none, none);
    checkIon("multihit TDC empty", 1, 2);
    multi->front().SetS2S4(one, one, one, one, one, one, aoq, one, z, z, z, one, one);
    checkIon("multihit TDC inside the gate", 2, 4);

    // A different ion, now with the TAC: the earlier one is forgotten.
    frs->front().SetIDs(0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 2.5f, 2.7f, 70, 0, 0, 0, 0, four, four);
    fatimaOnline.SetMultiHit(false);
    fatimaNearline.SetMultiHit(false);
    checkIon("TAC outside the gate", 2, 4);

    // The DEGAS task made the Correlations folder, and both must end up in the file.
    degasNearline.FinishEvent();
    fatimaNearline.FinishEvent();
    degasNearline.FinishTask();
    fatimaNearline.FinishTask();
    for (const char* name : {"DEGAS-FRS_gatednearline", "FATIMA-FRS_gated-nearline"})
    {
        auto* spectra = correlations()->GetDirectory(name);
        Check(std::string("Written to the file, ") + name, spectra && spectra->GetListOfKeys()->GetSize() > 10, 1);
    }

    for (const char* name : {"DEGAS", "FATIMA"})
        Check(std::string(name) + " online, objects twice in a folder", Repeated(static_cast<TDirectory*>(folder->FindObject(name))), 0);
    Check("FRS-DEGAS online, objects twice in a folder", Repeated(static_cast<TDirectory*>(manager->GetObject("FRS-DEGAS"))), 0);
    Check("FRS-FATIMA and nearline, objects twice in a folder", Repeated(correlations()), 0);

    std::cout << (allGood ? "All gamma time cuts are right" : "Some gamma time cuts are WRONG") << std::endl;
    std::_Exit(allGood ? 0 : 1); // the tasks do not own their input
}
