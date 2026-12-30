// Build the lisa_reactions_test target and run it in the configured c4Root environment.
// Sends made-up ions through the Shiyan materials and LISA layers, and checks that LisaCal2Hit finds their Z, their
// velocity and the layer they reacted in, and that it does not decide where the data does not say.
// Without ATIMA (-DWITH_ATIMA=ON) only the reactions between S2 and S4 are checked.
#undef NDEBUG
#include <cassert>

#include "Atima.h"
#include "EventHeader.h"
#include "FairLogger.h"
#include "FairRootManager.h"
#include "FairRunOnline.h"
#include "FrsHitData.h"
#include "LisaCal2Hit.h"
#include "LisaCalData.h"
#include "LisaHitData.h"
#include "TFrsConfiguration.h"
#include "TLisaConfiguration.h"
#include "TSystem.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace
{
constexpr double nucleon_mass = 931.494;
constexpr int layers = 5;

double Beta(double energy) { return std::sqrt(1 - std::pow(1 + energy / nucleon_mass, -2)); }
double Energy(double beta) { return nucleon_mass * (1 / std::sqrt(1 - beta * beta) - 1); }
bool Near(double a, double b, double limit = 1e-4) { return std::abs(a - b) < limit; }

struct Nucleus { int a, z; };
// reaction_layer: 0 for none, 1 to 5 for in front of that LISA layer, 6 for behind LISA
struct MadeUpIon { Nucleus s2, s4; int reaction_layer; double beta; };

struct Data
{
    std::vector<LisaCalItem> lisa;
    std::vector<FrsHitItem> frs;
    std::vector<FrsMultiHitItem> multihit;
    const TLisaConfiguration* config = TLisaConfiguration::GetInstance();
    const Atima* atima = nullptr;
    double beta_before = 0;
    double beta_after[layers + 1] = {};

    void AddLisaHit(int layer, int x, int y, double thickness, double de_dx)
    {
        lisa.emplace_back().SetAll(0, 0, 0, layer, "", x, y, thickness, -1, 0, 0, {}, {}, 0, 0, 0, de_dx, 0, 0, 0, 0, 0);
    }

    // The ion crosses every layer at detector (x, y), straight ahead
    void SetTrack(int x, int y)
    {
        const auto& layer = config->Tracking().at(1);
        Float_t tpc_x[7] = {};
        Bool_t used[7] = {};
        Int_t csum[7][4] = {};
        frs.clear();
        frs.emplace_back().SetTPCData(tpc_x, used, csum, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
            0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
            0, 0, layer.x_edge + (x + 0.5) * layer.x_pitch, layer.y_edge + (y + 0.5) * layer.y_pitch);
    }

    void SetIons(const std::vector<MadeUpIon>& ions)
    {
        std::vector<Float_t> beta, aoq2, z2, aoq4, z4;
        for (const auto& ion : ions)
        {
            beta.emplace_back(ion.beta);
            aoq2.emplace_back(ion.s2.a / double(ion.s2.z));
            z2.emplace_back(ion.s2.z);
            aoq4.emplace_back(ion.s4.a / double(ion.s4.z));
            z4.emplace_back(ion.s4.z);
        }
        multihit.clear();
        multihit.emplace_back().SetSelected(beta, aoq2, z2, beta, aoq4, z4, z4);
    }

    void Send(const MadeUpIon& ion, double primary_z)
    {
        const int x = 1, y = 2;
        const double thickness = 500;
        lisa.clear();
        SetTrack(x, y);
        SetIons({ion});

        double energy = atima ? atima->EnergyAfter(ion.s2.a, ion.s2.z, Energy(ion.beta)) : 100;
        beta_before = Beta(energy);
        for (int layer = 1; layer <= layers; layer++)
        {
            const auto& nucleus = ion.reaction_layer != 0 && layer >= ion.reaction_layer ? ion.s4 : ion.s2;
            const auto [slope, intercept] = config->ZCalibrationCoefficients().at({layer, {x, y}});
            const double de_dx = (slope / std::pow(Beta(energy), 2) + intercept) * std::pow(nucleus.z / primary_z, 2);
            AddLisaHit(layer, x, y, thickness, de_dx);
            energy -= de_dx * thickness / nucleus.a;
            beta_after[layer] = Beta(energy);
        }
    }
};

template<class Action>
bool Stops(Action action)
{
    try { action(); }
    catch (const std::runtime_error&) { return true; }
    return false;
}
}

int main()
{
    fair::Logger::SetConsoleSeverity("error");
    fair::Logger::OnFatal([] { throw std::runtime_error("fatal"); });
    const char* source = gSystem->Getenv("VMCWORKDIR");
    assert(source);
    const std::string shiyan = std::string(source) + "/config/shiyan/lisa/";
    TLisaConfiguration::SetMappingFile(shiyan + "Lisa_4x4_shiyan_v1.txt");
    TLisaConfiguration::SetZCalibrationFile(shiyan + "Lisa_Z_Calibration_shiyan_v0.txt");
    TLisaConfiguration::SetTrackingFile(shiyan + "Lisa_Tracking_shiyan.txt");
    TFrsConfiguration::SetCrateMapFile(std::string(source) + "/config/s101/frs/crate_map.txt");
    const std::string materials = shiyan + "Atima_Materials_shiyan.txt";
    if (Atima::Available()) TLisaConfiguration::SetMaterialsFile(materials);
    else assert(Stops([&] { Atima atima(materials); }));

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
    frs.primary_z = 41;
    TFrsConfiguration::SetParameters(&frs, &mw, &tpc, &music, &labr, &sci, &id, &si, &mrtof, &range);

    FairRunOnline run;
    auto* manager = FairRootManager::Instance();
    manager->Register("EventHeader.", "", new EventHeader(), false);
    Data data;
    auto* lisa = &data.lisa;
    auto* frsHits = &data.frs;
    auto* multihit = &data.multihit;
    manager->RegisterAny("LisaCalData", lisa, false);
    manager->RegisterAny("FrsHitData", frsHits, false);
    manager->RegisterAny("FrsMultiHitData", multihit, false);
    LisaCal2Hit task;
    task.SetOnline(true);
    task.InitTask();
    const auto& hits = *manager->InitObjectAs<std::vector<LisaHitItem> const*>("LisaHitData");

    const Nucleus nb{84, 41}, zr{82, 40}, sr{78, 38};
    const double beta = 0.72;
    const auto flags = [&](size_t hit)
    {
        return std::vector<int>{hits[hit].Get_Global_Reactions(), hits[hit].Get_Global_Reactions_on_lisa_z(),
                                hits[hit].Get_Lisa_Reactions_z(), hits[hit].Get_After_Lisa_Reactions_z()};
    };
    using Flags = std::vector<int>;

    // S2 to S4 only: this works without ATIMA
    const auto global = [&](Nucleus s2, Nucleus s4)
    {
        data.Send({s2, s4, 0, beta}, frs.primary_z);
        task.Exec("");
        assert(hits.size() == layers);
        for (const auto& hit : hits) assert(hit.Get_Global_Reactions() == hits[0].Get_Global_Reactions());
        return hits[0].Get_Global_Reactions();
    };
    assert(global(nb, nb) == 0);
    assert(global(nb, sr) == 1);
    assert(global(nb, {81, 41}) == 1);  // neutrons only
    assert(global(nb, {83, 40}) == 0);  // one proton is less than the limit
    task.SetMinFallS2S4(0.5);
    assert(global(nb, {83, 40}) == 1);
    task.SetMinFallS2S4(1.2);
    assert(global(sr, nb) == -5);       // Z goes up
    assert(global(nb, {70, 33}) == -5); // too much is lost
    data.Send({nb, nb, 0, beta}, frs.primary_z);
    data.SetIons({});
    task.Exec("");
    assert(hits.size() == layers && hits[0].Get_Global_Reactions() == -5 && hits[0].Get_Z_lisa().empty());
    data.multihit.clear();
    task.Exec("");
    assert(hits.empty());

    if (!Atima::Available())
    {
        data.Send({nb, sr, 2, beta}, frs.primary_z);
        task.Exec("");
        assert((flags(0) == Flags{1, -5, -5, -5}) && hits[0].Get_Z_lisa() == std::vector<float>{-999});
        std::cout << "LISA reaction checks passed, without ATIMA\n";
        return 0;
    }

    Atima atima(materials);
    data.atima = &atima;

    // Each possible place of the reaction
    for (int reaction_layer = 0; reaction_layer <= layers + 1; reaction_layer++)
    {
        const bool reaction = reaction_layer != 0;
        const Nucleus fragment = reaction ? sr : nb;
        data.Send({nb, fragment, reaction_layer, beta}, frs.primary_z);
        task.Exec("");
        for (int layer = 1; layer <= layers; layer++)
        {
            const auto& hit = hits[layer - 1];
            const int after = layer < layers ? -5 : reaction_layer == layers + 1;
            assert((flags(layer - 1) == Flags{reaction, reaction, layer == reaction_layer, after}));
            assert(hit.Get_Z_lisa().size() == 1);
            assert(Near(hit.Get_Z_lisa()[0], reaction && layer >= reaction_layer ? fragment.z : nb.z, 1e-3));
            assert(Near(hit.Get_beta_s1s2_correlated()[0], beta) && Near(hit.Get_beta_before_L1()[0], data.beta_before));
            assert(Near(hit.Get_beta_after_layer()[0], data.beta_after[layer]));
            assert(hit.Get_beta_after_L3().size() == (layer == 3));
        }
    }

    // One proton, with lower limits
    task.SetMinFallS2S4(0.5);
    task.SetMinFallLisa(0.5);
    data.Send({nb, {83, 40}, 4, beta}, frs.primary_z);
    task.Exec("");
    assert((flags(2) == Flags{1, 1, 0, -5}) && (flags(3) == Flags{1, 1, 1, -5}) && (flags(4) == Flags{1, 1, 0, 0}));
    task.SetMinFallS2S4(1.2);
    task.SetMinFallLisa(1);

    // The layers can come in any order, and a small signal of a neighbour is not used
    const MadeUpIon reacting{nb, sr, 3, beta};
    data.Send(reacting, frs.primary_z);
    std::reverse(data.lisa.begin(), data.lisa.end());
    data.AddLisaHit(1, 1, 1, 500, 0.05);
    task.Exec("");
    assert((flags(2) == Flags{1, 1, 1, -5}) && (flags(0) == Flags{1, 1, 0, 0}) && (flags(5) == Flags{1, -5, -5, -5}));
    assert(hits[5].Get_Z_lisa()[0] == -999 && Near(hits[4].Get_Z_lisa()[0], 41, 1e-3));

    // A missing layer: what is behind it is not known
    data.Send(reacting, frs.primary_z);
    data.lisa.erase(data.lisa.begin() + 1);
    task.Exec("");
    assert((flags(0) == Flags{1, 1, 0, -5}) && (flags(1) == Flags{1, -5, -5, -5}) && (flags(3) == Flags{1, -5, -5, -5}));

    // Far from the FRS track, or no track
    data.Send(reacting, frs.primary_z);
    data.SetTrack(3, 2);
    task.Exec("");
    assert((flags(0) == Flags{1, -5, -5, -5}));
    data.frs.assign(1, FrsHitItem());
    task.Exec("");
    assert(hits.size() == layers);

    // Two ions: a list entry for each, and a flag only where they agree
    data.Send({nb, nb, 0, beta}, frs.primary_z);
    data.SetIons({{nb, nb, 0, beta}, {nb, nb, 0, beta}});
    task.Exec("");
    assert((flags(4) == Flags{0, 0, 0, 0}) && hits[4].Get_Z_lisa().size() == 2);
    data.SetIons({{nb, nb, 0, beta}, {nb, sr, 0, beta}});
    task.Exec("");
    assert((flags(4) == Flags{-5, -5, 0, -5}) && hits[4].Get_Z_lisa().size() == 2);

    // An ion that stops before LISA
    assert(atima.EnergyAfter(84, 41, 40) == 0 && atima.EnergyAfter(0, 41, 400) == 0 && atima.EnergyAfter(84, 41, NAN) == 0);
    data.SetIons({{nb, nb, 0, 0.25}});
    task.Exec("");
    assert(hits[0].Get_beta_before_L1()[0] == -999 && (flags(0) == Flags{0, -5, -5, -5}));

    // Faults in the materials file
    fair::Logger::SetConsoleSeverity("nolog");
    const auto file = std::filesystem::temp_directory_path() / "lisa_reactions_test.txt";
    for (const char* line : {"Air_1 0.1 0.001 Aire", "Air_1 0 0.001 Air", "Ti 0.1 4.5 48 22", "Ti 0.1 4.5", "Ti x 4.5 48 22 1", "Ti 0.1 4.5 48 22 1 x"})
    {
        std::ofstream(file) << "# comment\n\n" << line << "\n";
        assert(Stops([&] { Atima bad(file.string()); }));
    }
    std::filesystem::remove(file);
    assert(Stops([&] { Atima missing(file.string()); }));

    std::cout << "All LISA reaction checks passed\n";
}
