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

#ifndef TLisaConfiguration_H
#define TLisaConfiguration_H

#include <iostream>
#include <map>
#include <string>
#include <vector>
#include <set>
#include "TCutG.h"


//structs

class TLisaConfiguration
{
    public:
        static TLisaConfiguration const* GetInstance();
        static void Create();

        static void SetMWDParametersFile(std::string fp) { MWD_file = fp; }
        static void SetMappingFile(std::string fp) { mapping_file = fp; }
        // Where each layer is, for the laboratory angle. Leave it out if there is none.
        static void SetGeometryFile(std::string fp) { geometry_file = fp; }
        static bool HasGeometry() { return !geometry_file.empty(); }
        // For LisaCal2Hit: the Z calibration of dE/dx, the materials between SC21 and LISA (see Atima.h),
        // and where the FRS tracking crosses each layer. Leave out what is not needed.
        static void SetZCalibrationFile(std::string fp) { z_calibration_file = fp; }
        static void SetMaterialsFile(std::string fp) { materials_file = fp; }
        static void SetTrackingFile(std::string fp) { tracking_file = fp; }
        static const std::string& MaterialsFile() { return materials_file; }
        static void SetGMFile(std::string fp) { gain_matching_file = fp; }
        static void SetGMFileMWD(std::string fp) { gain_matching_file_MWD = fp; }
        static void SetDetectorCoefficientFile(std::string fp) { calibration_file = fp; }
        static void SetLISAGateFebex(const std::string& file) { gate_ranges_files.emplace_back(file); }
        static void SetLISAGateMWD(const std::string& file) { gate_ranges_MWD_files.emplace_back(file); }
        //static void SetLISAGateFebex(std::string fp) { gate_ranges_file = fp; }
        //static void SetLISAGateMWD(std::string fp) { gate_ranges_MWD_file = fp; }
        static void SetExcludedChannels(std::set<std::tuple<int, int, int>> ex) { excluded = ex; }

        // Whether LISA has White Rabbit timestamps, which matching with the FRS needs. Data taken outside GSI
        // does not: LisaReader says so, or the LISA entry of the experiment file (timestamp: external or none).
        static bool HasWhiteRabbit();
        static void SetExternalTimestamps(bool external) { external_timestamps = external; }

        // Whether LISA sends traces, which the MWD energy needs. Yes, unless the LISA entry of the experiment file
        // says traces: false. Then hits keep their FEBEX energy, and their MWD energy is 0.
        static bool HasTraces();

        //::: MWD Parameters
        bool MWDParametersLoaded() const;

        //:::: Mapping: (board, channel) -> (layer, (x, y)), (thickness, (name, serial number))
        // The thickness is 0 and the serial number is empty if the mapping file does not have them.
        //std::map<std::pair<int, int>, std::pair<int, std::pair<int, int>>> Mapping() const;
        std::map<std::pair<int,int>, std::pair<std::pair<int,std::pair<int,int>>, std::pair<float,std::pair<std::string,std::string>>>> Mapping() const;
        bool MappingLoaded() const;

        //:::: Geometry: angle in degrees between the beam and the line from the target to the centre of a detector.
        // -1 if the geometry file does not have the layer.
        struct LayerGeometry { double distance = 0, angle = 0, pitch = 0, x_centre = 0, y_centre = 0; };
        double LaboratoryAngle(int layer, int x, int y) const;

        //:::: Z calibration: (layer, (x, y)) -> (a1, a0), where the primary beam has dE/dx = a1/beta^2 + a0
        const std::map<std::pair<int,std::pair<int,int>>, std::pair<double,double>>& ZCalibrationCoefficients() const { return z_calibration_coeffs; }
        bool ZCalibrationLoaded() const { return !z_calibration_coeffs.empty(); }

        //:::: Tracking: distance of a layer from the S2 focus, and the edge of detector 0 and the pitch in x and y (mm)
        struct TrackingLayer { double distance = 0, x_edge = 0, y_edge = 0, x_pitch = 0, y_pitch = 0; };
        const std::map<int, TrackingLayer>& Tracking() const { return tracking; }

        //:::: Gain Matching
        std::map<std::pair<int,std::pair<int,int>>, std::pair<double,double>> GainMatchingCoefficients() const;
        bool GainMatchingLoaded() const;

        //:::: Gain Matching for MWD 
        std::map<std::pair<int,std::pair<int,int>>, std::pair<double,double>> GainMatchingMWDCoefficients() const;
        bool GainMatchingMWDLoaded() const;

        // ::: Gates for LISA  - Febex
        const std::map<int, std::vector<std::tuple<std::string, double, double>>>& GatesLISAFebex() const;
        //std::map<int, std::pair<double,double>> GatesLISAFebex() const;
        bool GatesLISAFebexLoaded() const;  
        // ::: Gates for LISA  - MWD
        const std::map<int, std::vector<std::tuple<std::string, double, double>>>& GatesLISAMWD() const;
        //std::map<int, std::pair<double,double>> GatesLISAMWD() const;
        bool GatesLISAMWDLoaded() const;  

        void SetTraceLength(int length) { trace_length = length; }
        int GetTraceLength() { return trace_length; }

        std::set<std::tuple<int,int,int>>  GetExcludedChannels() const { return excluded; }

        //std::map<std::pair<int,int>,std::pair<double,double>> CalibrationCoefficients() const;
        //:::: Calibration
        //std::map<std::pair<int,std::pair<int,int>>, std::pair<int,int>> CalibrationCoefficients() const;
        //bool CalibrationLoaded() const;

        int NLayers() const;
        int XMax() const;
        int YMax() const;
        int NDetectors() const;
        int NFebexBoards() const;
        int TM_Undelayed() const;
        int TM_Delayed() const;
        int SC41L() const;
        int SC41R() const;
        std::set<int> ExtraSignals() const;


        //:::::Ranges in Histos
        static void SetAmplitudeBin(int bin_amp) { amplitude_bin = bin_amp; }
        static void SetAmplitudeMax(int max_amp) { amplitude_max = max_amp; }
        static void SetAmplitudeMin(int min_amp) { amplitude_min = min_amp; }

        static void SetEnergyRange(int min, int max) { min_energy = min; max_energy = max; }
        static void SetEnergyBin(int bin_e) { bin_energy = bin_e; }
        
        static void SetEnergyRangeMWD(int min_MWD, int max_MWD) { min_energy_MWD = min_MWD; max_energy_MWD = max_MWD; }
        static void SetEnergyBinMWD(int bin_e_mwd) { bin_energy_MWD = bin_e_mwd; }

        static void SetEnergyRangeGM(int min_GM, int max_GM) { min_energy_GM = min_GM; max_energy_GM = max_GM; }
        static void SetEnergyBinGM(int bin_e_GM) { bin_energy_GM = bin_e_GM; }

        static void SetEnergyRangeMWDGM(int min_MWD_GM, int max_MWD_GM) { min_energy_MWD_GM = min_MWD_GM; max_energy_MWD_GM = max_MWD_GM; }
        static void SetEnergyBinMWDGM(int bin_e_MWD_GM) { bin_energy_MWD_GM = bin_e_MWD_GM; }

        // dE/dx histograms in LisaNearlineSpectra, in MeV per um. Off until one of these is called.
        static void SetdEdXRange(double min, double max) { min_dedx = min; max_dedx = max; if (bin_dedx == 0) bin_dedx = 500; }
        static void SetdEdXBin(int bins) { bin_dedx = bins; }
        // Also dE/dx of each layer against the next for every (x, y). Many large histograms: 64 MB for five 4x4 layers with 500 bins.
        static void SetdEdXLayerVsLayerByPosition(bool on = true) { dedx_by_position = on; }

        static void SetWrDiffRange(long min_wr, long max_wr) { min_wr_diff = min_wr; max_wr_diff = max_wr; }
        static void SetWrDiffBin(int bin_wr) { bin_wr_diff = bin_wr; }

        static void SetWrRateRange(int min_wr_r, int max_wr_r) { min_wr_rate = min_wr_r; max_wr_rate = max_wr_r; }
        static void SetWrRateBin(int bin_wr_r) { bin_wr_rate = bin_wr_r; }

        static void SetTracesRange(double min_tr, double max_tr) { min_traces = min_tr; max_traces = max_tr; }
        static void SetTracesBin(int bin_tr) { bin_traces = bin_tr; }
        
        static void SetWREnable(bool wr_en) { wr_enable = wr_en; }

        // Names used in the setup files of lisa-versoek-dev, for data without White Rabbit
        static void SetBrDiffRange(long min_br, long max_br) { SetWrDiffRange(min_br, max_br); }
        static void SetBrDiffBin(int bins) { SetWrDiffBin(bins); }
        static void SetBrRateRange(int min_br, int max_br) { SetWrRateRange(min_br, max_br); }
        static void SetBrRateBin(int bins) { SetWrRateBin(bins); }
        static void SetBREnable(bool enable) { SetWREnable(enable); }
        // Gain matching of dE/dx: normally the gain-matched MWD energy over the thickness. After UseGMFiledEdX() it is
        // the MWD energy over the thickness, gain matched with the file of SetGMFiledEdX().
        static void SetGMFiledEdX(std::string file) { gain_matching_file_dEdX = file; }
        static void UseGMFiledEdX(bool use = true) { use_gain_matching_dEdX = use; }
        static bool UsesGMFiledEdX() { return use_gain_matching_dEdX; }
        const std::map<std::pair<int,std::pair<int,int>>, std::pair<double,double>>& GainMatchingdEdXCoefficients() const { return gain_matching_dEdX_coeffs; }

        // Sign of the MWD energy: normally always positive. After ReverseMWDSign() it is always reversed instead,
        // so signals of the wrong polarity get a negative energy and stay out of the low-energy spectra.
        static void ReverseMWDSign(bool reverse = true) { reverse_MWD_sign = reverse; }
        static bool ReversesMWDSign() { return reverse_MWD_sign; }

        static void SetLISAGate(int min_de, int max_de) { fMin_dE_LISA1_gate = min_de; fMax_dE_LISA1_gate = max_de; }

        static void SetRunNumber(int run_num) { frun_num = run_num; }

        static void SetBoardNumber(int b_num) { board_num = b_num; }

        static void SetEventToAnalyze(int evt_num) { event_ana = evt_num; }

        static void SetEventNO(int start_evt, int stop_evt) {start_evtno = start_evt; stop_evtno = stop_evt;}

        static void SetTrace(int tr_on) { trace_on = tr_on; }

        static void SetXYDetectorGate(int x_gate, int y_gate) { xpos_gate = x_gate; ypos_gate = y_gate; }
    
        // In minutes, or in event numbers for data without White Rabbit
        static void SetDriftRange(int d_min, int d_max) { drift_min = d_min; drift_max = d_max; }



        //int AmplitudeMax = 10500;
        //int AmplitudeMin = 7500;
        static int amplitude_bin; // = 10500;
        static int amplitude_max; // = 10500;
        static int amplitude_min; // = 7500;
        static int min_energy;
        static int max_energy;
        static int bin_energy;
        static int min_energy_MWD;
        static int max_energy_MWD;
        static int bin_energy_MWD;
        static int min_energy_GM;
        static int max_energy_GM;
        static int bin_energy_GM;
        static int min_energy_MWD_GM;
        static int max_energy_MWD_GM;
        static int bin_energy_MWD_GM;

        static double min_dedx;
        static double max_dedx;
        static int bin_dedx; // 0: no dE/dx histograms
        inline static bool dedx_by_position = false;
        static long min_wr_diff;
        static long max_wr_diff;
        static int bin_wr_diff;
        static int min_wr_rate;
        static int max_wr_rate;
        static int bin_wr_rate;
        static double min_traces;
        static double max_traces;
        static int bin_traces;
        static int fMin_dE_LISA1_gate;
        static int fMax_dE_LISA1_gate;
        static int frun_num;
        static int board_num;
        static int event_ana;
        static int start_evtno;
        static int stop_evtno;
        static int trace_on;
        static int xpos_gate;
        static int ypos_gate;
        static int drift_min;
        static int drift_max;

        static bool wr_enable;

        // ::: MDW parameters getters
        float Get_Smoothing_L() const { return smoothing_L; }
        float Get_MWD_Length() const { return MWD_length; }
        //float Get_Decay_Time() const { return decay_time; }
        const float (&Get_Decay_Time() const) [2] { return decay_time; }
        float Get_MWD_Amp_Start() const { return MWD_amp_start; }
        float Get_MWD_Amp_Stop() const { return MWD_amp_stop; }
        float Get_Sampling() const { return sampling; }
        float Get_MWD_Trace_Start() const { return MWD_trace_start; }
        float Get_MWD_Trace_Stop() const { return MWD_trace_stop; }
        float Get_MWD_Baseline_Start() const { return MWD_baseline_start; }
        float Get_MWD_Baseline_Stop() const { return MWD_baseline_stop; }

        //:::::::

    private:


        static std::string MWD_file;
        static std::string mapping_file;
        static std::string geometry_file;
        static std::string z_calibration_file;
        static std::string materials_file;
        static std::string tracking_file;
        static std::string gain_matching_file;
        static std::string gain_matching_file_MWD;
        static std::string gain_matching_file_dEdX;
        static bool use_gain_matching_dEdX;
        static bool reverse_MWD_sign;
        static std::string calibration_file;
        //static std::string gate_ranges_file;
        static std::vector<std::string> gate_ranges_files;  // For handling different gate files
        static std::vector<std::string> gate_ranges_MWD_files;

        static bool external_timestamps;

        TLisaConfiguration();

        void ReadMWDParameters();
        void ReadMappingFile();
        void ReadGeometryFile();
        void ReadZCalibrationFile();
        void ReadTrackingFile();
        void ReadGMFile();
        void ReadGMFileMWD();
        void ReadGMFiledEdX();
        void ReadCalibrationCoefficients();
        void ReadLISAGateFebexFile();
        void ReadLISAGateMWDFile();

        static TLisaConfiguration* instance;

        //std::map<std::pair<int, int>, std::pair<int, std::pair<int, int>>> detector_mapping;
        std::map<int, LayerGeometry> geometry; // layer ->
        std::map<int, TrackingLayer> tracking; // layer ->
        std::map<std::pair<int,std::pair<int,int>>, std::pair<double,double>> z_calibration_coeffs;
        std::map<std::pair<int,int>, std::pair<std::pair<int,std::pair<int,int>>, std::pair<float,std::pair<std::string,std::string>>>> detector_mapping;
        std::map<std::pair<int,std::pair<int,int>>, std::pair<double,double>> gain_matching_coeffs;
        std::map<std::pair<int,std::pair<int,int>>, std::pair<double,double>> gain_matching_MWD_coeffs;
        std::map<std::pair<int,std::pair<int,int>>, std::pair<double,double>> gain_matching_dEdX_coeffs;
        //std::map<std::pair<int,std::pair<int,int>>, std::pair<int,int>> calibration_coeffs;
        std::set<int> extra_signals;
        std::map<int, std::vector<std::tuple<std::string, double, double>>> gate_LISA_febex;
        //std::map<int, std::vector<std::pair<double, double>>> gate_LISA_febex;
        std::map<int, std::vector<std::tuple<std::string, double, double>>> gate_LISA_MWD;

        int num_layers;   
        int xmax;
        int ymax;     
        int num_detectors;
        int num_febex_boards;
        

        int tm_undelayed;
        int tm_delayed;
        int sc41l_d;
        int sc41r_d;


        bool MWD_parameters_loaded = 0;
        bool detector_mapping_loaded = 0;
        bool gain_matching_loaded = 0;
        bool gain_matching_MWD_loaded = 0;
        bool detector_calibrations_loaded = 0;
        bool timeshift_calibration_coeffs_loaded = 0;
        bool gates_febex_loaded = 0;
        bool gates_MWD_loaded = 0;

        int trace_length = 4000; // default 4k


        //::: Parameter for MWD
        //::: Used for trapezoid calculation (getMWDTrace from anatraces)
        float smoothing_L = 0.1;
        float MWD_length = 0.1;
        float decay_time[2] = {0.1};
        float MWD_amp_start = 0.1;
        float MWD_amp_stop = 0.1;
        float sampling = 0.1;
        float MWD_trace_start = 0.1;
        float MWD_trace_stop = 0.1;
        float MWD_baseline_start = 0.1;
        float MWD_baseline_stop = 0.1;

        static std::set<std::tuple<int, int, int>> excluded;


        //:: test for decay time

        //::: Used for energy calculation (calcEnergy from anatraces)

};


inline TLisaConfiguration const* TLisaConfiguration::GetInstance()
{
    if (!instance)
    {
        TLisaConfiguration::Create();
    }
    return instance;
}

inline void TLisaConfiguration::Create()
{
    delete instance;
    instance = new TLisaConfiguration();
}


//::: Mapping
//inline std::map<std::pair<int, int>, std::pair<int, std::pair<int, int>>> TLisaConfiguration::Mapping() const
inline std::map<std::pair<int,int>, std::pair<std::pair<int,std::pair<int,int>>, std::pair<float,std::pair<std::string,std::string>>>> TLisaConfiguration::Mapping() const
{
    return detector_mapping;
}

//::: Gain Matching
inline std::map<std::pair<int,std::pair<int,int>>, std::pair<double,double>> TLisaConfiguration::GainMatchingCoefficients() const
{
    return gain_matching_coeffs;
}

//::: Gain Matching for MWD
inline std::map<std::pair<int,std::pair<int,int>>, std::pair<double,double>> TLisaConfiguration::GainMatchingMWDCoefficients() const
{
    return gain_matching_MWD_coeffs;
}

//::: Gates for Lisa - Febex
inline const std::map<int, std::vector<std::tuple<std::string, double, double>>>& TLisaConfiguration::GatesLISAFebex() const
{
    return gate_LISA_febex;
}
//::: Gates fir Lisa - MWD
inline const std::map<int, std::vector<std::tuple<std::string, double, double>>>& TLisaConfiguration::GatesLISAMWD() const
{
    return gate_LISA_MWD;
}
// inline std::map<int, std::pair<double,double>> TLisaConfiguration::GatesLISAFebex() const
// {
//     return gate_LISA_febex;
// }
//::: Gates for Lisa - MWD
// inline std::map<int, std::pair<double,double>> TLisaConfiguration::GatesLISAMWD() const
// {
//     return gate_LISA_MWD;
// }

//::: Calibration
/*
inline std::map<std::pair<int,std::pair<int,int>>, std::pair<double,double>> TLisaConfiguration::CalibrationCoefficients() const
{
    return calibration_coeffs;
}
*/

inline int TLisaConfiguration::NLayers() const
{
    return num_layers;
}

inline int TLisaConfiguration::XMax() const
{
    return xmax;
}

inline int TLisaConfiguration::YMax() const
{
    return ymax;
}

inline int TLisaConfiguration::NDetectors() const
{
    return num_detectors;
}

inline int TLisaConfiguration::NFebexBoards() const
{
    return num_febex_boards;
}

inline bool TLisaConfiguration::MWDParametersLoaded() const
{
    return MWD_parameters_loaded;
}


inline bool TLisaConfiguration::MappingLoaded() const
{
    return detector_mapping_loaded;
}


inline bool TLisaConfiguration::GainMatchingLoaded() const
{
    return gain_matching_loaded;
}

inline bool TLisaConfiguration::GainMatchingMWDLoaded() const
{
    return gain_matching_MWD_loaded;
}

inline bool TLisaConfiguration::GatesLISAFebexLoaded() const
{
    return gates_febex_loaded;
}
inline bool TLisaConfiguration::GatesLISAMWDLoaded() const
{
    return gates_MWD_loaded;
}

/*
inline bool TLisaConfiguration::CalibrationCoefficientsLoaded() const
{
    return detector_calibrations_loaded;
}
*/

inline int TLisaConfiguration::TM_Undelayed() const
{
    return tm_undelayed;
}

inline int TLisaConfiguration::TM_Delayed() const
{
    return tm_delayed;
}

inline int TLisaConfiguration::SC41L() const
{
    return sc41l_d;
}

inline int TLisaConfiguration::SC41R() const
{
    return sc41r_d;
}

#endif
