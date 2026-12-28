#ifndef DegasLabTest_H
#define DegasLabTest_H

#include "FairTask.h"

#include "TDirectory.h"
#include "TFolder.h"
#include "TH1.h"
#include "TH1F.h"
#include "TH2F.h"
#include "TText.h"
#include <vector>
#include <chrono>
#include <string>

class TClonesArray;
class EventHeader;
class TCanvas;
class TH1F;
class TH2F;
class TFile;
class TFolder;
class TDirectory;
class TH1;

class DegasRawData;

class DegasLabTest : public FairTask
{
    public:
        DegasLabTest();
        DegasLabTest(const TString& name, Int_t verbose = 1);


        void CreateHistograms();

        virtual ~DegasLabTest();

        virtual void SetParContainers();

        virtual InitStatus Init();

        virtual void Exec(Option_t* option);

        virtual void FinishEvent();

        virtual void FinishTask();

        int GetVectorIndex(int, int);

        void AddNewMeasurement(int, int, int, int, int, int, int);

        TF1 * MakeFitFunc(TString, int);
        double GetFWxM(TF1 *, double, double, double);
        double GetFWxMHistogram(TH1 * histo, TF1 * fitgaus, double ylim, double xrangemin, double xrangemax);
        void FitPeak(int);

        virtual void ResetAllHisto();
        virtual void ResetOneHisto(int vector_index);

        void SetFitLimits1173(int vector_index, int xlow, int xhigh);
        void SetFitLimits1332(int vector_index, int xlow, int xhigh);


        void StartMeasurement(int vector_index);
        void PauseMeasurement(int vector_index);
        void StopMeasurementCompleted(int vector_index);
        void WriteTestResults(int vector_index);
        void SetLog(int vector_index);
        // Results are written to <path>/HEX<crystal id>/, which must already exist.
        void SetDatabasePath(const std::string& path) {base_path_str = path;}
        void SetTraceLengthPlot(int v){trace_length_plot = v;}

        void SetBinning(int uncal_nbins, int uncal_bin_low, int uncal_bin_high) {funcal_nbins = uncal_nbins; funcal_bin_low = uncal_bin_low; funcal_bin_high = uncal_bin_high;}

    private:
        const DegasRawData* fHitGeUncal; //! Borrowed raw event

        std::string base_path_str; // defaults to ~/Documents/DEGAStest/database

        // ranges
        int number_of_boards = 4;
        int number_of_channels_per_board = 16;
        int number_of_channels = number_of_boards * number_of_channels_per_board;
        int number_of_detectors = number_of_channels;

        //per detector:
        std::vector<int> active_channels_indexes;
        std::vector<int> eb_crystal_id;
        std::vector<int> voltages;
        std::vector<int> degas_detector_id;
        std::vector<char> degas_detector_channel; //a,b,c
        std::vector<int> board_ids;
        std::vector<int> ch_ids;

        std::vector<int> fit_low_limit_1173;
        std::vector<int> fit_high_limit_1173;
        std::vector<int> fit_low_limit_1332;
        std::vector<int> fit_high_limit_1332;

        std::vector<TF1*> fitfunc_1173;
        std::vector<TF1*> fitfunc_1332;

        std::vector<double> gain_coeff;
        std::vector<double> offset_coeff;

        std::vector<std::chrono::time_point<std::chrono::steady_clock>> timers;
        std::vector<bool> test_running;
        std::vector<bool> test_paused;
        std::vector<bool> test_finished;


        std::chrono::time_point<std::chrono::steady_clock> last_trace_plotted;



        int fenergy_nbins = 3000;
        int fenergy_bin_low = 0;
        int fenergy_bin_high = 1500;

        int funcal_nbins = 2e4;
        int funcal_bin_low = 0;
        int funcal_bin_high = 2e6;

        int trace_length_plot = 2000; //unit 10 ns

        EventHeader* header;
        Int_t fNEvents;


        // Canvas
        TCanvas ** c_degas_time;
        TH1F ** h1_degas_time;

        TCanvas ** c_degas_uncal;
        TCanvas * c_degas_raw_all;
        TCanvas * c_degas_trace;
        TCanvas ** c_degas_uncal_1173;
        TCanvas ** c_degas_uncal_1332;

        TText ** tp_measurement;

        TH1F ** h1_degas_uncal;
        TH1F ** h1_degas_trace;
        TH1F ** h1_degas_raw;
        TH1F ** h1_degas_uncal_1173;
        TH1F ** h1_degas_uncal_1332;

        TCanvas ** c_degas_rates;
        TH1F ** h1_degas_rates;


        TString fit_function = "gaus"; // "gaus with tail, crystal ball etc"

        float measurements_duration = 600; //s


        // Folder and files
        TFolder* histograms;
        TDirectory* dir_degas;


        TCanvas ** c_degas_energy;
        TH1F ** h1_degas_energy;




    public:
        ClassDef(DegasLabTest, 1)
};

#endif
