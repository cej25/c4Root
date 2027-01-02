// Build the frs_empty_events_test target and run it in the configured c4Root environment.
// Checks with made-up raw data that, with FrsReader::SkipEmptyEvents(), events without FRS data leave no trace:
// the ions come out exactly as if those events were not there. Without it, every such event still gives an empty hit.
#undef NDEBUG
#include <cassert>

#include "EventHeader.h"
#include "FairLogger.h"
#include "FairRootManager.h"
#include "FairRunOnline.h"
#include "FrsCal2Hit.h"
#include "FrsHitData.h"
#include "FrsRaw2Cal.h"
#include "FrsReader.h"
#include "TFrsConfiguration.h"
#include "TSystem.h"
#include "ext_data_struct_info.hh"

#include "Riostream.h"

#include <cmath>
#include <future>
#include <iostream>
#include <memory>
#include <random>
#include <string>
#include <vector>

// The setup file uses cout and endl without std.
namespace s101
{
using namespace std;
#include "../../config/s101/frs/setup_302_008_2025_conv.C"
}

namespace
{
using Bank = EXT_STR_h101_frs_onion;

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
};

// Signals in every part of the FRS, each of them missing now and then.
void FillIon(Bank& bank, int seed, const Parameters& p)
{
    std::mt19937 random(seed);
    const auto between = [&](int low, int high) { return std::uniform_int_distribution<int>(low, high)(random); };
    const auto missing = [&] { return between(0, 9) == 0; };
    bank.WR_T[0] = seed, bank.WR_T[1] = 7;
    bank.TPAT = 1;
    for (auto& bankOfScalers : bank.SCALERS)
        for (int i = 0; i < 32; ++i) bankOfScalers.I[i] = i + 1, bankOfScalers.v[i] = 10 * seed, bankOfScalers._ = i + 1;

    const auto* config = TFrsConfiguration::GetInstance();
    const auto tof = p.id.id_tofoff2 - p.id.id_path2 / (0.70 + 0.001 * between(0, 99));
    const auto side = (2 * tof - p.sci.tof_a2) / (p.sci.tof_bll2 + p.sci.tof_brr2);
    for (int channel = 0; channel < 32; ++channel)
    {
        if (!missing()) bank.SCI_TAC_DEI[bank.SCI_TAC_DE] = channel + 1, bank.SCI_TAC_DEv[bank.SCI_TAC_DE++] = between(100, 3900);
        int time = between(300, 3900);
        if (channel == config->Get_dT_21l_21r_chan()) time = between(2000, 2150); // near the centre of SC21
        if (channel == config->Get_dT_21l_41l_chan()) time = std::lround((side + p.sci.tac_off[2]) / p.sci.tac_factor[2]);
        if (channel == config->Get_dT_21r_41r_chan()) time = std::lround((side + p.sci.tac_off[3]) / p.sci.tac_factor[3]);
        if (!missing()) bank.SCI_TAC_DTI[bank.SCI_TAC_DT] = channel + 1, bank.SCI_TAC_DTv[bank.SCI_TAC_DT++] = time;
        const int hits = missing() ? 0 : between(1, 2);
        if (hits == 0) continue;
        for (int i = 0; i < hits; ++i) bank.SCI_MHTDC_Tv[bank.SCI_MHTDC_T++] = between(10000, 12000);
        bank.SCI_MHTDC_LOT = bank.SCI_MHTDC_T;
        bank.SCI_MHTDC_TMI[bank.SCI_MHTDC_TM] = channel + 1, bank.SCI_MHTDC_TME[bank.SCI_MHTDC_TM++] = bank.SCI_MHTDC_T;
    }
    for (auto& chamber : bank.MUSIC)
    {
        if (missing()) continue;
        const int energy = between(1000, 3000);
        for (int i = 0; i < 8; ++i) chamber.EI[i] = i + 1, chamber.Ev[i] = energy + between(0, 50), chamber.E = i + 1;
    }
    for (auto& tpc : bank.TPC_ADC)
        for (int i = 0; i < 8; ++i) tpc.I[i] = i + 1, tpc.v[i] = between(0, 4000), tpc._ = i + 1;
    for (int channel = 0; channel < 128; ++channel)
    {
        if (missing()) continue;
        bank.TPC_TDC_Tv[bank.TPC_TDC_T++] = channel >= 96 ? 10000 : between(14000, 15000);
        bank.TPC_TDC_LOT = bank.TPC_TDC_T;
        bank.TPC_TDC_TMI[bank.TPC_TDC_TM] = channel + 1, bank.TPC_TDC_TME[bank.TPC_TDC_TM++] = bank.TPC_TDC_T;
    }
}

struct Result
{
    std::vector<std::vector<float>> ions;
    std::size_t emptyHits = 0;
};

std::vector<float> Values(const FrsHitItem& hit, const FrsMultiHitItem& multihit)
{
    std::vector<float> values{
        float(hit.Get_wr_t()), hit.Get_sci_e_11(), hit.Get_sci_x_11(), hit.Get_sci_e_21(), hit.Get_sci_x_21(), hit.Get_sci_e_41(), hit.Get_sci_x_41(), hit.Get_sci_e_42(),
        hit.Get_sci_tof_11_21(), hit.Get_sci_tof_21_41(), hit.Get_sci_tof_22_41(), hit.Get_music21_dE(), hit.Get_music41_dE(), hit.Get_music42_dE(), hit.Get_music41_dE_cor(),
        hit.Get_ID_x1(), hit.Get_ID_x2(), hit.Get_ID_y2(), hit.Get_ID_a2(), hit.Get_ID_x4(), hit.Get_ID_a4(), hit.Get_ID_beta_s1s2(), hit.Get_ID_AoQ_s1s2(), hit.Get_ID_z21(),
        hit.Get_ID_beta_s2s4(), hit.Get_ID_AoQ_s2s4(), hit.Get_ID_z41(), hit.Get_ID_z42(), hit.Get_ID_dEdegoQ(), hit.Get_ID_dEdeg_z41()};
    for (const auto* list : {&multihit.Get_ID_s1x_mhtdc(), &multihit.Get_ID_AoQ_s1s2_mhtdc(), &multihit.Get_ID_z21_mhtdc(), &multihit.Get_ID_s2x_s2s4_mhtdc(),
                             &multihit.Get_ID_beta_s2s4_mhtdc(), &multihit.Get_ID_AoQ_s2s4_mhtdc(), &multihit.Get_ID_z41_mhtdc(), &multihit.Get_ID_dEdeg_z41_mhtdc()})
    {
        values.push_back(list->size());
        values.insert(values.end(), list->begin(), list->end());
    }
    return values;
}

Result RunTasks(const Parameters& parameters, bool skip, int emptyBefore)
{
    FairRunOnline run;
    EventHeader header;
    auto* manager = FairRootManager::Instance();
    manager->Register("EventHeader.", "EventHeader", &header, false);

    auto bank = std::make_unique<Bank>();
    FrsReader reader(bank.get(), 0);
    reader.SetOnline(true);
    if (skip) reader.SkipEmptyEvents();
    ext_data_struct_info info;
    assert(reader.Init(&info));
    auto* calibrate = new FrsRaw2Cal;
    auto* identify = new FrsCal2Hit;
    calibrate->SetOnline(true), identify->SetOnline(true);
    identify->UseCorrectedIds();
    assert(calibrate->Init() == kSUCCESS && identify->Init() == kSUCCESS);
    const auto* hits = manager->InitObjectAs<const std::vector<FrsHitItem>*>("FrsHitData");
    const auto* multihits = manager->InitObjectAs<const std::vector<FrsMultiHitItem>*>("FrsMultiHitData");

    Result result;
    const auto event = [&](bool ion)
    {
        reader.Reset();
        assert(reader.Read());
        calibrate->Exec("");
        identify->Exec("");
        if (ion)
        {
            assert(hits->size() == 1 && multihits->size() == 1);
            result.ions.push_back(Values(hits->front(), multihits->front()));
        }
        else result.emptyHits += hits->size();
        calibrate->FinishEvent();
        identify->FinishEvent();
    };
    reader.Reset(); // sets the arrays of the reader
    for (int i = 1; i <= 2000; ++i)
    {
        *bank = {};
        for (int j = 0; j < emptyBefore; ++j) event(false);
        FillIon(*bank, i, parameters);
        event(true);
    }

    // Any part of the FRS data alone is enough to keep an event, as some parts can be missing.
    const auto kept = [&](auto set)
    {
        *bank = {};
        set();
        reader.Reset();
        assert(reader.Read());
        calibrate->Exec("");
        identify->Exec("");
        const bool stored = hits->size() == 1;
        calibrate->FinishEvent();
        identify->FinishEvent();
        return stored;
    };
    assert(kept([&] { bank->WR_T[3] = 1; }) && kept([&] { bank->TM_WR_T[0] = 1; }) && kept([&] { bank->TPAT = 1; }));
    assert(kept([&] { bank->SCALERS[1]._ = 1, bank->SCALERS[1].I[0] = 1; }));
    assert(kept([&] { bank->SCI_TAC_DE = 1, bank->SCI_TAC_DEI[0] = 1; }) && kept([&] { bank->SCI_TAC_DT = 1, bank->SCI_TAC_DTI[0] = 1; }));
    assert(kept([&] { bank->SCI_MHTDC_TM = 1, bank->SCI_MHTDC_TMI[0] = 1; }) && kept([&] { bank->TPC_TDC_TM = 1, bank->TPC_TDC_TMI[0] = 1; }));
    assert(kept([&] { bank->TPC_ADC[6]._ = 1, bank->TPC_ADC[6].I[0] = 1; }));
    assert(kept([&] { bank->MUSIC[4].E = 1, bank->MUSIC[4].EI[0] = 1; }) && kept([&] { bank->MUSIC[0].TM = 1, bank->MUSIC[0].TMI[0] = 1; }));
    return result;
}

// FairRoot keeps one manager per thread, so each run gets its own thread and outputs.
Result Run(const Parameters& parameters, bool skip, int emptyBefore)
{
    return std::async(std::launch::async, [&] { return RunTasks(parameters, skip, emptyBefore); }).get();
}
}

int main()
{
    fair::Logger::SetConsoleSeverity("error");
    const char* source = gSystem->Getenv("VMCWORKDIR");
    assert(source);
    TFrsConfiguration::SetConfigPath(std::string(source) + "/config/s101/frs/");
    TFrsConfiguration::SetCrateMapFile(std::string(source) + "/config/s101/frs/crate_map.txt");
    auto p = std::make_unique<Parameters>();
    s101::setup(&p->frs, &p->mw, &p->tpc, &p->music, &p->labr, &p->sci, &p->id, &p->si, &p->mrtof, &p->range);
    for (auto* sums : {&p->tpc.lim_csum1, &p->tpc.lim_csum2, &p->tpc.lim_csum3, &p->tpc.lim_csum4})
        for (auto& limit : *sums) limit[0] = -1e6, limit[1] = 1e6; // the made-up drift times do not add up
    TFrsConfiguration::SetParameters(&p->frs, &p->mw, &p->tpc, &p->music, &p->labr, &p->sci, &p->id, &p->si, &p->mrtof, &p->range);

    const auto alone = Run(*p, false, 0);
    const auto usual = Run(*p, false, 3);
    const auto skipped = Run(*p, true, 3);

    int identified = 0, multihit = 0;
    for (const auto& ion : alone.ions) identified += ion[26] > 20 && ion[25] > 1, multihit += ion.size() > 38;
    std::cout << alone.ions.size() << " made-up ions, " << identified << " with Z and A/Q, " << multihit << " with multi-hit TDC values. Empty hits: "
              << usual.emptyHits << " as usual, " << skipped.emptyHits << " with SkipEmptyEvents()" << std::endl;
    assert(identified > 500 && multihit > 200);
    assert(usual.emptyHits == 6000 && skipped.emptyHits == 0);
    assert(skipped.ions == alone.ions);
    assert(usual.ions.size() == alone.ions.size());
}
