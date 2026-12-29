// Build the frs_ion_identification_test target and run it in the configured c4Root environment.
// Checks with made-up ions and real setup files that FrsCal2Hit identifies an ion from its own signals only,
// that nothing changes without UseCorrectedIds(), that SelectIons() follows each of several ions from S1 to S4, and that the gate files of past experiments select ions.
#undef NDEBUG
#include <cassert>

#include "EventHeader.h"
#include "FairLogger.h"
#include "FairRootManager.h"
#include "FairRunOnline.h"
#include "FrsCal2Hit.h"
#include "FrsCalData.h"
#include "FrsData.h"
#include "FrsGate.h"
#include "FrsHitData.h"
#include "TFrsConfiguration.h"
#include "TROOT.h"
#include "TRandom3.h"
#include "TString.h"
#include "TSystem.h"

#include "Riostream.h"

#include <cmath>
#include <future>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

// The setup files use cout and endl without std.
namespace s101
{
using namespace std;
#include "../../config/s101/frs/setup_302_008_2025_conv.C"
}
namespace s115 // uses the SC11 position
{
using namespace std;
#include "../../config/s115/frs/setup_115_022_2025_s1calib_conv.C"
}

namespace
{
struct Parameters
{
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

    template<class Setup>
    explicit Parameters(Setup setup)
    {
        setup(&frs, &mw, &tpc, &music, &labr, &sci, &id, &si, &mrtof, &range);
        TFrsConfiguration::SetParameters(&frs, &mw, &tpc, &music, &labr, &sci, &id, &si, &mrtof, &range);
    }
};

struct Ion
{
    double beta = 0.75;    // S2 to S4
    UInt_t music = 1500;   // the same signal on every anode, 0 for none
    int extraSc11Hits = 0; // on both sides
    UInt_t sc11Left = 500, sc11Right = 500;         // energy
    UInt_t sc11Sc21Left = 1000, sc11Sc21Right = 1000; // TAC
    // Multi-hit TDC signals after the first ion's SC21 signal, in ns. Replace the ones above if there are any.
    struct Sc21Hit { double time, x = 0; };
    std::vector<double> sc11Times, sc41Times;
    std::vector<Sc21Hit> sc21Hits;
};

std::vector<FrsTpatItem>* tpats = new std::vector<FrsTpatItem>;
std::vector<FrsScalerItem>* scalers = new std::vector<FrsScalerItem>;
std::vector<FrsCalSciItem>* scintillators = new std::vector<FrsCalSciItem>;
std::vector<FrsCalMusicItem>* musics = new std::vector<FrsCalMusicItem>;
std::vector<FrsCalTpcItem>* tpcs = new std::vector<FrsCalTpcItem>;

void Fill(const Ion& ion, const Parameters& p)
{
    tpats->clear(), scintillators->clear(), musics->clear(), tpcs->clear();
    tpats->emplace_back().SetAll(1000, 1, 0);

    // Turn the wanted velocity into channels, the reverse of what FrsCal2Hit does.
    const double tof = p.id.id_tofoff2 - p.id.id_path2 / ion.beta;
    const double side = (2 * tof - p.sci.tof_a2) / (p.sci.tof_bll2 + p.sci.tof_brr2);
    const auto tacLeft = static_cast<UInt_t>(std::lround((side + p.sci.tac_off[2]) / p.sci.tac_factor[2]));
    const auto tacRight = static_cast<UInt_t>(std::lround((side + p.sci.tac_off[3]) / p.sci.tac_factor[3]));
    const double nanoseconds = p.id.mhtdc_length_sc2141 / (ion.beta * 0.299792458);
    const int s2 = 100000;
    const int s4 = s2 + std::lround((nanoseconds - p.sci.mhtdc_offset_41_21) / p.sci.mhtdc_factor_ch_to_ns);
    const int s1 = s2 - std::lround((100. - p.sci.mhtdc_offset_21_11[0]) / p.sci.mhtdc_factor_ch_to_ns);
    // Half of the left-right difference that puts the ion at the centre of SC21.
    const int centre = std::lround(-p.sci.mhtdc_offset_21l_21r / p.sci.mhtdc_factor_21l_21r / p.sci.mhtdc_factor_ch_to_ns / 2);
    std::vector<Int_t> sc11{s1}, sc21Left{s2 + centre}, sc21Right{s2 - centre}, sc41{s4}, none;
    for (int i = 1; i <= ion.extraSc11Hits; ++i) sc11.push_back(s1 + 100000 * i);

    if (!ion.sc21Hits.empty())
    {
        const auto channels = [&](double time) { return s2 + static_cast<int>(std::lround(time / p.sci.mhtdc_factor_ch_to_ns)); };
        sc11.clear(), sc21Left.clear(), sc21Right.clear(), sc41.clear();
        for (double time : ion.sc11Times) sc11.push_back(channels(time + p.sci.mhtdc_offset_21_11[0]));
        for (double time : ion.sc41Times) sc41.push_back(channels(time - p.sci.mhtdc_offset_41_21));
        for (const auto& hit : ion.sc21Hits)
        {
            const double half = (hit.x - p.sci.mhtdc_offset_21l_21r) / p.sci.mhtdc_factor_21l_21r / 2;
            sc21Left.push_back(channels(hit.time + half)), sc21Right.push_back(channels(hit.time - half));
        }
    }

    scintillators->emplace_back().SetAll(
        ion.sc11Left, ion.sc11Right, 500, 500, 0, 0, 0, 0, 500, 500, 0, 0, 0, 0, 0, 0, // energies
        400, 2078, 0, 2306, 0, 0, 0,                               // left minus right
        ion.sc11Sc21Left, ion.sc11Sc21Right, tacLeft, tacRight, 0, 0, 0, 0, 0, 0, 0, 0,     // time of flight
        sc11, none, none, none, sc11, none, none, none,
        sc21Left, sc21Right, none, none, none, none, sc41, sc41, none, none, none, none, none, none);

    UInt_t anodes[8];
    for (auto& anode : anodes) anode = ion.music;
    musics->emplace_back().SetAll(anodes, anodes, anodes, anodes, anodes);

    Float_t x[7] = {};
    Bool_t valid[7] = {true, true, true, true, true, true, false};
    Int_t sums[7][4] = {};
    // All positions and angles are 0: every ion is on the central path.
    tpcs->emplace_back().SetAll(x, valid, sums, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 
                                0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0);
}

struct Result
{
    double z, aoq, dEdeg, musicEnergy, sc11Energy, sc11Sc21Time;
    std::vector<Float_t> zMultihit, aoqMultihit, dEdegMultihit;
    FrsMultiHitItem multihit;
};

std::vector<Result> RunTask(const std::vector<Ion>& ions, const Parameters& parameters, bool corrected, bool select)
{
    FairRunOnline run;
    EventHeader header;
    auto* manager = FairRootManager::Instance();
    manager->Register("EventHeader.", "EventHeader", &header, false);
    manager->RegisterAny("FrsTpatData", tpats, false);
    manager->RegisterAny("FrsScalerData", scalers, false);
    manager->RegisterAny("FrsCalSciData", scintillators, false);
    manager->RegisterAny("FrsCalMusicData", musics, false);
    manager->RegisterAny("FrsCalTpcData", tpcs, false);

    auto* task = new FrsCal2Hit;
    task->SetOnline(true);
    if (corrected) task->UseCorrectedIds();
    if (select) task->SelectIons();
    assert(task->Init() == kSUCCESS);
    const auto* hits = manager->InitObjectAs<const std::vector<FrsHitItem>*>("FrsHitData");
    const auto* multihits = manager->InitObjectAs<const std::vector<FrsMultiHitItem>*>("FrsMultiHitData");
    assert(hits && multihits);

    std::vector<Result> results;
    for (const auto& ion : ions)
    {
        Fill(ion, parameters);
        task->Exec("");
        assert(hits->size() == 1 && multihits->size() == 1);
        const auto& hit = hits->front();
        const auto& multihit = multihits->front();
        results.push_back({hit.Get_ID_z41(), hit.Get_ID_AoQ_s2s4(), hit.Get_ID_dEdeg_z41(), hit.Get_music41_dE(),
                           hit.Get_sci_e_11(), hit.Get_sci_tof_11_21(),
                           multihit.Get_ID_z41_mhtdc(), multihit.Get_ID_AoQ_s2s4_mhtdc(), multihit.Get_ID_dEdeg_z41_mhtdc(), multihit});
        task->FinishEvent();
    }
    return results;
}

// FairRoot keeps one manager per thread, so each run gets its own thread and outputs.
std::vector<Result> Run(const std::vector<Ion>& ions, const Parameters& parameters, bool corrected, bool select = false)
{
    return std::async(std::launch::async, [&] { return RunTask(ions, parameters, corrected, select); }).get();
}

bool Near(double a, double b, double tolerance) { return std::abs(a - b) < tolerance; }

void Print(const char* title, const Result& r)
{
    std::cout << title << ": Z " << r.z << ", A/Q " << r.aoq << ", dEdeg " << r.dEdeg << " | multi-hit TDC: Z "
              << (r.zMultihit.empty() ? NAN : r.zMultihit[0]) << ", A/Q " << (r.aoqMultihit.empty() ? NAN : r.aoqMultihit[0])
              << ", dEdeg " << (r.dEdegMultihit.empty() ? NAN : r.dEdegMultihit[0]) << "\n";
}

void TestIdentification()
{
    const Ion first{0.80, 1500}, noMusic{0.75, 0}, second{0.75, 1500};
    {
        Parameters setup(s101::setup);
        const auto alone = Run({second}, setup, true)[0];
        const auto old = Run({first, noMusic, second}, setup, false);
        const auto fixed = Run({first, noMusic, second}, setup, true);
        Print("s101 alone          ", alone);
        Print("s101 first          ", fixed[0]);
        Print("s101 no MUSIC, before", old[1]);
        Print("s101 no MUSIC, now   ", fixed[1]);
        Print("s101 third, before  ", old[2]);
        Print("s101 third, now     ", fixed[2]);

        assert(alone.z > 20 && alone.z < 100 && alone.aoq > 1 && alone.aoqMultihit.size() == 1);

        // Without the correction the energy, and so Z, is that of the ion before.
        assert(old[1].musicEnergy == old[0].musicEnergy && old[1].z > 20);
        // With it, no MUSIC signal means no Z. A/Q does not need MUSIC and stays.
        assert(fixed[1].musicEnergy == 0 && fixed[1].z == 0 && fixed[1].zMultihit.at(0) == -999);
        assert(Near(fixed[1].aoq, alone.aoq, 0.01));

        // The energy loss used the velocity of the first ion of the run.
        assert(!Near(old[2].dEdegMultihit.at(0), alone.dEdegMultihit.at(0), 5));
        assert(Near(fixed[2].dEdegMultihit.at(0), alone.dEdegMultihit.at(0), 0.5));
        assert(Near(fixed[2].z, alone.z, 0.01) && Near(fixed[2].dEdeg, alone.dEdeg, 0.5));

        // An ordinary first ion is the same either way.
        assert(Near(old[0].z, fixed[0].z, 1e-6) && Near(old[0].aoq, fixed[0].aoq, 1e-6));
    }
    {
        // Both sides of SC11 count. Before, the right side was used twice.
        Parameters setup(s101::setup);
        setup.sci.tof_brr1 = 1; // not set in the setup file, so undefined without the correction
        Ion ion;
        ion.sc11Left = 400, ion.sc11Right = 900, ion.sc11Sc21Left = 1000, ion.sc11Sc21Right = 2000;
        Ion noLeft = ion;
        noLeft.sc11Left = 0;
        const auto old = Run({ion, noLeft}, setup, false);
        const auto fixed = Run({ion, noLeft}, setup, true);
        const double left = 1000 * setup.sci.tac_factor[9], right = 2000 * setup.sci.tac_factor[10];
        std::cout << "SC11 energy: " << old[0].sc11Energy << " before, " << fixed[0].sc11Energy << " now. SC11-SC21 time: "
                  << old[0].sc11Sc21Time << " before, " << fixed[0].sc11Sc21Time << " now" << std::endl;
        assert(Near(old[0].sc11Energy, 900, 0.01) && Near(fixed[0].sc11Energy, 600, 0.01));
        assert(Near(old[1].sc11Energy, 900, 0.01) && fixed[1].sc11Energy == 0);
        assert(Near(old[0].sc11Sc21Time, right, 0.1) && Near(fixed[0].sc11Sc21Time, (left + right) / 2, 0.1));
        assert(Near(old[0].z, fixed[0].z, 1e-6) && Near(old[0].aoq, fixed[0].aoq, 1e-6));
    }
    {
        // The magnetic rigidity before S2 is unknown with this setup, so the energy loss is left out.
        Parameters setup(s115::setup);
        const auto old = Run({first, second}, setup, false);
        const auto fixed = Run({first, second}, setup, true);
        Print("s115 before", old[1]);
        Print("s115 now   ", fixed[1]);
        assert(old[1].dEdeg < -10 && fixed[1].dEdeg == 0 && fixed[1].dEdegMultihit.at(0) == -999);
        assert(Near(old[1].z, fixed[1].z, 1e-6) && Near(old[1].aoq, fixed[1].aoq, 1e-6));
    }
    {
        // This setup takes the S2 position from SC21. A second SC11 hit must not cost the ion its S2-S4 identification.
        Parameters setup(s101::setup);
        assert(setup.id.x_s2_select == 2);
        const auto fixed = Run({Ion{0.75, 1500, 1}}, setup, true)[0];
        Print("SC21 position, two SC11 hits", fixed);
        assert(fixed.aoqMultihit.size() == 1 && Near(fixed.aoqMultihit[0], fixed.aoq, 0.1));
    }
}

void TestIonSelection()
{
    Parameters setup(s101::setup);
    const double length = setup.id.mhtdc_length_sc2141 / 0.299792458;
    // Two ions 150 ns apart with a different velocity, each 100 ns from SC11 to SC21.
    const double slowTof = length / 0.70, fastTof = length / 0.75;
    Ion fast, slow, both;
    fast.sc11Times = {-100}, fast.sc21Hits = {{0}}, fast.sc41Times = {fastTof};
    slow.sc11Times = {50}, slow.sc21Hits = {{150}}, slow.sc41Times = {150 + slowTof};
    both.sc11Times = {-100, 50}, both.sc21Hits = {{0}, {150}}, both.sc41Times = {fastTof, 150 + slowTof};
    const auto alone = Run({fast, slow}, setup, true);
    assert(alone[0].aoqMultihit.size() == 1 && alone[1].aoqMultihit.size() == 1);
    assert(!Near(alone[0].aoqMultihit[0], alone[1].aoqMultihit[0], 0.1));
    const auto isFast = [&](float aoq) { return Near(aoq, alone[0].aoqMultihit[0], 0.01); };
    const auto isSlow = [&](float aoq) { return Near(aoq, alone[1].aoqMultihit[0], 0.01); };

    // Without the selection, signals of different ions are combined too, even the left and right sides of SC21,
    // and no pairs are stored.
    const auto old = Run({both}, setup, true)[0];
    assert(old.aoqMultihit.size() == 5 && old.multihit.Get_ID_AoQ_s1s2_mhtdc().size() == 3);
    assert(old.multihit.Get_ID_AoQ_corr_s2s4_selected_mhtdc().empty());

    TFrsConfiguration::Set_tof_limit_2111(90, 110);
    TFrsConfiguration::Set_tof_limit_4121(120, 250);
    assert(Run({both}, setup, true)[0].aoqMultihit == old.aoqMultihit); // the limits belong to the selection
    for (bool corrected : {false, true})
    {
        const auto result = Run({both}, setup, corrected, true)[0];
        assert(result.multihit.Get_ID_AoQ_s1s2_mhtdc().size() == 2);
        assert(result.aoqMultihit.size() == 2 && isFast(result.aoqMultihit[0]) && isSlow(result.aoqMultihit[1]));
        const auto& s1s2 = result.multihit.Get_ID_beta_s1s2_selected_mhtdc();
        const auto& s2s4 = result.multihit.Get_ID_beta_s2s4_selected_mhtdc();
        assert(s1s2.size() == 2 && s2s4.size() == 2 && Near(s2s4[0], 0.75, 0.001) && Near(s2s4[1], 0.70, 0.001));
        assert(result.multihit.Get_ID_z41_selected_mhtdc() == result.zMultihit);
        assert(result.multihit.Get_ID_z21_selected_mhtdc().size() == 2 && result.multihit.Get_ID_z42_selected_mhtdc().size() == 2);
    }

    // An SC21 signal that fits an SC41 signal but no SC11 signal.
    Ion noise = both;
    noise.sc21Hits.push_back({41});
    assert(Run({noise}, setup, true, true)[0].aoqMultihit.size() == 3);
    setup.id.sci11_in = 1;
    assert(Run({noise}, setup, true)[0].aoqMultihit.size() > 5); // only used by the selection
    const auto matched = Run({noise}, setup, true, true)[0];
    assert(matched.aoqMultihit.size() == 2 && isFast(matched.aoqMultihit[0]) && isSlow(matched.aoqMultihit[1]));

    // Without an SC11 signal the S2-S4 identification depends on sci11_in, and there is no pair either way.
    Ion noSc11 = fast;
    noSc11.sc11Times.clear();
    auto result = Run({noSc11}, setup, true, true)[0];
    assert(result.aoqMultihit.empty() && result.multihit.Get_ID_AoQ_corr_s2s4_selected_mhtdc().empty());
    setup.id.sci11_in = 0;
    result = Run({noSc11}, setup, true, true)[0];
    assert(result.aoqMultihit.size() == 1 && isFast(result.aoqMultihit[0]));
    assert(result.multihit.Get_ID_AoQ_corr_s2s4_selected_mhtdc().empty());

    // The first ion is accepted from S1 to S2 but too far out for S2 to S4: the pair is the second ion only.
    Ion outside = both;
    outside.sc21Hits[0].x = 150;
    result = Run({outside}, setup, true, true)[0];
    assert(result.multihit.Get_ID_AoQ_s1s2_mhtdc().size() == 2 && result.aoqMultihit.size() == 1);
    const auto& s1s2 = result.multihit.Get_ID_AoQ_corr_s1s2_selected_mhtdc();
    const auto& s2s4 = result.multihit.Get_ID_AoQ_corr_s2s4_selected_mhtdc();
    assert(s1s2.size() == 1 && s1s2[0] == result.multihit.Get_ID_AoQ_corr_s1s2_mhtdc()[1]);
    assert(s2s4.size() == 1 && isSlow(s2s4[0]));

    // The time and left-right limits remove signals: SC21 at channel 100000 and 106000, 0.96 ns between its two sides.
    TFrsConfiguration::Set_sci_limit_21l(103000, 110000);
    result = Run({both}, setup, true, true)[0];
    assert(result.aoqMultihit.size() == 1 && isSlow(result.aoqMultihit[0]));
    TFrsConfiguration::Set_sci_limit_21l(0, 1e9);
    TFrsConfiguration::Set_scilr_mhtdc_limit(0.5);
    assert(Run({both}, setup, true, true)[0].aoqMultihit.empty());
    TFrsConfiguration::Set_scilr_mhtdc_limit(40);
    std::cout << "Two ions 150 ns apart: " << old.aoqMultihit.size() << " S2-S4 combinations before, 2 with the selection" << std::endl;
}

void TestGates(const std::string& config)
{
    TRandom3 random(1);
    for (const auto* file : {"s100/frs/Gates/162Eu", "s100/frs/Gates/162Eu_new", "s100/frs/Gates/163Eu",
                             "s100/frs/Gates/164Gd", "s100/frs/Gates/166Tb", "s100/frs/Gates/166Tb_maybe",
                             "s100/frs/Gates/191Pt", "s100/frs/Gates/191Pt2", "s100/frs/Gates/192Pt",
                             "s100/frs/Gates/195Au", "s100/frs/Gates/196Au", "s101/frs/107Ag", "s101/frs/82Nb_mhtdc",
                             "s101/frs/82Nb_nice", "s101/frs/84Nb", "s101/frs/84Nb_mhtdc", "s101/frs/84Nb_nice",
                             "s101/frs/Nblow", "s101/frs/big", "s101/frs/new82Nb", "s101/frs/new82Nb2",
                             "s101/frs/rightblob", "s115/frs/69Se", "s115/frs/69Se_Mar2", "s115/frs/70Br",
                             "s115/frs/70Se_Mar3", "s115/frs/71Br", "s115/frs/71Br_Mar3", "s115/frs/Se69gate",
                             "s181/frs/Gates/zHeavy"})
    {
        FrsGate gate(file, config + "/" + file + ".root");
        const int trials = 1000000;
        int passed = 0;
        for (int i = 0; i < trials; ++i)
        {
            const double z = random.Uniform(20, 100);
            passed += gate.PassedGate(z, z + random.Uniform(-1, 1), random.Uniform(-50, 50), random.Uniform(-50, 50),
                                      random.Uniform(1.8, 3), 0, 0);
        }
        std::cout << file << ": " << passed << " of " << trials << " random ions pass" << std::endl;
        // The widest gate, zHeavy, only asks for Z between 79 and 91.
        assert(passed > 0 && passed < trials / 5);
    }

    bool stopped = false;
    try { FrsGate missing("missing", config + "/no_such_gate.root"); }
    catch (const std::runtime_error&) { stopped = true; }
    assert(stopped);
}
} // namespace

int main()
{
    fair::Logger::SetConsoleSeverity("error");
    const char* source = gSystem->Getenv("VMCWORKDIR");
    assert(source);
    const std::string config = std::string(source) + "/config";
    ROOT::EnableThreadSafety();
    TFrsConfiguration::SetCrateMapFile(config + "/s101/frs/crate_map.txt");
    for (int i = 1; i <= 66; ++i) scalers->emplace_back().SetAll(i, 0);

    TestIdentification();
    TestIonSelection();
    TestGates(config);
    std::cout << "All FRS identification checks passed\n";
}
