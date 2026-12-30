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

#ifndef LisaCal2Hit_H
#define LisaCal2Hit_H

#include "FairTask.h"
#include "LisaHitData.h"

#include <memory>
#include <vector>

class Atima;
class EventHeader;
class FrsHitItem;
class FrsMultiHitItem;
class LisaCalItem;
class TLisaConfiguration;

// Follows each ion that the FRS identified through the LISA layers, and says where it reacted.
//
// Between S2 and S4: the ion reacted if Z or N fell. Needs FrsCal2Hit::SelectIons().
// In LISA: ATIMA gives the ion's velocity in front of layer 1. In each layer, velocity and dE/dx give Z, and the energy lost
// gives the velocity for the next one. The first layer where Z falls has the reaction in front of it.
//   Needs c4Root built with -DWITH_ATIMA=ON, and TLisaConfiguration::SetMaterialsFile() and SetZCalibrationFile().
//   With SetTrackingFile(), only hits within one detector of the FRS track are used. dE/dx has to be in MeV/um.
// The method and its limits are from the LISA team's lisa-dev branch.
class LisaCal2Hit : public FairTask
{
    public:
        LisaCal2Hit();
        virtual ~LisaCal2Hit();

        virtual InitStatus Init();
        virtual void Exec(Option_t* option);
        virtual void FinishTask();

        void SetOnline(Bool_t option) { fOnline = option; }

        // How far Z or N has to fall between S2 and S4, and Z from one LISA layer to the next, to count as a reaction.
        // With these values the loss of a single nucleon is mostly not seen, or not placed. Lower them if Z and N are sharp enough.
        void SetMinFallS2S4(double fall) { min_fall_s2s4 = fall; }
        void SetMinFallLisa(double fall) { min_fall_lisa = fall; }

    private:
        struct Ion { float beta, aoq_s2, z_s2, aoq_s4, z_s4; };

        void AddHits(const FrsHitItem& frs);
        void FollowIon(const Ion& ion);
        void FollowThroughLisa(const Ion& ion, int reaction);

        TLisaConfiguration const* lisa_config;
        std::unique_ptr<Atima> atima;

        EventHeader* header = nullptr;
        std::vector<LisaCalItem> const* lisaCalArray = nullptr;
        std::vector<FrsHitItem> const* frsHitArray = nullptr;
        std::vector<FrsMultiHitItem> const* multihitArray = nullptr;
        std::vector<LisaHitItem>* lisaHitArray;

        std::vector<LisaHitItem*> hit_in_layer; // the hit of the ion in each layer, from layer 1
        Bool_t fOnline = kFALSE;
        double min_fall_s2s4 = 1.2;
        double min_fall_lisa = 1;
        bool active = true;
        long events_with_both = 0;
        long ions_followed = 0;

    public:
        ClassDef(LisaCal2Hit, 1)
};

#endif
