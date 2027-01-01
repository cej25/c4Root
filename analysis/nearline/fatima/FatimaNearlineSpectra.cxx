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
 *                        J.E.L. Larsson, C.E. Jones                          *
 *                                06.05.25                                    *
 ******************************************************************************/

// FairRoot
#include "FairLogger.h"
#include "FairRootManager.h"
#include "FairRunAna.h"
#include "FairRuntimeDb.h"

// c4
#include "FatimaNearlineSpectra.h"
#include "EventHeader.h"
#include "FatimaTwinpeaksCalData.h"

#include "AnalysisTools.h"
#include "c4Logger.h"

#include "TCanvas.h"
#include "TClonesArray.h"
#include "TMath.h"
#include "TFile.h"
#include "TRandom.h"
#include <chrono>
#include <sstream>

FatimaNearlineSpectra::FatimaNearlineSpectra() 
    : FatimaNearlineSpectra("FatimaNearlineSpectra")
    {
            fatima_configuration = TFatimaTwinpeaksConfiguration::GetInstance();

    }

FatimaNearlineSpectra::FatimaNearlineSpectra(const TString& name, Int_t verbose)
    : FairTask(name, verbose)
    , fHitFatimaTwinpeaks(NULL)
    , fNEvents(0)
    , header(nullptr)
{
        fatima_configuration = TFatimaTwinpeaksConfiguration::GetInstance();

}

FatimaNearlineSpectra::~FatimaNearlineSpectra()
{
    c4LOG(info, "");
    // Input array is borrowed from FairRootManager.
}

InitStatus FatimaNearlineSpectra::Init()
{
    const auto canvasName = [this](const char* name) {
        return fSpectraDirectory.IsNull() ? TString(name) : fSpectraDirectory + "_" + name;
    };

    FairRootManager* mgr = FairRootManager::Instance();
    c4LOG_IF(fatal, NULL == mgr, "FairRootManager not found");

    FairRunAna* run = FairRunAna::Instance();

    header = (EventHeader*)mgr->GetObject("EventHeader.");
    c4LOG_IF(error, !header, "Branch EventHeader. not found");

    fHitFatimaTwinpeaks = (TClonesArray*)mgr->GetObject("FatimaTwinpeaksCalData");
    c4LOG_IF(fatal, !fHitFatimaTwinpeaks, "Branch FatimaTwinpeaksCalData not found!");
    
    TDirectory* tmp = gDirectory;
    FairRootManager::Instance()->GetOutFile()->cd();
    dir_fatima = gDirectory->mkdir(fSpectraDirectory.IsNull() ? "FATIMA" : fSpectraDirectory.Data());
    if (!dir_fatima || !dir_fatima->cd()) return kFATAL;

    dir_fatima_slowToT = gDirectory->mkdir("SlowToT"); // do these just exist in bplast already lol
    dir_fatima_fastToT = gDirectory->mkdir("FastToT");
    dir_fatima_hitpattern = gDirectory->mkdir("Hit Pattern");
    dir_fatima_fast_v_slow = gDirectory->mkdir("Fast Vs. Slow");
    dir_fatima_drift = gDirectory->mkdir("Energy Drift");
    dir_fatima_energy_spectra = gDirectory->mkdir("Energy Spectra");
    dir_fatima_time_spectra = gDirectory->mkdir("Time Spectra");
    dir_fatima_sci41 = dir_fatima->mkdir("SCI41");
    dir_fatima_rates = dir_fatima->mkdir("Rate Monitors");

    int min_detector_id = *min_element(detectors.begin(),detectors.end());
    int max_detector_id = *max_element(detectors.begin(), detectors.end());
    number_detectors = detectors.size();

    // Slow ToT:
    // dir_fatima_slowToT->cd();
    h1_fatima_slowToT.resize(number_detectors);
    for (int ihist = 0; ihist < number_detectors; ihist++)
    {
        h1_fatima_slowToT[ihist] = MakeTH1(dir_fatima_slowToT, "F", Form("h1_fatima_slowToT_%d",detectors.at(ihist)), Form("Fatima slow ToT detector %d",detectors.at(ihist)),fslow_tot_nbins,fslow_tot_bin_low,fslow_tot_bin_high, "ToT [ns]", kSpring, kBlue+2);
        // h1_fatima_slowToT[ihist] = new TH1F(Form("h1_fatima_slowToT_%d",detectors.at(ihist)),Form("Fatima slow ToT detector %d",detectors.at(ihist)),fslow_tot_nbins,fslow_tot_bin_low,fslow_tot_bin_high);
        // h1_fatima_slowToT[ihist]->GetXaxis()->SetTitle("ToT (ns)");
    }

    //fast ToT
    // dir_fatima_fastToT->cd();
    h1_fatima_fastToT.resize(number_detectors);
    for (int ihist = 0; ihist < number_detectors; ihist++)
    {
        h1_fatima_fastToT[ihist] = MakeTH1(dir_fatima_fastToT, "F", Form("h1_fatima_fastToT_%d",detectors.at(ihist)),Form("Fatima fast ToT detector %d",detectors.at(ihist)),ffast_tot_nbins,ffast_tot_bin_low,ffast_tot_bin_high, "ToT [ns]", kSpring, kBlue+2);
        // h1_fatima_fastToT[ihist] = new TH1F(Form("h1_fatima_fastToT_%d",detectors.at(ihist)),Form("Fatima fast ToT detector %d",detectors.at(ihist)),ffast_tot_nbins,ffast_tot_bin_low,ffast_tot_bin_high);
        // h1_fatima_fastToT[ihist]->GetXaxis()->SetTitle("ToT (ns)");   
    }
    
    //energy spectrum:
    // dir_fatima_energy_spectra->cd();
    h1_fatima_energy.resize(number_detectors);
    for (int ihist = 0; ihist < number_detectors; ihist++)
    {
        h1_fatima_energy[ihist] = MakeTH1(dir_fatima_energy_spectra, "F", Form("h1_fatima_energy_%d",detectors.at(ihist)),Form("Fatima energy detector %d",detectors.at(ihist)),fenergy_nbins,fenergy_bin_low,fenergy_bin_high, "Energy [keV]", kOrange-3, kBlue+2);
        // h1_fatima_energy[ihist] = new TH1F(Form("h1_fatima_energy_%d",detectors.at(ihist)),Form("Fatima energy detector %d",detectors.at(ihist)),fenergy_nbins,fenergy_bin_low,fenergy_bin_high);
        // h1_fatima_energy[ihist]->GetXaxis()->SetTitle("energy (keV)");
    }
    
    // fast vs slow:
    // dir_fatima_fast_v_slow->cd();
    h2_fatima_fast_v_slow.resize(number_detectors);
    for (int ihist = 0; ihist < number_detectors; ihist++)
    {
        h2_fatima_fast_v_slow[ihist] = MakeTH2(dir_fatima_fast_v_slow, "F", Form("h2_fatima_fast_v_slow_ToT_%d",detectors.at(ihist)),Form("FATIMA fast vs. slow detector %d",detectors.at(ihist)),ffast_tot_nbins,ffast_tot_bin_low,ffast_tot_bin_high,fslow_tot_nbins,fslow_tot_bin_low,fslow_tot_bin_high, "Fast ToT [ns]", "Slow ToT [ns]");
        // h2_fatima_fast_v_slow[ihist] = new TH2F(Form("h2_fatima_fast_v_slow_ToT_%d",detectors.at(ihist)),Form("FATIMA fast vs. slow detector %d",detectors.at(ihist)),ffast_tot_nbins,ffast_tot_bin_low,ffast_tot_bin_high,fslow_tot_nbins,fslow_tot_bin_low,fslow_tot_bin_high);
        // h2_fatima_fast_v_slow[ihist]->GetXaxis()->SetTitle("fast ToT (ns)");
        // h2_fatima_fast_v_slow[ihist]->GetYaxis()->SetTitle("slow ToT (ns)");
    }

    dir_fatima_drift->cd();
    h2_fatima_energy_vs_t.resize(number_detectors);
    for (int ihist = 0; ihist < number_detectors; ihist++)
    {
        h2_fatima_energy_vs_t[ihist] = MakeTH2(dir_fatima_drift, "F", Form("h2_fatima_energy_vs_t_%d",detectors.at(ihist)),Form("FATIMA energy vs. time detector %d",detectors.at(ihist)),fenergy_nbins,fenergy_bin_low,fenergy_bin_high, 5e3, 0, 10750, "Time [mins]", "Energy [keV]");
        // h2_fatima_energy_vs_t[ihist] = new TH2F(Form("h2_fatima_energy_vs_t_%d",detectors.at(ihist)),Form("FATIMA energy vs. time detector %d",detectors.at(ihist)),fenergy_nbins,fenergy_bin_low,fenergy_bin_high,5000,0,10750);
        // h2_fatima_energy_vs_t[ihist]->GetXaxis()->SetTitle("Time (mins)");
        // h2_fatima_energy_vs_t[ihist]->GetYaxis()->SetTitle("Energy (keV)");
        // h2_fatima_energy_vs_t[ihist]->SetOption("COLZ");
    }

    // Spectra relating to SCI41:
    // dir_fatima_sci41->cd();   
    c_fatima_energy_summed_vs_tsci41 = new TCanvas(canvasName("c_fatima_energy_summed_vs_tsci41"),"Calibrated FATIMA spectra summed all energyies vs t(det) - t(sci41)",650,350);
    h2_fatima_energy_summed_vs_tsci41 = MakeTH2(dir_fatima_sci41, "F", "h2_fatima_energy_summed_vs_tsci41","Calibrated FATIMA spectra summed all energyies vs t(det) - t(sci41)",1000,-500,5000,fenergy_nbins,fenergy_bin_low,fenergy_bin_high, "Time difference [ns]", "Energy [keV]");
    // h2_fatima_energy_summed_vs_tsci41 = new TH2F("h2_fatima_energy_summed_vs_tsci41","Calibrated FATIMA spectra summed all energyies vs t(det) - t(sci41)",1000,-500,5000,fenergy_nbins,fenergy_bin_low,fenergy_bin_high);
    // h2_fatima_energy_summed_vs_tsci41->GetXaxis()->SetTitle("time difference (ns)");
    // h2_fatima_energy_summed_vs_tsci41->GetYaxis()->SetTitle("energy (keV)");
    h2_fatima_energy_summed_vs_tsci41->Draw();
    c_fatima_energy_summed_vs_tsci41->cd(0);
    dir_fatima_sci41->Append(c_fatima_energy_summed_vs_tsci41);

    c_fatima_energy_summed_vs_tsci41_cut = new TCanvas(canvasName("c_fatima_energy_summed_vs_tsci41_cut"),"Calibrated FATIMA spectra summed all energyies, prompt flash cut",650,350);
    h1_fatima_energy_summed_vs_tsci41_cut = MakeTH1(dir_fatima_sci41, "F", "h1_fatima_energy_summed_vs_tsci41_cut","Calibrated FATIMA spectra summed all energies, prompt flash cut",fenergy_nbins,fenergy_bin_low,fenergy_bin_high, "Energy [keV]", kMagenta, kBlue+2);
    // h1_fatima_energy_summed_vs_tsci41_cut = new TH1F("h1_fatima_energy_summed_vs_tsci41_cut","Calibrated FATIMA spectra summed all energyies, prompt flash cut",fenergy_nbins,fenergy_bin_low,fenergy_bin_high);
    // h1_fatima_energy_summed_vs_tsci41_cut->GetXaxis()->SetTitle("energy (keV)");
    h1_fatima_energy_summed_vs_tsci41_cut->Draw();
    c_fatima_energy_summed_vs_tsci41_cut->cd(0);
    dir_fatima_sci41->Append(c_fatima_energy_summed_vs_tsci41_cut);

    c_fatima_energy_energy_sci41_cut = new TCanvas(canvasName("c_fatima_energy_energy_sci41_cut"),"Calibrated FATIMA spectra summed all energyies, prompt flash cut",650,350);
    h2_fatima_energy_energy_sci41_cut = MakeTH2(dir_fatima_sci41, "F", "h2_fatima_energy_energy_sci41_cut","Calibrated FATIMA spectra energy vs energy, prompt flash cut",fenergy_nbins,fenergy_bin_low,fenergy_bin_high,fenergy_nbins,fenergy_bin_low,fenergy_bin_high, "Energy [keV]", "Energy [keV]");
    // h2_fatima_energy_energy_sci41_cut = new TH2F("h2_fatima_energy_energy_sci41_cut","Calibrated FATIMA spectra energy vs energy, prompt flash cut",fenergy_nbins,fenergy_bin_low,fenergy_bin_high,fenergy_nbins,fenergy_bin_low,fenergy_bin_high);
    // h2_fatima_energy_energy_sci41_cut->GetXaxis()->SetTitle("energy (keV)");
    // h2_fatima_energy_energy_sci41_cut->GetYaxis()->SetTitle("energy (keV)");
    h2_fatima_energy_energy_sci41_cut->Draw();
    c_fatima_energy_energy_sci41_cut->cd(0);
    dir_fatima_sci41->Append(c_fatima_energy_energy_sci41_cut);
    
    // Time spectra:
    dir_fatima_time_spectra->cd();
    h1_fatima_abs_time.resize(number_detectors);
    for (int ihist = 0; ihist < number_detectors; ihist++)
    {
        h1_fatima_abs_time[ihist] = MakeTH1(dir_fatima_time_spectra, "F", Form("h1_fatima_abs_time_%d",detectors.at(ihist)),Form("Fatima absolute DAQ time detector %d",detectors.at(ihist)), 1e3, 0, 2.7e12, "Timestamp [ns]");
        // h1_fatima_abs_time[ihist] = new TH1F(Form("h1_fatima_abs_time_%d",detectors.at(ihist)),Form("Fatima absolute DAQ time detector %d",detectors.at(ihist)),1000,0,2.7e12); // up to 45 mins in ns :)
        // h1_fatima_abs_time[ihist]->GetXaxis()->SetTitle("Timestamp (ns)");
    }

    //2D energy spectrum
    // dir_fatima_energy_spectra->cd();
    h2_fatima_energy_vs_detid = MakeTH2(dir_fatima_energy_spectra, "F", "h2_fatima_energy_vs_detid","FATIMA energies",fenergy_nbins,fenergy_bin_low,fenergy_bin_high,max_detector_id+1,0-0.5,max_detector_id+0.5, "Energy [keV]", "Detector");
    // h2_fatima_energy_vs_detid = new TH2F("h2_fatima_energy_vs_detid","FATIMA energies",fenergy_nbins,fenergy_bin_low,fenergy_bin_high,max_detector_id+1,0-0.5,max_detector_id+0.5); //such that the y-axis is the detector id and not the index
    // h2_fatima_energy_vs_detid->GetXaxis()->SetTitle("Energy (keV)");
    // h2_fatima_energy_vs_detid->GetYaxis()->SetTitle("Detector nr.");

    //2D uncalibrated energy spectrum
    h2_fatima_energy_uncal_vs_detid = MakeTH2(dir_fatima_energy_spectra, "F", "h2_fatima_energy_uncal_vs_detid","FATIMA uncal energy (arb.)",fslow_tot_nbins,fslow_tot_bin_low,fslow_tot_bin_high,max_detector_id+1,0-0.5,max_detector_id+0.5, "Energy [a.u.]", "Detector");
    // h2_fatima_energy_uncal_vs_detid = new TH2F("h2_fatima_energy_uncal_vs_detid","FATIMA uncal energy (arb.)",fslow_tot_nbins,fslow_tot_bin_low,fslow_tot_bin_high,max_detector_id+1,0-0.5,max_detector_id+0.5);
    // h2_fatima_energy_uncal_vs_detid->GetXaxis()->SetTitle("Energy (arb.)");
    // h2_fatima_energy_uncal_vs_detid->GetYaxis()->SetTitle("Detector nr.");

    // Hit patterns:
    // dir_fatima_hitpattern->cd();
    h1_fatima_hitpattern_slow = MakeTH1(dir_fatima_hitpattern, "I", "h1_fatima_hitpattern_slow","FATIMA slow hit patterns",max_detector_id+1,0-0.5,max_detector_id+0.5, "Detector", kRed-3, kBlack);
    // h1_fatima_hitpattern_slow = new TH1F("h1_fatima_hitpattern_slow","FATIMA slow hit patterns",max_detector_id+1,0-0.5,max_detector_id+0.5);
    // h1_fatima_hitpattern_slow->GetXaxis()->SetTitle("Detector nr.");
    // h1_fatima_hitpattern_slow->GetYaxis()->SetTitle("Hits");
    
    h1_fatima_hitpattern_fast = MakeTH1(dir_fatima_hitpattern, "I", "h1_fatima_hitpattern_fast","FATIMA fast hit patterns",max_detector_id+1,0-0.5,max_detector_id+0.5, "Detector", kRed-3, kBlack);
    // h1_fatima_hitpattern_fast = new TH1F("h1_fatima_hitpattern_fast","FATIMA fast hit patterns",max_detector_id+1,0-0.5,max_detector_id+0.5);
    // h1_fatima_hitpattern_fast->GetXaxis()->SetTitle("Detector nr.");
    // h1_fatima_hitpattern_fast->GetYaxis()->SetTitle("Hits");
    // h1_fatima_hitpattern_fast->Draw();
    
    h1_fatima_multiplicity = MakeTH1(dir_fatima_hitpattern, "I", "h1_fatima_multiplicity","FATIMA event multiplicity",20,0,20, "Event Multiplicity", kRed-3, kBlack);
    // h1_fatima_multiplicity = new TH1F("h1_fatima_multiplicity","FATIMA event multiplicity",20,0,20);
    // h1_fatima_multiplicity->GetXaxis()->SetTitle("Event multiplicity");
    // h1_fatima_multiplicity->GetYaxis()->SetTitle("Counts");
    // h1_fatima_multiplicity->Draw();
    
    //time differences!
    number_reference_detectors = (int) dt_reference_detectors.size();
    dir_fatima_time_differences.resize(number_reference_detectors);

    h1_fatima_time_differences.resize(number_reference_detectors);
    h2_fatima_time_differences_vs_energy.resize(number_reference_detectors);
    for (int ihist = 0; ihist < number_reference_detectors; ihist++)
    {
        std::stringstream name;
        name << "time_differences_rel_" << dt_reference_detectors.at(ihist) << "_energy_gate_" << (int)dt_reference_detectors_energy_gates.at(ihist).first << "_" << (int)dt_reference_detectors_energy_gates.at(ihist).second;
        dir_fatima_time_differences[ihist] = dir_fatima->mkdir(name.str().c_str());
        // dir_fatima_time_differences[ihist]->cd();
    
        //h1_fatima_time_differences[ihist] = new TH1F*[number_detectors];
        h1_fatima_time_differences[ihist].resize(number_detectors);

        for (int detid_idx = 0; detid_idx < number_detectors; detid_idx++)
        {
            h1_fatima_time_differences[ihist][detid_idx] = MakeTH1(dir_fatima_time_differences[ihist], "F", Form("h1_fatima_rel_time_det_%d_to_det_%d_energy_gate_%d_%d",dt_reference_detectors.at(ihist),detectors.at(detid_idx),(int)dt_reference_detectors_energy_gates.at(ihist).first,(int)dt_reference_detectors_energy_gates.at(ihist).second),Form("FATIMA dT t(%d) - t(%d) gated %d and %d",detectors.at(detid_idx),dt_reference_detectors.at(ihist),(int)dt_reference_detectors_energy_gates.at(ihist).first,(int)dt_reference_detectors_energy_gates.at(ihist).second),ftime_coincidence_nbins,ftime_coincidence_low,ftime_coincidence_high, Form("dT t(%d) - t(%d) [ns]",detectors.at(detid_idx),dt_reference_detectors.at(ihist)), kMagenta, kBlue+2);
            // h1_fatima_time_differences[ihist][detid_idx] = new TH1F(Form("h1_fatima_rel_time_det_%d_to_det_%d_energy_gate_%d_%d",dt_reference_detectors.at(ihist),detectors.at(detid_idx),(int)dt_reference_detectors_energy_gates.at(ihist).first,(int)dt_reference_detectors_energy_gates.at(ihist).second),Form("fatima delta time t(%d) - t(%d) gated %d and %d",detectors.at(detid_idx),dt_reference_detectors.at(ihist),(int)dt_reference_detectors_energy_gates.at(ihist).first,(int)dt_reference_detectors_energy_gates.at(ihist).second),ftime_coincidence_nbins,ftime_coincidence_low,ftime_coincidence_high); 
            // h1_fatima_time_differences[ihist][detid_idx]->GetXaxis()->SetTitle(Form("dt t(%d) - t(%d) (ns)",detectors.at(detid_idx),dt_reference_detectors.at(ihist)));
            
        }

        h2_fatima_time_differences_vs_energy[ihist].resize(number_detectors);

        for (int detid_idx = 0; detid_idx < number_detectors; detid_idx++)
        {
            h2_fatima_time_differences_vs_energy[ihist][detid_idx] = MakeTH2(dir_fatima_time_differences[ihist], "F", Form("h1_fatima_rel_time_det_%d_to_det_%d_vs_energy_energy_gate_%d_%d",detectors.at(detid_idx),dt_reference_detectors.at(ihist),(int)dt_reference_detectors_energy_gates.at(ihist).first,(int)dt_reference_detectors_energy_gates.at(ihist).second),Form("FATIMA dT t(%d) - t(%d) vs Energy, energy gate %d, %d",detectors.at(detid_idx),dt_reference_detectors.at(ihist),(int)dt_reference_detectors_energy_gates.at(ihist).first,(int)dt_reference_detectors_energy_gates.at(ihist).second),fenergy_nbins,fenergy_bin_low,fenergy_bin_high,ftime_coincidence_nbins,ftime_coincidence_low,ftime_coincidence_high, Form("Energy (Detector %d) [keV]",detectors.at(detid_idx)), Form("dT t(%d) - t(%d) [ns]",detectors.at(detid_idx),dt_reference_detectors.at(ihist)));
            // h2_fatima_time_differences_vs_energy[ihist][detid_idx] = new TH2F(Form("h1_fatima_rel_time_det_%d_to_det_%d_vs_energy_energy_gate_%d_%d",detectors.at(detid_idx),dt_reference_detectors.at(ihist),(int)dt_reference_detectors_energy_gates.at(ihist).first,(int)dt_reference_detectors_energy_gates.at(ihist).second),Form("fatima delta time t(%d) - t(%d) vs energy, energy gate %d, %d",detectors.at(detid_idx),dt_reference_detectors.at(ihist),(int)dt_reference_detectors_energy_gates.at(ihist).first,(int)dt_reference_detectors_energy_gates.at(ihist).second),fenergy_nbins,fenergy_bin_low,fenergy_bin_high,ftime_coincidence_nbins,ftime_coincidence_low,ftime_coincidence_high); 
            // h2_fatima_time_differences_vs_energy[ihist][detid_idx]->GetYaxis()->SetTitle(Form("dt t(%d) - t(%d) (ns)",detectors.at(detid_idx),dt_reference_detectors.at(ihist)));
            // h2_fatima_time_differences_vs_energy[ihist][detid_idx]->GetXaxis()->SetTitle(Form("energy det %d (keV)",detectors.at(detid_idx)));
        }
    }

    // ::: Rates :::: //
    h1_fatima_rates = new TH1*[number_detectors];
    detector_counters = new int[number_detectors];
    detector_rates = new int[number_detectors];
    for (int i = 0; i < number_detectors; i++) h1_fatima_rates[i] = MakeTH1(dir_fatima_rates, "I", Form("h1_fatima_rates_det_%i", detectors.at(i)), Form("Rate in FATIMA detector %i", detectors.at(i)), 1800, 0, 1800, "Time [2s]", kCyan, kBlack);
    

    dir_fatima->cd();
    gDirectory = tmp;
    
    return kSUCCESS;
    
}


void FatimaNearlineSpectra::Exec(Option_t*)
{
    FillEvent();
}

void FatimaNearlineSpectra::FillEvent()
{   
    auto start = std::chrono::high_resolution_clock::now();
    
    bool sci41_seen = false;


    if (fHitFatimaTwinpeaks && fHitFatimaTwinpeaks->GetEntriesFast() > 0)
    {
        int64_t fatima_wr = 0;
        event_multiplicity = 0;
        Int_t nHits = fHitFatimaTwinpeaks->GetEntriesFast();
        Long64_t fati_time = 0;
        for (Int_t ihit = 0; ihit < nHits; ihit++)
        {   
            FatimaTwinpeaksCalData* hit = (FatimaTwinpeaksCalData*)fHitFatimaTwinpeaks->At(ihit);
            if (!hit) continue;


            double slow_ToT1 = hit->Get_slow_ToT();
            double fast_ToT1 = hit->Get_fast_ToT();
            double energy1 = hit->Get_energy();
            double fast_lead1 = hit->Get_fast_lead_time();
            if (hit->Get_wr_t() > 0) fati_time = (hit->Get_wr_t() - 1.7137224e+18)/ 60E9; // convert ns start to minutes
            
            int detector_id1 = hit->Get_detector_id();
            fatima_wr = hit->Get_wr_t();

            if (detector_id1 == fatima_configuration->SC41L() || detector_id1 == fatima_configuration->SC41R()) sci41_seen = true;

            int detector_index1 = GetDetectorIndex(detector_id1);
            if (detector_index1 >= number_detectors) {continue;} // this implies that the hit corresponds to a detector that is not specified for plotting.

            detector_counters[detector_index1]++; // CEJ: for rates
            event_multiplicity ++; // count only "valid events"
            h1_fatima_slowToT[detector_index1]->Fill(slow_ToT1);
            h1_fatima_energy[detector_index1]->Fill(energy1);
            h1_fatima_fastToT[detector_index1]->Fill(fast_ToT1);
            h2_fatima_fast_v_slow[detector_index1]->Fill(fast_ToT1, slow_ToT1);
            h2_fatima_energy_vs_t[detector_index1]->Fill(fati_time, energy1);
            h1_fatima_abs_time[detector_index1]->Fill(hit->Get_fast_lead_epoch() + fast_lead1);
            
            h2_fatima_energy_vs_detid->Fill(energy1, detector_id1);
            h2_fatima_energy_uncal_vs_detid->Fill(slow_ToT1, detector_id1);
            
            if (fast_ToT1 != 0 ) h1_fatima_hitpattern_fast->Fill(detector_id1);
            if (slow_ToT1 != 0 ) h1_fatima_hitpattern_slow->Fill(detector_id1);
            
            //TWO FOLD COINCIDENCES:
            if (nHits >= 2 && number_reference_detectors > 0){
                for (Int_t ihit2 = 0; ihit2 < nHits; ihit2++){
                    if (ihit2 == ihit) {continue;}

                    FatimaTwinpeaksCalData * hit2 = (FatimaTwinpeaksCalData*)fHitFatimaTwinpeaks->At(ihit2); // I want this to be the reference detector for easier code:
                    
                    int detector_id2 = hit2->Get_detector_id();
                    double slow_ToT2 = hit2->Get_slow_ToT();
                    double fast_ToT2 = hit2->Get_fast_ToT();
                    double energy2 = hit2->Get_energy();
                    double fast_lead2 = (hit2->Get_fast_lead_epoch() - hit->Get_fast_lead_epoch()) + hit2->Get_fast_lead_time(); // from the start of the epoch of hit

                        
                    for (int detector_index2 = 0; detector_index2<number_reference_detectors; detector_index2++){
                    
                    if (detector_id2 == dt_reference_detectors.at(detector_index2)) {

                    if (dt_reference_detectors_energy_gates.at(detector_index2).first != 0 && dt_reference_detectors_energy_gates.at(detector_index2).second != 0){
                        if ((TMath::Abs(energy2 - dt_reference_detectors_energy_gates.at(detector_index2).second) < energygate_width) && (TMath::Abs(energy1 - dt_reference_detectors_energy_gates.at(detector_index2).first) < energygate_width)){
                            h1_fatima_time_differences[detector_index2][detector_index1]->Fill(fast_lead1 - fast_lead2);
                            h2_fatima_time_differences_vs_energy[detector_index2][detector_index1]->Fill(energy1,fast_lead1-fast_lead2);
                        }
                    }else if(dt_reference_detectors_energy_gates.at(detector_index2).second != 0 && dt_reference_detectors_energy_gates.at(detector_index2).first == 0){
                        if ((TMath::Abs(energy2 - dt_reference_detectors_energy_gates.at(detector_index2).second) < energygate_width)){
                            h1_fatima_time_differences[detector_index2][detector_index1]->Fill(fast_lead1 - fast_lead2);
                            h2_fatima_time_differences_vs_energy[detector_index2][detector_index1]->Fill(energy1,fast_lead1-fast_lead2);
                        }
                    }
                    else{ // no gates
                        h1_fatima_time_differences[detector_index2][detector_index1]->Fill(fast_lead1 - fast_lead2);
                        h2_fatima_time_differences_vs_energy[detector_index2][detector_index1]->Fill(energy1,fast_lead1-fast_lead2);
                    }
                    }
                    
                    }
                }
            }
        }

        // Spectra with respect to SCI41:
        if (nHits >= 2 && sci41_seen)
        {
            for (int ihit1 = 0; ihit1 < nHits; ihit1 ++)
            {
                FatimaTwinpeaksCalData* hit_sci41 = (FatimaTwinpeaksCalData*)fHitFatimaTwinpeaks->At(ihit1);
                if (!hit_sci41) continue;
                int detector_id_sci41 = hit_sci41->Get_detector_id();
                double energy_sci41 = hit_sci41->Get_energy();
                double time_sci41 = hit_sci41->Get_fast_lead_time();
                int64_t epoch_sci41 = hit_sci41->Get_fast_lead_epoch();

                // after this test we have the sci41 hit.
                if (detector_id_sci41 != fatima_configuration->SC41L() && detector_id_sci41 != fatima_configuration->SC41R()) continue;

                for (int ihit2 = 0; ihit2 < nHits; ihit2 ++)
                {
                    FatimaTwinpeaksCalData* hit2 = (FatimaTwinpeaksCalData*)fHitFatimaTwinpeaks->At(ihit2);
                    if (!hit2) continue;
                    int detector_id1 = hit2->Get_detector_id();
                    double energy1 = hit2->Get_energy();
                    double time1 = (hit2->Get_fast_lead_epoch() - epoch_sci41) + hit2->Get_fast_lead_time(); // from the start of the SCI41 epoch

                    if (fatima_configuration->IsDetectorAuxilliary(detector_id1)) continue;

                    double timediff = time1 - time_sci41 - fatima_configuration->GetTimeshiftCoefficient(1,detector_id1);
                    
                    h2_fatima_energy_summed_vs_tsci41->Fill(timediff ,energy1);

                    const bool outsideFlash1 = !fatima_configuration->IsInsidePromptFlashCut(timediff, energy1);
                    if (outsideFlash1) h1_fatima_energy_summed_vs_tsci41_cut->Fill(energy1);

                    for (int ihit3 = ihit2+1; ihit3 < nHits; ihit3 ++)
                    {
                        FatimaTwinpeaksCalData* hit3 = (FatimaTwinpeaksCalData*)fHitFatimaTwinpeaks->At(ihit3);
                        if (!hit3) continue;
                        int detector_id2 = hit3->Get_detector_id();
                        double energy2 = hit3->Get_energy();
                        double time2 = (hit3->Get_fast_lead_epoch() - epoch_sci41) + hit3->Get_fast_lead_time();

                        if (fatima_configuration->IsDetectorAuxilliary(detector_id2)) continue;
                        double timediff2 = time2 - time_sci41 - fatima_configuration->GetTimeshiftCoefficient(1,detector_id2);

                        if ((fatima_configuration->IsInsidePromptFlashCut(timediff2,energy2)==true)) continue;
                        
                        if (outsideFlash1 && TMath::Abs(timediff - timediff2) < 500) h2_fatima_energy_energy_sci41_cut->Fill(energy1,energy2);

                    }
                }
                break;
            }
        }

        h1_fatima_multiplicity->Fill(event_multiplicity);

        int64_t wr_dt = (fatima_wr - saved_fatima_wr) / 1e9; // conv to s
        if (wr_dt > 2) 
        {
            if (saved_fatima_wr != 0)
            {
                for (int i = 0; i < number_detectors; i++)
                {
                    detector_rates[i] = detector_counters[i] / wr_dt;
                    h1_fatima_rates[i]->SetBinContent(rate_running_count, detector_rates[i]);
                }
            }
            
            saved_fatima_wr = fatima_wr;
            rate_running_count++;
            for (int i = 0; i < number_detectors; i++) 
            {
                if (rate_running_count == 1800) h1_fatima_rates[i]->Reset();
                detector_counters[i] = 0;
            }
            if (rate_running_count == 1800) rate_running_count = 0;
        }
    }
    
    fNEvents += 1;
    
    auto end = std::chrono::high_resolution_clock::now();
    auto duration = std::chrono::duration_cast<std::chrono::microseconds>(end - start);
    total_time_microsecs += duration.count();
    
}



void FatimaNearlineSpectra::FinishEvent()
{
    // The calibration task clears its output at the event boundary.
}

void FatimaNearlineSpectra::FinishTask()
{
    if (fNEvents == 0 && fSpectraDirectory.IsNull()){
        c4LOG(warning, "No events processed, histograms will not be saved!");
        return;
    }
   
    TDirectory* tmp = gDirectory;
    FairRootManager::Instance()->GetOutFile()->cd();
    dir_fatima->Write();
    gDirectory = tmp;

    c4LOG(info, "Average execution time: " << (double)total_time_microsecs/fNEvents << " microseconds.");
    
}

ClassImp(FatimaNearlineSpectra)
