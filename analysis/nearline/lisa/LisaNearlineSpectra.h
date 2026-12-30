
#ifndef LisaNearlineSpectra_H
#define LisaNearlineSpectra_H

#include "FairTask.h"
#include "TLisaConfiguration.h"
#include "LisaData.h" // do we need raw?
#include "LisaCalData.h"
#include "LisaGate.h"
#include <vector>
#include <memory>
#include <sstream>
#include <string>
#include "TDirectory.h"
#include "TFolder.h"
#include "TPad.h"
#include "TH2I.h"
#include "TGraph.h"
#include "TString.h"
#include "TExperimentConfiguration.h"


//Debugging. Replaced std::string with TString 8nov24



class LisaCalItem;
class TLisaConfiguration;
class TExperimentConfiguration;
class LisaGate;
class EventHeader;
class TCanvas;
class TH1F;
class TH2F;
class TH1I;
class TH2I;
class TFolder;
class TDirectory;
class TH2;
class TH1;
class TH3F;


class LisaNearlineSpectra : public FairTask
{
    public:
        LisaNearlineSpectra();
        LisaNearlineSpectra(std::vector<LisaGate*> lg);
        LisaNearlineSpectra(const TString& name, Int_t verbose = 1);

        virtual ~LisaNearlineSpectra();

        virtual void SetParContainers();

        virtual InitStatus Init();

        virtual void Exec(Option_t* option);
        
        virtual void FinishEvent();

        virtual void FinishTask();

        // range setters

    
    private:
        void MakeDedxHistograms();
        void MakeAngleHistograms();

        bool dedx_on = false; // see TLisaConfiguration::SetdEdXRange

        TLisaConfiguration const* lisa_config;
        TExperimentConfiguration const* exp_config;


        std::vector<LisaGate*> febex_gates;
        std::vector<LisaGate*> mwd_gates;
        std::vector<LisaGate*> mwd_dedx_gates;

        int gate_number = 0;
        int mwd_gate_number = 0;
        int mwd_dedx_gate_number = 0;

        // TClonesArray* fHitLisa;

        std::vector<LisaCalItem> const* lisaCalArray;

        // Variables for Gates
        std::map<int, std::vector<std::tuple<std::string, double, double>>> gates_LISA_febex;
        std::map<int, std::vector<std::tuple<std::string, double, double>>> gates_LISA_MWD;

        // common variables
        int layer_number;
        int det_number;
        int xmax;
        int ymax;
        int num_layers;
        uint64_t wr_time;
        Int_t layer;
        TString city = "";
        EventHeader* header;
        Int_t fNEvents;
        
        // counters
        std::vector<std::vector<std::vector<int>>> detector_counter; 
        std::vector<std::vector<std::vector<int>>> detector_rate; 
        std::vector<int> layer_counter; 
        std::vector<int> layer_rate; 

        int rate_running_count = 0; 

        // Rates
        Long64_t prev_wr = 0;
        Long64_t wr_diff; 
        Long64_t wr_rate; 
        Long64_t saved_wr =  0; 

        // ::: Directories
        TDirectory* dir_lisa;

        //  Stats
        TDirectory* dir_stats;
        TDirectory* dir_rates;
        //  Energy
        TDirectory* dir_energy;
        TDirectory* dir_febex;
        TDirectory* dir_febex_exclude;
        TDirectory* dir_energy_MWD;
        TDirectory* dir_febex_channel;
        TDirectory* dir_MWD_channel;
        TDirectory* dir_dedx;
        TDirectory* dir_dedx_channel;
        TDirectory* dir_dedx_layer_vs_layer;
        TDirectory* dir_angles;
        //  Traces
        TDirectory* dir_traces;
        //  Drift
        TDirectory* dir_drift;
        TDirectory* dir_febex_drift;
        TDirectory* dir_febex_ch_drift;
        TDirectory* dir_MWD_drift;
        TDirectory* dir_MWD_ch_drift;
        //  Gates LISA only
        TDirectory* dir_lisa_gates;
        TDirectory* dir_gated_febex;
        TDirectory** dir_febex_gates;
        TDirectory** dir_febex_gates_channel;
        TDirectory* dir_gated_mwd;
        TDirectory** dir_mwd_gates;
        TDirectory** dir_mwd_gates_channel;
        TDirectory* dir_gated_dedx;
        std::vector<TDirectory*> dir_mwd_dedx_gates;
        std::vector<TDirectory*> dir_mwd_dedx_gates_channel;
     
        // ::: Histograms :::
        // ::: Stats
        TH1I* h1_wr_diff; 
        std::vector<TH1I*> h1_lisa_layer_rate;
        std::vector<std::vector<std::vector<TH1I*>>> h1_lisa_rate; 
        TH1I* h1_hitpattern_total;
        std::vector<TH1I*> h1_hitpattern_layer;
        std::vector<TH2F*> h2_hitpattern_grid;
        std::vector<TH2F*> h2_pileup_grid;
        std::vector<TH2F*> h2_overflow_grid;
        TH1I* h1_multiplicity;
        std::vector<TH1I*> h1_multiplicity_per_layer; ;
        TH1I* h1_layer_multiplicity;
        TH1I* h1_layer_fired;
        std::vector<TH3F*> h3_theta_per_position; // only with a geometry file

        //  ::: Energy
        //      Febex
        std::vector<std::vector<std::vector<TH1F*>>> h1_energy_ch;
        std::vector<TH1*> h1_energy_layer;
        std::vector<TH2F*> h2_energy_vs_ID;
        TH2F* h2_energy_vs_ID_total;
        TH2F* h2_energy_vs_layer;
        std::vector<TH2F*> h2_energy_layer_vs_layer;
        TH2F* h2_energy_first_vs_last;
        //      - Gated
        std::vector<std::vector<TH1*>> h1_energy_layer_gated; 
        std::vector<std::vector<TH1*>> h1_energy_xy_gated;
        //std::vector<TH1F*> h1_energy_layer_gated;
        //std::vector<TH1F*> h1_energy_xy_gated;
        
        //      MWD
        std::vector<std::vector<std::vector<TH1F*>>> h1_energy_MWD_ch;
        std::vector<TH1F*> h1_energy_MWD_layer;
        std::vector<TH2F*> h2_energy_MWD_vs_ID_layer;
        TH2F* h2_energy_MWD_vs_layer;
        std::vector<TH2F*> h2_energy_MWD_layer_vs_layer;
        TH2F* h2_energy_MWD_first_vs_last;
        //      - Gated
        std::vector<std::vector<TH1*>> h1_energy_MWD_layer_gated;
        std::vector<std::vector<TH1*>> h1_energy_MWD_xy_gated;
        //std::vector<TH1F*> h1_energy_MWD_layer_gated;
        //std::vector<TH1F*> h1_energy_MWD_xy_gated;

        //      dE/dx
        std::vector<std::vector<std::vector<TH1F*>>> h1_dedx_ch;
        std::vector<TH1*> h1_dedx_layer;
        std::vector<TH2F*> h2_dedx_vs_ID;
        TH2F* h2_dedx_vs_layer;
        std::vector<TH2F*> h2_dedx_layer_vs_layer;
        TH2F* h2_dedx_first_vs_last;
        std::vector<std::vector<std::vector<TH2F*>>> h2_dedx_layer_vs_layer_ch; // see TLisaConfiguration::SetdEdXLayerVsLayerByPosition
        //      - Gated
        std::vector<std::vector<TH1*>> h1_dedx_MWD_layer_gated;
        std::vector<std::vector<TH1*>> h1_dedx_MWD_xy_gated;

        // ::: Traces
        std::vector<std::vector<std::vector<TH2F*>>> h2_traces_ch;

        // ::: Drifts
        // against the time, or the event number without White Rabbit
        bool drift_by_event = false;
        std::vector<TH2*> h2_energy_layer_vs_time;
        std::vector<TH2*> h2_energy_MWD_layer_vs_time;
        std::vector<std::vector<std::vector<TH2*>>> h2_energy_ch_vs_time;
        std::vector<std::vector<std::vector<TH2*>>> h2_energy_MWD_ch_vs_time;


        std::set<std::tuple<int, int, int>> excluded;

        

    public:
        ClassDef(LisaNearlineSpectra, 1)
};

#endif
