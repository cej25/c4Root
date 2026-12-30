// Build the lisa_spectra_test target and run it in the configured c4Root environment.
// Fills the LISA spectra and the LISA-FRS spectra from a few made-up events, and checks the dE/dx histograms and gates,
// and that events with several FRS ions are used only when asked for. Run it with "off" to check that the dE/dx
// histograms are not made unless they are asked for, and with "external" for data without White Rabbit.
#undef NDEBUG
#include <cassert>

#include "EventHeader.h"
#include "FairLogger.h"
#include "FairRootFileSink.h"
#include "FairRootManager.h"
#include "FairRunOnline.h"
#include "FairTask.h"
#include "FrsGate.h"
#include "FrsHitData.h"
#include "LisaCalData.h"
#include "LisaFrsCorrelations.h"
#include "LisaGate.h"
#include "LisaNearlineSpectra.h"
#include "TCutG.h"
#include "TFile.h"
#include "TFrsConfiguration.h"
#include "TH1.h"
#include "TLisaConfiguration.h"
#include "TSystem.h"

#include <cmath>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

namespace
{
TH1* Histogram(const std::string& path)
{
    return FairRootManager::Instance()->GetOutFile()->Get<TH1>(path.c_str());
}

double Filled(const std::string& path)
{
    const auto* histogram = Histogram(path);
    assert(histogram);
    return histogram->GetEntries();
}

// Data without White Rabbit, such as from Versoek: event numbers instead of the time, angles, and dE/dx by position
void TestExternal()
{
    fair::Logger::SetConsoleSeverity("error");
    const std::string config = std::string(gSystem->Getenv("VMCWORKDIR")) + "/config/";
    TLisaConfiguration::SetMappingFile(config + "shiyan/lisa/Lisa_4x4_shiyan_v1.txt");
    TLisaConfiguration::SetGeometryFile(config + "lisaext/Lisa_Geometry_5x5_Versoek.txt");
    TLisaConfiguration::SetExternalTimestamps(true);
    TLisaConfiguration::SetDriftRange(0, 5000);
    TLisaConfiguration::SetdEdXRange(0, 1);
    TLisaConfiguration::SetdEdXLayerVsLayerByPosition();
    TLisaConfiguration::SetWrRateRange(0, 10);
    TLisaConfiguration::SetWrRateBin(10);

    FairRunOnline run;
    run.SetSink(new FairRootFileSink("lisa_spectra_test.root"));
    auto* manager = FairRootManager::Instance();
    auto* header = new EventHeader();
    manager->Register("EventHeader.", "", header, false);
    std::vector<LisaCalItem> hits;
    auto* branch = &hits;
    manager->RegisterAny("LisaCalData", branch, false);
    LisaNearlineSpectra spectra;
    spectra.InitTask();

    const auto add = [&](uint64_t time, int layer, int x, int y, double angle, float de_dx)
    {
        hits.emplace_back().SetAll(time, 0, 0, layer, "", x, y, 500, angle, 100, 100, {}, {}, 100, 100, de_dx, de_dx, 0, 0, 0, 0, 0);
    };
    const uint64_t second = 1000000000;
    // Two hits in layer 1 and one in layer 2, which is behind the second. The angle of layer 3 is not known.
    header->SetEventno(4321);
    add(10 * second, 1, 0, 1, 30.5, 0.2);
    add(10 * second, 1, 3, 2, 40.5, 0.4);
    add(10 * second, 2, 3, 2, 41.5, 0.6);
    add(10 * second, 3, 0, 0, -1, 0.6);
    spectra.Exec("");
    // 1.25 s later, with only layer 1: the rate of the layers behind it is written too.
    for (int event = 1; event <= 2; event++)
    {
        hits.clear();
        if (event == 1) for (int i = 0; i < 5; i++) add(10 * second + 1, 2, 0, 0, 41.5, 0.6);
        add(10 * second + (event == 1 ? 1 : 1250000000), 1, 0, 1, 30.5, 0.2);
        spectra.Exec("");
    }

    const std::string drifts = "LISA/Drifts/", channel = "Channels/h2_energy_";
    assert(!Histogram(drifts + "Febex_Drift/h2_energy_layer_1_vs_time"));
    assert(Filled(drifts + "Febex_Drift/h2_energy_layer_1_vs_evtno") == 4);
    assert(Filled(drifts + "MWD_Drift/h2_energy_MWD_layer_1_vs_evtno") == 4);
    assert(Filled(drifts + "Febex_Drift/" + channel + "132_vs_evtno") == 1);
    assert(Filled(drifts + "MWD_Drift/" + channel + "MWD_132_vs_evtno") == 1);
    const auto* drift = Histogram(drifts + "Febex_Drift/" + channel + "132_vs_evtno");
    assert(drift->GetNbinsX() == 1000 && std::abs(drift->GetMean(1) - 4321) < 5);

    assert(Filled("LISA/Layer_Angles/h3_theta_per_position_layer_1") == 4);
    assert(Filled("LISA/Layer_Angles/h3_theta_per_position_layer_3") == 0);
    auto* angles = Histogram("LISA/Layer_Angles/h3_theta_per_position_layer_1");
    assert(angles->GetBinContent(4, 3, 41) == 1 && angles->GetBinContent(1, 2, 31) == 3);

    const std::string byPosition = "LISA/Energy/dEdX/LayerVSLayer/h2_dedx_layer_2_vs_layer_1_";
    assert(Filled(byPosition + "32") == 1 && Filled(byPosition + "01") == 0);
    assert(std::abs(Histogram(byPosition + "32")->GetMean(1) - 0.4) < 0.01 && std::abs(Histogram(byPosition + "32")->GetMean(2) - 0.6) < 0.01);

    const auto* fired = Histogram("LISA/Stats/h1_layer_fired");
    assert(fired && fired->GetBinContent(2) == 3 && fired->GetBinContent(3) == 2 && fired->GetBinContent(4) == 1);
    // 5 hits in 1.25 s since the first event
    assert(Histogram("LISA/Stats/Rates/h1_lisa_layer_2_rate")->GetBinContent(1) == 4);
    std::cout << "LISA spectra checks passed, without White Rabbit\n";
}
}

int main(int argc, char** argv)
{
    const std::string mode = argc > 1 ? argv[1] : "";
    if (mode == "external")
    {
        TestExternal();
        return 0;
    }
    const bool dedx = mode != "off";
    fair::Logger::SetConsoleSeverity("error");
    const char* source = gSystem->Getenv("VMCWORKDIR");
    assert(source);
    TLisaConfiguration::SetMappingFile(std::string(source) + "/config/shiyan/lisa/Lisa_4x4_shiyan_v1.txt");
    TLisaConfiguration::SetExcludedChannels({std::make_tuple(3, 1, 2)});
    TFrsConfiguration::SetCrateMapFile(std::string(source) + "/config/s101/frs/crate_map.txt");
    if (dedx) TLisaConfiguration::SetdEdXRange(0, 1);
    const int x = TLisaConfiguration::GetInstance()->xpos_gate, y = TLisaConfiguration::GetInstance()->ypos_gate;
    const std::string channel = std::to_string(x) + std::to_string(y);

    TFRSParameter frs;
    TMWParameter mw;
    TTPCParameter tpc;
    TMUSICParameter music;
    TLABRParameter labr;
    TSCIParameter sci;
    TIDParameter id;
    TSIParameter si;
    TMRTOFMSParameter mrtof;
    TRangeParameter range;
    TFrsConfiguration::SetParameters(&frs, &mw, &tpc, &music, &labr, &sci, &id, &si, &mrtof, &range);

    // One more MWD gate than FEBEX gates
    std::ofstream("lisa_spectra_test_gate.txt") << "1 0.6 0.8\n2 0.6 0.8\n3 0.6 0.8\n4 0.6 0.8\n5 0.6 0.8\n";
    std::ofstream("lisa_spectra_test_energy_gate.txt") << "1 0 500\n2 0 500\n3 0 500\n4 0 500\n5 0 500\n";
    std::vector<LisaGate*> gates{
        new LisaGate("mwd", "energy_mwd", "lisa_spectra_test_energy_gate.txt"),
        new LisaGate("dedx", "dedx_mwd", "lisa_spectra_test_gate.txt")};
    {
        TFile file("lisa_spectra_test_gate.root", "RECREATE"); // Z 39 to 41 at S2
        TCutG cut("cut_Z21_AoQs1s2", 5);
        const double aoq[] = {2, 2.2, 2.2, 2, 2}, z[] = {39, 39, 41, 41, 39};
        for (int i = 0; i < 5; i++) cut.SetPoint(i, aoq[i], z[i]);
        cut.Write();
    }
    std::vector<FrsGate*> frsGates{new FrsGate("ion", "lisa_spectra_test_gate.root")};

    FairRunOnline run;
    run.SetSink(new FairRootFileSink("lisa_spectra_test.root"));
    auto* manager = FairRootManager::Instance();
    manager->Register("EventHeader.", "", new EventHeader(), false);
    std::vector<LisaCalItem> lisaHits;
    std::vector<FrsHitItem> frsHits;
    std::vector<FrsMultiHitItem> multihits;
    auto *lisa = &lisaHits;
    auto *frsHit = &frsHits;
    auto *multihit = &multihits;
    manager->RegisterAny("LisaCalData", lisa, false);
    manager->RegisterAny("FrsHitData", frsHit, false);
    manager->RegisterAny("FrsMultiHitData", multihit, false);

    LisaNearlineSpectra spectra(gates);
    LisaFrsCorrelations correlations(frsGates, gates);
    spectra.InitTask();
    correlations.InitTask();

    uint64_t time = 1000000;
    const auto add = [&](int layer, int xpos, int ypos, float de_dx, float energy = 100)
    {
        lisaHits.emplace_back().SetAll(time, 0, 0, layer, "", xpos, ypos, 500, -1, energy, energy, {}, {}, energy, energy, de_dx, de_dx, 0, 0, 0, 0, 0);
    };
    const auto setIons = [&](const std::vector<Float_t>& z2, const std::vector<Float_t>& z4)
    {
        const std::vector<Float_t> aoq2(z2.size(), 2.1), aoq4(z4.size(), 2.1);
        frsHits.emplace_back().SetMetaData(time - 500, 0b10, "", 0);
        auto& hit = multihits.emplace_back();
        hit.SetS1S2(aoq2, aoq2, aoq2, aoq2, aoq2, aoq2, aoq2, aoq2, z2, z2);
        hit.SetS2S4(aoq4, aoq4, aoq4, aoq4, aoq4, aoq4, aoq4, aoq4, z4, z4, z4, z4, z4);
    };
    const auto send = [&]
    {
        spectra.Exec("");
        correlations.Exec("");
        spectra.FinishEvent();
        correlations.FinishEvent();
        lisaHits.clear();
        frsHits.clear();
        multihits.clear();
        time += 1000000;
    };

    // The same channel in every layer, all inside the dE/dx gate
    for (int layer = 1; layer <= 5; layer++) add(layer, x, y, 0.7);
    setIons({40}, {40});
    send();
    // Layer 3 is outside the dE/dx gate, so the gated spectra stop at layer 2. Two hits in layer 5.
    for (int layer = 1; layer <= 5; layer++) add(layer, x, y, layer == 3 ? 0.9 : 0.65);
    add(5, 1, 2, 0.75);
    send(); // no FRS
    // An excluded channel: only in the spectra by channel
    add(3, 1, 2, 0.7);
    send();

    if (dedx)
    {
        const std::string folder = "LISA/Energy/dEdX/", gated = "LISA/Gates-LISA/dEdX/dedx/";
        const int layerHits[] = {2, 2, 2, 2, 3}, gatedHits[] = {2, 2, 1, 1, 1};
        for (int layer = 1; layer <= 5; layer++)
        {
            const auto number = std::to_string(layer);
            assert(Filled(folder + "h1_dedx_layer_" + number) == layerHits[layer - 1]);
            assert(Filled(folder + "h2_dedx_vs_ID_" + number) == layerHits[layer - 1] + (layer == 3));
            assert(Filled(gated + "h1_dedx_MWD_layer_" + number + "_gated") == gatedHits[layer - 1]);
            assert(Filled(gated + "Channel/h1_dedx_MWD_" + number + channel + "_gated") == gatedHits[layer - 1]);
        }
        assert(Filled(folder + "h2_dedx_vs_layer") == 11);
        assert(Filled(folder + "h2_dedx_layer_3_vs_layer_2") == 2);
        assert(Filled(folder + "h2_dedx_layer_5_vs_layer_4") == 3);
        assert(Filled(folder + "h2_dedx_first_vs_last") == 3);
        assert(std::abs(Histogram(folder + "h1_dedx_layer_3")->GetMean() - 0.8) < 1e-3);
        assert(!Histogram(folder + "LayerVSLayer/h2_dedx_layer_2_vs_layer_1_00"));
    }
    else
    {
        assert(!Histogram("LISA/Energy/dEdX/h2_dedx_vs_layer"));
        assert(!Histogram("LISA/Layer_Angles/h3_theta_per_position_layer_1"));
        assert(Filled("LISA/Energy/MWD/h1_energy_MWD_layer_1") == 2);
    }
    assert(Filled("LISA/Energy/MWD/h2_energy_MWD_layer_2_vs_layer_1") == 2); // once for each pair of hits

    // LISA-FRS: MWD hits inside both the LISA and the FRS gate, in this channel
    const auto matched = [&]
    {
        double sum = 0;
        for (int layer = 1; layer <= 5; layer++)
        {
            sum += Filled("Correlations/Gates/LISA_FRS/MWD/ion_mwd/Channel/h1_LISA_" + std::to_string(layer) + channel + "_energy_MWD_LISA_s1s2_gated_0");
        }
        return sum;
    };
    assert(matched() == 5);
    const auto sendIons = [&](const std::vector<Float_t>& z2, const std::vector<Float_t>& z4)
    {
        for (int layer = 1; layer <= 5; layer++) add(layer, x, y, 0.7);
        setIons(z2, z4);
        send();
    };
    sendIons({40}, {40});
    assert(matched() == 10); // an event does not fill the hits of the one before it again
    sendIons({37, 40}, {40});
    sendIons({40}, {});
    assert(matched() == 10);
    correlations.UseMultiIonEvents();
    sendIons({37, 40}, {40}); // one of the two ions passes
    assert(matched() == 15);
    sendIons({37, 38}, {40}); // neither does
    assert(matched() == 15);
    // FRS without LISA
    setIons({40}, {40});
    send();
    // LISA with an FRS event that has no multi-hit data
    add(1, x, y, 0.7);
    frsHits.emplace_back();
    send();
    auto* all = Histogram("Correlations/HitMap/h2_multihit_map_ref");
    auto* withLisa = Histogram("Correlations/HitMap/h2_multihit_map_correlated");
    assert(all && withLisa && all->GetEntries() == 7 && withLisa->GetEntries() == 6);
    assert(all->GetBinContent(all->FindBin(2, 1)) == 3 && all->GetBinContent(all->FindBin(1, 1)) == 3);

    std::cout << "LISA spectra checks passed" << (dedx ? "" : ", without dE/dx") << "\n";
    return 0;
}
