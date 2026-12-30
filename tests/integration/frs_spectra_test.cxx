// Build the frs_spectra_test target and run it in the configured c4Root environment.
// Fills the histograms of the scintillators' multi-hit TDC, calibrated and raw, from a made-up event with known times.
// Run it with "uncalibrated" to check that the other FRS histograms do not need the FrsCalSciData branch.
#undef NDEBUG
#include <cassert>

#include "EventHeader.h"
#include "FairLogger.h"
#include "FairRootFileSink.h"
#include "FairRootManager.h"
#include "FairRunOnline.h"
#include "FrsCalData.h"
#include "FrsData.h"
#include "FrsHitData.h"
#include "FrsNearlineSpectra.h"
#include "FrsRawNearlineSpectra.h"
#include "TFile.h"
#include "TFrsConfiguration.h"
#include "TH1.h"
#include "TSystem.h"

#include <cmath>
#include <iostream>
#include <string>
#include <vector>

namespace
{
const TH1* Histogram(const std::string& path)
{
    return FairRootManager::Instance()->GetOutFile()->Get<TH1>(path.c_str());
}

const TH1& Filled(const std::string& path, int entries)
{
    const auto* histogram = Histogram(path);
    if (!histogram || histogram->GetEntries() != entries) std::cerr << path << ": " << (histogram ? histogram->GetEntries() : -1) << " entries\n";
    assert(histogram && histogram->GetEntries() == entries);
    return *histogram;
}

bool Near(double a, double b, double tolerance) { return std::abs(a - b) < tolerance; }
}

int main(int argc, char** argv)
{
    const bool calibrated = !(argc > 1 && std::string(argv[1]) == "uncalibrated");
    fair::Logger::SetConsoleSeverity("error");
    const char* source = gSystem->Getenv("VMCWORKDIR");
    assert(source);
    TFrsConfiguration::SetCrateMapFile(std::string(source) + "/config/s101/frs/crate_map.txt");

    TFRSParameter frs{};
    TMWParameter mw{};
    TTPCParameter tpc{};
    TMUSICParameter music{};
    TLABRParameter labr{};
    TSCIParameter sci{};
    TIDParameter id{};
    TSIParameter si{};
    TMRTOFMSParameter mrtof{};
    TRangeParameter range{};
    sci.sci11_select = 1; // SC11 b
    sci.mhtdc_factor_ch_to_ns = 0.025;
    sci.mhtdc_factor_11l_11r = 40, sci.mhtdc_offset_11l_11r = 55;
    sci.mhtdc_factor_21l_21r = 60, sci.mhtdc_offset_21l_21r = -70;
    sci.mhtdc_factor_81l_81r = 10, sci.mhtdc_offset_81l_81r = 5;
    sci.mhtdc_offset_21_11[1] = 20, sci.mhtdc_offset_41_21 = 180;
    TFrsConfiguration::SetParameters(&frs, &mw, &tpc, &music, &labr, &sci, &id, &si, &mrtof, &range);
    TFrsConfiguration::Set_sci_limit_81l(0, 1000);

    FairRunOnline run;
    run.SetSink(new FairRootFileSink("frs_spectra_test.root"));
    auto* manager = FairRootManager::Instance();
    manager->Register("EventHeader.", "", new EventHeader(), false);
    std::vector<FrsCalSciItem> scintillators;
    std::vector<FrsHitItem> hits;
    std::vector<FrsMultiHitItem> multihits;
    std::vector<FrsSciItem> rawScintillators;
    std::vector<FrsMusicItem> rawMusics;
    std::vector<FrsTpcItem> rawTpcs;
    auto *scintillatorsBranch = &scintillators;
    auto *hitsBranch = &hits;
    auto *multihitsBranch = &multihits;
    auto *rawScintillatorsBranch = &rawScintillators;
    auto *rawMusicsBranch = &rawMusics;
    auto *rawTpcsBranch = &rawTpcs;
    if (calibrated) manager->RegisterAny("FrsCalSciData", scintillatorsBranch, false);
    manager->RegisterAny("FrsHitData", hitsBranch, false);
    manager->RegisterAny("FrsMultiHitData", multihitsBranch, false);
    manager->RegisterAny("FrsSciData", rawScintillatorsBranch, false);
    manager->RegisterAny("FrsMusicData", rawMusicsBranch, false);
    manager->RegisterAny("FrsTpcData", rawTpcsBranch, false);

    FrsNearlineSpectra spectra(std::vector<FrsGate*>{});
    FrsRawNearlineSpectra rawSpectra;
    assert(spectra.Init() == kSUCCESS && rawSpectra.Init() == kSUCCESS);

    // SC11 b at 100 ns, and SC21 at 200 ns with a second hit on the left side 50 ns later, SC41 at 300 ns.
    // SC81 has one hit inside its limits and one outside.
    const std::vector<Int_t> none, sc11Left{4000}, sc11Right{4040}, sc21Left{8000, 10000}, sc21Right{8040}, sc41{12000}, sc81Left{800, 1200}, sc81Right{800};
    scintillators.emplace_back().SetAll(
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        none, sc11Left, none, none, none, sc11Right, none, none,
        sc21Left, sc21Right, none, none, none, none, sc41, sc41, none, none, none, none, sc81Left, sc81Right);
    hits.emplace_back();
    const std::vector<Float_t> one{2.1}, two{2.1, 2.2}, tof{120}, tofs{279, -999};
    multihits.emplace_back();
    multihits[0].SetS1S2(one, one, one, one, tof, one, one, one, one, one);
    multihits[0].SetS2S4(two, two, two, two, tofs, two, two, two, two, two, two, two, two);
    multihits[0].SetSelected(one, one, one, one, one, one, one);

    UInt_t energies[32] = {}, times[32] = {}, anodes[5][8] = {}, adc[7][8] = {};
    std::vector<Int_t> mhtdc[32];
    std::vector<UInt_t> tdc[128];
    mhtdc[17] = sc11Left, mhtdc[2] = sc21Left, mhtdc[9] = sc81Right; // channels of 11lb, 21l and 81r in the crate map
    rawScintillators.emplace_back().SetAll(energies, times, mhtdc);
    rawMusics.emplace_back().SetAll(anodes, anodes);
    rawTpcs.emplace_back().SetAll(adc, tdc);

    spectra.Exec("");
    rawSpectra.Exec("");

    const std::string folder = "FRS/ID_MHTDC/";
    assert(Filled(folder + "h2_multihit_map", 1).GetBinContent(2, 3) == 1);
    assert(Filled(folder + "h2_multihit_map_selected", 1).GetBinContent(2, 2) == 1);

    if (calibrated)
    {
        const std::string time = folder + "SCI_MHTDC/T_mhtdc/h1_mhtdc_sci_", position = folder + "SCI_MHTDC/X_mhtdc/h1_mhtdc_sci_x_",
                          flight = folder + "SCI_MHTDC/TOF_mhtdc/h1_mhtdc_sci_tof_";
        assert(Near(Filled(time + "11lb", 1).GetMean(), 100, 1e-4) && Near(Filled(time + "11rb", 1).GetMean(), 101, 1e-4));
        assert(Near(Filled(time + "21l", 2).GetMean(), 225, 1e-4));
        assert(Near(Filled(time + "81l", 1).GetMean(), 20, 1e-4));
        Filled(time + "11la", 0);

        // Left minus right: -1 ns in SC11, -1 and 49 ns in SC21. The random part is at most half a channel.
        assert(Near(Filled(time + "dt_11b", 1).GetMean(), -1, 0.0126));
        assert(Near(Filled(time + "dt_21", 2).GetMean(), 24, 0.0126));
        // SC11 at 40 * -1 + 55 mm, SC21 at 60 * -1 - 70 mm, and the wrong pair far out of range
        assert(Near(Filled(position + "11b", 1).GetMean(), 15, 0.51));
        assert(Near(Filled(position + "21", 2).GetMean(), -130, 0.76));
        assert(Near(Filled(position + "81", 1).GetMean(), 5, 0.13));

        // The wrong pair is further apart than the left-right limit of 40 ns.
        assert(Near(Filled(flight + "s1s2_full", 1).GetMean(), 200.5 - 100.5 + 20, 1e-3));
        assert(Near(Filled(flight + "s2s4_full", 1).GetMean(), 300 - 200.5 + 180, 1e-3));
        assert(Near(Filled(flight + "s1s2", 1).GetMean(), 120, 1e-3));
        assert(Near(Filled(flight + "s2s4", 1).GetMean(), 279, 1e-3));
    }
    else assert(!Histogram(folder + "SCI_MHTDC/T_mhtdc/h1_mhtdc_sci_21l"));

    const std::string rawFolder = "FRS/FRS Raw Spectra/Scintillators/MHTDC T/h1_sci_mhtdc_";
    assert(Near(Filled(rawFolder + "11lb", 1).GetMean(), 4000, 1e-4) && Near(Filled(rawFolder + "21l", 2).GetMean(), 9000, 1e-4));
    Filled(rawFolder + "81r", 1), Filled(rawFolder + "17", 1), Filled(rawFolder + "2", 2), Filled(rawFolder + "11la", 0);

    std::cout << "FRS spectra test passed" << std::endl;
}
