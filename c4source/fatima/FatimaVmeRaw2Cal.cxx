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
 *                               C.E. Jones                                   *
 *                                06.05.25                                    *
 ******************************************************************************/

// FairRoot
#include "FairTask.h"
#include "FairLogger.h"
#include "FairRootManager.h"
#include "FairRunAna.h"
#include "FairRunOnline.h"
#include "FairRuntimeDb.h"

// c4
#include "c4Logger.h"

#include "TClonesArray.h"

#include "FatimaVmeRaw2Cal.h"
#include "TFatimaVmeConfiguration.h"

FatimaVmeRaw2Cal::FatimaVmeRaw2Cal()
    :   FairTask()
    ,   fNEvents(0)
    ,   header(nullptr)
    ,   fOnline(kFALSE)
    ,   fTimeMachineArray(new TClonesArray("TimeMachineData"))
    ,   qdcArray(nullptr)
    ,   tdcArray(nullptr)
    ,   qdcCalArray(new std::vector<FatimaVmeQDCCalItem>)
    ,   tdcCalArray(new std::vector<FatimaVmeTDCCalItem>)
    ,   residualArray(new std::vector<FatimaVmeResiduals>)
{
    fatima_vme_config = TFatimaVmeConfiguration::GetInstance();
}

// named constructor
FatimaVmeRaw2Cal::FatimaVmeRaw2Cal(const TString& name, Int_t verbose)
    :   FairTask(name, verbose)
    ,   fNEvents(0)
    ,   header(nullptr)
    ,   fOnline(kFALSE)
    ,   fTimeMachineArray(new TClonesArray("TimeMachineData"))
    ,   qdcArray(nullptr)
    ,   tdcArray(nullptr)
    ,   qdcCalArray(new std::vector<FatimaVmeQDCCalItem>)
    ,   tdcCalArray(new std::vector<FatimaVmeTDCCalItem>)
    ,   residualArray(new std::vector<FatimaVmeResiduals>)
{
    fatima_vme_config = TFatimaVmeConfiguration::GetInstance();
}

FatimaVmeRaw2Cal::~FatimaVmeRaw2Cal()
{
    c4LOG(info, "Deleting FatimaVmeRaw2Cal task");

    if (qdcCalArray) delete qdcCalArray;
    if (tdcCalArray) delete tdcCalArray;
    if (residualArray) delete residualArray;

}

InitStatus FatimaVmeRaw2Cal::Init()
{
    FairRootManager* mgr = FairRootManager::Instance();
    c4LOG_IF(fatal, NULL == mgr, "FairRootManager not found");

    header = (EventHeader*)mgr->GetObject("EventHeader.");
    c4LOG_IF(error, !header, "Branch EventHeader. not found");

    mgr->Register("FatimaVmeTimeMachineData", "FatimaVmeTimeMachineDataFolder", fTimeMachineArray, !fOnline);

    qdcArray = mgr->InitObjectAs<decltype(qdcArray)>("FatimaVmeQDCData");
    c4LOG_IF(fatal, !qdcArray, "Branch qdcArray not found!");

    tdcArray = mgr->InitObjectAs<decltype(tdcArray)>("FatimaVmeTDCData");
    c4LOG_IF(fatal, !tdcArray, "Branch tdcArray not found!");

    mgr->RegisterAny("FatimaVmeQDCCalData", qdcCalArray, !fOnline);
    mgr->RegisterAny("FatimaVmeTDCCalData", tdcCalArray, !fOnline);
    mgr->RegisterAny("FatimaVmeResiduals", residualArray, !fOnline);

    extra_signals = fatima_vme_config->ExtraSignals();
    tm_undelayed = fatima_vme_config->TM_Undelayed();
    tm_delayed = fatima_vme_config->TM_Delayed();
    sc41l = fatima_vme_config->SC41L();
    sc41r = fatima_vme_config->SC41R();
    calib_coeffs_QDC_E = fatima_vme_config->QDC_E_Calib();
    calib_coeffs_QDC_T = fatima_vme_config->QDC_T_Calib();
    calib_coeffs_TDC_T = fatima_vme_config->TDC_T_Calib();

    return kSUCCESS;
 
}


void FatimaVmeRaw2Cal::Exec(Option_t* option)
{
    qdcCalArray->clear();
    tdcCalArray->clear();
    residualArray->clear();
    //timeMachineArray->clear();

    int SC41Lcount= 0;
    int SC41Rcount = 0;
    std::vector<uint32_t> SC41L;
    std::vector<uint32_t> SC41R;
    std::vector<uint32_t> SC41L_E;
    std::vector<uint32_t> SC41R_E;

    int FatVME_TMUcount = 0;
    int FatVME_TMDcount = 0;
    std::vector<uint32_t> FatVME_TMU;
    std::vector<uint32_t> FatVME_TMD;
    std::vector<uint32_t> FatVME_TMU_E;
    std::vector<uint32_t> FatVME_TMD_E;

    for (auto const & tdcItem : *tdcArray)
    {   
        int det = tdcItem.Get_detector();
        if (det < 0) continue; // channel without a detector
        uint32_t timestamp_raw = tdcItem.Get_v1290_tdc_data();
        double timestamp = Calibrate_TDC_T(timestamp_raw, det);
        uint64_t wr_t = tdcItem.Get_wr_t();

        if (det >= 0)
        {   
            auto & entry = tdcCalArray->emplace_back();
            entry.SetAll(wr_t, det, timestamp, timestamp_raw);

        }
        
        double ts_sc41l = 0;
        double ts_sc41r = 0;
        double ts_tmd = 0;
        double ts_tmu = 0;

        auto & res_entry = residualArray->emplace_back();

        // put in residuals 
        if (det == sc41l && timestamp != 0.)
        {
            SC41L.emplace_back(timestamp);
            ts_sc41l = timestamp;
        }
        if (det == sc41r && timestamp != 0.)
        {
            SC41R.emplace_back(timestamp);
            ts_sc41r = timestamp; 
        }

        if (((det == tm_delayed) || (det == tm_undelayed)) && tm_delayed != 0 && tm_undelayed != 0)
        {
            new ((*fTimeMachineArray)[fTimeMachineArray->GetEntriesFast()]) TimeMachineData((det == tm_undelayed) ? (timestamp * 0.025) : (0), (det == tm_undelayed) ? (0) : (timestamp * 0.025), tdcItem.Get_wr_subsystem_id(), tdcItem.Get_wr_t());
        }

        if (det == tm_undelayed && timestamp != 0.)
        {
            FatVME_TMU.emplace_back((timestamp * 0.025));
            ts_tmu = timestamp * 0.025;
        }
        if (det == tm_delayed && timestamp != 0.)
        {
            FatVME_TMD.emplace_back((timestamp * 0.025));
            ts_tmd = timestamp * 0.025;
        }

        res_entry.SetAll(ts_sc41l, ts_sc41r, ts_tmu, ts_tmd);

    }

    for (auto const & qdcItem : *qdcArray)
    {
        int det = qdcItem.Get_detector();
        if (det < 0) continue; // channel without a detector
        uint32_t qlong_raw = qdcItem.Get_qlong_raw();
        double qlong = Calibrate_QDC_E(qlong_raw, det);
        uint32_t qshort_raw = qdcItem.Get_qshort_raw();
        uint32_t coarse_time = qdcItem.Get_coarse_time();
        double cal_coarse_time = Calibrate_QDC_T(coarse_time, det);
        double fine_time = qdcItem.Get_fine_time();
        double cal_fine_time = Calibrate_QDC_T(fine_time, det);
        uint64_t wr_t = qdcItem.Get_wr_t();
        int fine_bin = qdcItem.Get_fine_bin();

        if (det >= 0)
        {
            // and presumably create an entry for all of these
            auto & entry = qdcCalArray->emplace_back();
            entry.SetAll(wr_t, det, cal_coarse_time, cal_fine_time, fine_bin, qlong, qlong_raw, qshort_raw);

        }
    }
}


double FatimaVmeRaw2Cal::Calibrate_QDC_E(double E, int det_id)
{
    double Energy_c = calib_coeffs_QDC_E[det_id][0];
    for (int i = 1; i < 5; i++) Energy_c = Energy_c * E + calib_coeffs_QDC_E[det_id][i];
    Energy_c += (static_cast<double>(rand()) / static_cast<double>(RAND_MAX + 0.5));
    return Energy_c;
}

// gain matching?

double FatimaVmeRaw2Cal::Calibrate_TDC_T(unsigned long T, int det_id)
{
    return ((double) T) + calib_coeffs_TDC_T[det_id];
}

double FatimaVmeRaw2Cal::Calibrate_QDC_T(double T, int det_id)
{
    return T + calib_coeffs_QDC_T[det_id];
}


void FatimaVmeRaw2Cal::FinishEvent()
{
    fTimeMachineArray->Clear();
}

void FatimaVmeRaw2Cal::FinishTask()
{
    
}
