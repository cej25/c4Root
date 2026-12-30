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
 *                       E.M. Gandolfo, C.E. Jones                            *
 *                               25.11.24                                     *
 ******************************************************************************/

#ifndef LisaHitData_H
#define LisaHitData_H

#include "TObject.h"
#include "TString.h"
#include <vector>

// A LISA hit together with the ion that the FRS identified, from LisaCal2Hit.
// Entry i of LisaHitData belongs to entry i of LisaCalData, which also has the trace.
// The lists have one entry per ion followed from S2 to S4 (FrsCal2Hit::SelectIons()), and -999 where a value is not known.
// The reaction flags are 1 for yes, 0 for no, and -5 if it could not be decided or the ions of the event disagree.
class LisaHitItem : public TObject
{
    public:
        LisaHitItem() = default;

        uint64_t Get_wr_t() const { return wr_t; }
        uint16_t Get_wr_id() const { return wr_id; }
        int Get_board_id() const { return board_id; }
        int Get_layer_id() const { return layer_id; }
        TString Get_city() const { return city; }
        int Get_xposition() const { return xposition; }
        int Get_yposition() const { return yposition; }
        float Get_thickness() const { return thickness; } // um
        float Get_energy() const { return energy; }
        float Get_energy_MWD() const { return energy_MWD; }
        float Get_energy_GM() const { return energy_GM; }
        float Get_energy_MWD_GM() const { return energy_MWD_GM; }
        float Get_de_dx() const { return de_dx; }
        float Get_de_dx_GM() const { return de_dx_GM; }
        uint64_t Get_board_event_time() const { return board_event_time; }
        uint64_t Get_channel_event_time() const { return ch_event_time; }
        uint64_t Get_evtno() const { return event_no; }
        int Get_pileup() const { return pileup; }
        int Get_overflow() const { return overflow; }

        // Where the FRS tracking crosses this layer (mm), -999 if not known
        float Get_tpc_x_on_lisa() const { return tpc_x_on_lisa; }
        float Get_tpc_y_on_lisa() const { return tpc_y_on_lisa; }

        // Per ion: Z from dE/dx in this layer, beta between S1 and S2, beta in front of layer 1, and beta behind this layer
        const std::vector<float>& Get_Z_lisa() const { return z_lisa; }
        const std::vector<float>& Get_beta_s1s2_correlated() const { return beta_s1s2; }
        const std::vector<float>& Get_beta_before_L1() const { return beta_before_lisa; }
        const std::vector<float>& Get_beta_after_layer() const { return beta_after_layer; }

        // The same as Get_beta_after_layer() if the hit is in that layer, otherwise empty
        std::vector<float> Get_beta_after_L1() const { return BetaAfter(1); }
        std::vector<float> Get_beta_after_L2() const { return BetaAfter(2); }
        std::vector<float> Get_beta_after_L3() const { return BetaAfter(3); }
        std::vector<float> Get_beta_after_L4() const { return BetaAfter(4); }
        std::vector<float> Get_beta_after_L5() const { return BetaAfter(5); }

        int Get_Global_Reactions() const { return global_reactions; } // between S2 and S4
        int Get_Global_Reactions_on_lisa_z() const { return global_reactions_on_lisa_z; } // the same, if the ion's Z was measured in this layer
        int Get_Lisa_Reactions_z() const { return lisa_reactions_z; } // between the layer before this one (or MUSIC21) and this one
        int Get_After_Lisa_Reactions_z() const { return after_lisa_reactions_z; } // behind the last layer; only decided on its hits

    private:
        friend class LisaCal2Hit;

        std::vector<float> BetaAfter(int layer) const { return layer_id == layer ? beta_after_layer : std::vector<float>(); }

        uint64_t wr_t = 0;
        uint16_t wr_id = 0;
        int board_id = 0;
        int layer_id = 0;
        TString city;
        int xposition = 0;
        int yposition = 0;
        float thickness = 0;
        float energy = 0;
        float energy_MWD = 0;
        float energy_GM = 0;
        float energy_MWD_GM = 0;
        float de_dx = 0;
        float de_dx_GM = 0;
        uint64_t board_event_time = 0;
        uint64_t ch_event_time = 0;
        uint64_t event_no = 0;
        int pileup = 0;
        int overflow = 0;

        float tpc_x_on_lisa = -999;
        float tpc_y_on_lisa = -999;
        std::vector<float> z_lisa;
        std::vector<float> beta_s1s2;
        std::vector<float> beta_before_lisa;
        std::vector<float> beta_after_layer;
        int global_reactions = -5;
        int global_reactions_on_lisa_z = -5;
        int lisa_reactions_z = -5;
        int after_lisa_reactions_z = -5;

    public:
        ClassDef(LisaHitItem, 1);
};

#endif
