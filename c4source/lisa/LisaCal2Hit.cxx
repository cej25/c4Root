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
 *                      E.M. Gandolfo, C.E. Jones                             *
 *                              13.08.25                                      *
 ******************************************************************************/
#include "LisaCal2Hit.h"

#include "Atima.h"
#include "EventHeader.h"
#include "FrsHitData.h"
#include "LisaCalData.h"
#include "TFrsConfiguration.h"
#include "TLisaConfiguration.h"
#include "c4Logger.h"

#include "FairRootManager.h"

#include <cmath>

namespace
{
    constexpr float unknown = -999;
    constexpr int undecided = -5;
    constexpr double nucleon_mass = 931.494; // MeV

    // Limits from lisa-dev, in units of Z (and of N between S2 and S4)
    constexpr double max_rise = 0.2;       // S2 to S4: a larger rise is not one ion
    constexpr double max_fall = 7;         // S2 to S4: a larger fall is not one ion
    constexpr double max_layer_rise = 0.5; // one layer to the next: a larger rise is not one ion
    constexpr double max_lisa_rise = 1;    // MUSIC21 to any layer
    constexpr double max_lisa_fall = 6;    // MUSIC21 to any layer

    double Beta(double energy)
    {
        const double gamma = 1 + energy / nucleon_mass;
        return std::sqrt(1 - 1 / (gamma * gamma));
    }

    // One value for the event: the ions have to agree
    void Combine(int& flag, int value, bool first)
    {
        if (first) flag = value;
        else if (flag != value) flag = undecided;
    }
}

LisaCal2Hit::LisaCal2Hit()
    :   FairTask("LisaCal2Hit")
    ,   lisa_config(TLisaConfiguration::GetInstance())
    ,   lisaHitArray(new std::vector<LisaHitItem>)
{
}

LisaCal2Hit::~LisaCal2Hit()
{
    delete lisaHitArray;
}

InitStatus LisaCal2Hit::Init()
{
    if (!TLisaConfiguration::HasWhiteRabbit())
    {
        c4LOG(warn, "LisaCal2Hit is left out: this LISA data has no White Rabbit time, so there is no FRS data with it.");
        active = false;
        return kSUCCESS;
    }

    FairRootManager* mgr = FairRootManager::Instance();
    c4LOG_IF(fatal, NULL == mgr, "FairRootManager not found");

    header = (EventHeader*)mgr->GetObject("EventHeader.");
    c4LOG_IF(error, !header, "Branch EventHeader. not found");

    lisaCalArray = mgr->InitObjectAs<decltype(lisaCalArray)>("LisaCalData");
    c4LOG_IF(fatal, !lisaCalArray, "Branch LisaCalData not found!");

    frsHitArray = mgr->InitObjectAs<decltype(frsHitArray)>("FrsHitData");
    c4LOG_IF(fatal, !frsHitArray, "Branch FrsHitData not found!");

    multihitArray = mgr->InitObjectAs<decltype(multihitArray)>("FrsMultiHitData");
    c4LOG_IF(fatal, !multihitArray, "Branch FrsMultiHitData not found!");

    mgr->RegisterAny("LisaHitData", lisaHitArray, !fOnline);

    if (!TLisaConfiguration::MaterialsFile().empty()) atima = std::make_unique<Atima>(TLisaConfiguration::MaterialsFile());
    if (!atima || !lisa_config->ZCalibrationLoaded())
        c4LOG(warn, "Reactions are only looked for between S2 and S4, not in each LISA layer: that needs SetMaterialsFile() and SetZCalibrationFile().");

    return kSUCCESS;
}

void LisaCal2Hit::Exec(Option_t* option)
{
    lisaHitArray->clear();
    if (!active || frsHitArray->empty() || multihitArray->empty() || lisaCalArray->empty()) return;

    AddHits(frsHitArray->at(0));

    const auto& ions = multihitArray->at(0);
    const size_t n = ions.Get_ID_beta_s1s2_selected_mhtdc().size();
    events_with_both++;
    ions_followed += n;

    for (size_t i = 0; i < n; i++)
    {
        FollowIon({ions.Get_ID_beta_s1s2_selected_mhtdc()[i],
                   ions.Get_ID_AoQ_corr_s1s2_selected_mhtdc()[i], ions.Get_ID_z21_selected_mhtdc()[i],
                   ions.Get_ID_AoQ_corr_s2s4_selected_mhtdc()[i], ions.Get_ID_z41_selected_mhtdc()[i]});
    }
}

// Copy the LISA hits, and find the one in each layer that belongs to the ion: the largest dE/dx near the FRS track.
void LisaCal2Hit::AddHits(const FrsHitItem& frs)
{
    const auto& tracking = lisa_config->Tracking();
    const bool tracked = frs.Get_tpc_x_s2_foc_22_23() > unknown && frs.Get_tpc_y_s2_foc_22_23() > unknown;

    lisaHitArray->reserve(lisaCalArray->size()); // hit_in_layer points into it
    hit_in_layer.assign(lisa_config->NLayers(), nullptr);

    for (const auto& cal : *lisaCalArray)
    {
        auto& hit = lisaHitArray->emplace_back();
        hit.wr_t = cal.Get_wr_t();
        hit.wr_id = cal.Get_wr_id();
        hit.board_id = cal.Get_board_id();
        hit.layer_id = cal.Get_layer_id();
        hit.city = cal.Get_city();
        hit.xposition = cal.Get_xposition();
        hit.yposition = cal.Get_yposition();
        hit.thickness = cal.Get_thickness();
        hit.energy = cal.Get_energy();
        hit.energy_MWD = cal.Get_energy_MWD();
        hit.energy_GM = cal.Get_energy_GM();
        hit.energy_MWD_GM = cal.Get_energy_MWD_GM();
        hit.de_dx = cal.Get_de_dx();
        hit.de_dx_GM = cal.Get_de_dx_GM();
        hit.board_event_time = cal.Get_board_event_time();
        hit.ch_event_time = cal.Get_channel_event_time();
        hit.event_no = header ? header->GetEventno() : 0;
        hit.pileup = cal.Get_pileup();
        hit.overflow = cal.Get_overflow();

        if (hit.layer_id < 1 || hit.layer_id > (int)hit_in_layer.size()) continue;

        if (!tracking.empty())
        {
            const auto found = tracking.find(hit.layer_id);
            if (!tracked || found == tracking.end()) continue;

            const auto& layer = found->second;
            hit.tpc_x_on_lisa = frs.Get_tpc_angle_x_s2_foc_22_23() / 1000. * layer.distance + frs.Get_tpc_x_s2_foc_22_23();
            hit.tpc_y_on_lisa = frs.Get_tpc_angle_y_s2_foc_22_23() / 1000. * layer.distance + frs.Get_tpc_y_s2_foc_22_23();
            if (std::abs(std::floor((hit.tpc_x_on_lisa - layer.x_edge) / layer.x_pitch) - hit.xposition) > 1) continue;
            if (std::abs(std::floor((hit.tpc_y_on_lisa - layer.y_edge) / layer.y_pitch) - hit.yposition) > 1) continue;
        }

        auto& best = hit_in_layer[hit.layer_id - 1];
        if (!best || hit.de_dx_GM > best->de_dx_GM) best = &hit;
    }
}

void LisaCal2Hit::FollowIon(const Ion& ion)
{
    int reaction = undecided;
    if (ion.z_s2 > 0 && ion.z_s4 > 0 && ion.aoq_s2 > 0 && ion.aoq_s4 > 0)
    {
        const double z_fall = ion.z_s2 - ion.z_s4;
        const double n_fall = (ion.aoq_s2 * std::round(ion.z_s2) - ion.z_s2) - (ion.aoq_s4 * std::round(ion.z_s4) - ion.z_s4);
        if (z_fall >= -max_rise && z_fall <= max_fall && n_fall >= -max_rise && n_fall <= max_fall)
            reaction = z_fall >= min_fall_s2s4 || n_fall >= min_fall_s2s4;
    }

    for (auto& hit : *lisaHitArray)
    {
        const bool first = hit.beta_s1s2.empty();
        Combine(hit.global_reactions, reaction, first);
        hit.beta_s1s2.emplace_back(ion.beta);
        hit.beta_before_lisa.emplace_back(unknown);
        hit.z_lisa.emplace_back(unknown);
        hit.beta_after_layer.emplace_back(unknown);
    }

    FollowThroughLisa(ion, reaction);
}

void LisaCal2Hit::FollowThroughLisa(const Ion& ion, int reaction)
{
    const bool first = lisaHitArray->front().beta_s1s2.size() == 1;
    const size_t layers = hit_in_layer.size();
    std::vector<int> found(layers, undecided); // did the ion react in front of this layer?
    int after = undecided;

    if (atima && lisa_config->ZCalibrationLoaded() && reaction != undecided)
    {
        const double primary_z = TFrsConfiguration::GetInstance()->FRS()->primary_z;
        const auto& calibration = lisa_config->ZCalibrationCoefficients();
        const double neutrons_s4 = ion.aoq_s4 * std::round(ion.z_s4) - ion.z_s4;

        double mass = ion.aoq_s2 * std::round(ion.z_s2);
        double energy = nucleon_mass * (1 / std::sqrt(1 - ion.beta * ion.beta) - 1); // MeV per nucleon
        energy = atima->EnergyAfter(std::round(mass), std::round(ion.z_s2), energy);
        if (energy > 0) for (auto& hit : *lisaHitArray) hit.beta_before_lisa.back() = Beta(energy);

        double z_before = ion.z_s2;
        bool reacted = false;
        for (size_t i = 0; i < layers && energy > 0; i++)
        {
            LisaHitItem* hit = hit_in_layer[i];
            if (!hit || !(hit->de_dx_GM > 0)) break;
            const auto coefficients = calibration.find({hit->layer_id, {hit->xposition, hit->yposition}});
            if (coefficients == calibration.end()) break;

            const double beta = Beta(energy);
            const double primary_de_dx = coefficients->second.first / (beta * beta) + coefficients->second.second;
            if (!(primary_de_dx > 0)) break;
            const double z = primary_z * std::sqrt(hit->de_dx_GM / primary_de_dx);

            // These are not the same ion, or not only this one
            if (std::abs(ion.z_s2 - z) > max_lisa_fall || z > ion.z_s2 + max_lisa_rise || z > z_before + max_layer_rise) break;
            if (reacted && z > ion.z_s4 + max_layer_rise) break;

            found[i] = reaction == 1 && !reacted && z_before - z >= min_fall_lisa;
            if (found[i])
            {
                // The fragment keeps the velocity. Its neutrons are taken as the ones it has at S4.
                reacted = true;
                mass = z + neutrons_s4;
            }

            energy -= hit->de_dx_GM * hit->thickness / mass;
            hit->z_lisa.back() = z;
            if (energy > 0) hit->beta_after_layer.back() = Beta(energy);
            z_before = z;

            if (i + 1 == layers) after = reaction == 1 && !reacted && ion.z_s4 <= z - min_fall_lisa;
        }
    }

    for (size_t i = 0; i < layers; i++)
    {
        if (!hit_in_layer[i]) continue;
        Combine(hit_in_layer[i]->global_reactions_on_lisa_z, found[i] == undecided ? undecided : reaction, first);
        Combine(hit_in_layer[i]->lisa_reactions_z, found[i], first);
        if (i + 1 == layers) Combine(hit_in_layer[i]->after_lisa_reactions_z, after, first);
    }
}

void LisaCal2Hit::FinishTask()
{
    if (events_with_both > 0 && ions_followed == 0)
        c4LOG(warn, "No ion was followed from S2 to S4 in " << events_with_both << " events with LISA and the FRS. LisaCal2Hit needs FrsCal2Hit::SelectIons().");
}
