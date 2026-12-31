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

#include "TLisaConfiguration.h"
#include "TExperimentConfiguration.h"

#include "c4Logger.h"
#include "TCutG.h"
#include "TFile.h"
#include "TMath.h"
#include "FairLogger.h"


#include <cmath>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>

TLisaConfiguration* TLisaConfiguration::instance = nullptr;

std::string TLisaConfiguration::MWD_file = "blank";
std::string TLisaConfiguration::mapping_file = "blank";
std::string TLisaConfiguration::geometry_file;
std::string TLisaConfiguration::z_calibration_file;
std::string TLisaConfiguration::materials_file;
std::string TLisaConfiguration::tracking_file;
std::string TLisaConfiguration::gain_matching_file = "blank";
std::string TLisaConfiguration::gain_matching_file_MWD = "blank";
std::string TLisaConfiguration::gain_matching_file_dEdX;
bool TLisaConfiguration::use_gain_matching_dEdX = false;
bool TLisaConfiguration::reverse_MWD_sign = false;
std::string TLisaConfiguration::calibration_file = "blank";
std::vector<std::string> TLisaConfiguration::gate_ranges_files = {"blank"};
std::vector<std::string> TLisaConfiguration::gate_ranges_MWD_files = {"blank"};

//std::string TLisaConfiguration::gate_ranges_files = "blank";
//std::string TLisaConfiguration::gate_ranges_MWD_file = "blank";

//WR enable setting - X7 data = 0, S2 data = 1
bool TLisaConfiguration::wr_enable = 1;

bool TLisaConfiguration::external_timestamps = false;

bool TLisaConfiguration::HasWhiteRabbit()
{
    if (external_timestamps) return false;
    if (!TExperimentConfiguration::ExperimentFileLoaded()) return true;
    const auto* detector = TExperimentConfiguration::FindDetector("LISA", "febex");
    if (!detector) detector = TExperimentConfiguration::FindDetector("LISA", "tamex");
    return !detector || detector->timestamp == "whiterabbit";
}

bool TLisaConfiguration::HasTraces()
{
    if (!TExperimentConfiguration::ExperimentFileLoaded()) return true;
    const auto* detector = TExperimentConfiguration::FindDetector("LISA", "febex");
    return !detector || detector->traces;
}

// ::: Trace amplitude
int TLisaConfiguration::amplitude_bin = 1000;
int TLisaConfiguration::amplitude_min = 7000;
int TLisaConfiguration::amplitude_max = 16000;

// ::: Energy
int TLisaConfiguration::min_energy = 0;
int TLisaConfiguration::max_energy = 10000000;
int TLisaConfiguration::bin_energy = 900;

int TLisaConfiguration::min_energy_MWD = 0;
int TLisaConfiguration::max_energy_MWD = 10000000;
int TLisaConfiguration::bin_energy_MWD = 900;

int TLisaConfiguration::min_energy_GM = 0;
int TLisaConfiguration::max_energy_GM = 10000;
int TLisaConfiguration::bin_energy_GM = 500;

int TLisaConfiguration::min_energy_MWD_GM = 0;
int TLisaConfiguration::max_energy_MWD_GM = 10000;
int TLisaConfiguration::bin_energy_MWD_GM = 500;

double TLisaConfiguration::min_dedx = 0;
double TLisaConfiguration::max_dedx = 1;
int TLisaConfiguration::bin_dedx = 0;

// ::: WR
long TLisaConfiguration::min_wr_diff = 0;
long TLisaConfiguration::max_wr_diff = 200;
int TLisaConfiguration::bin_wr_diff = 50;
int TLisaConfiguration::min_wr_rate = 0;
int TLisaConfiguration::max_wr_rate = 200;
int TLisaConfiguration::bin_wr_rate = 50;

// ::: Traces time 
double TLisaConfiguration::min_traces = 0;
double TLisaConfiguration::max_traces = 2000.0;
int TLisaConfiguration::bin_traces = 2000;

// ::: Gates
int TLisaConfiguration::fMin_dE_LISA1_gate = 1070, TLisaConfiguration::fMax_dE_LISA1_gate = 1100;

int TLisaConfiguration::frun_num = 0;

// ::: Board number !!only for TraceAnalysis!!
int TLisaConfiguration::board_num = 0;     // number of boards for the file
int TLisaConfiguration::event_ana = 0;     // event to analyze for MWD trace

// ::: EVTno for En vs Evtno when WR is not availabòe
int TLisaConfiguration::start_evtno = 0;
int TLisaConfiguration::stop_evtno = 0;

// ::: Enable trace writing in histos
int TLisaConfiguration::trace_on = 1;

// ::: Set detector to analyze for gates
int TLisaConfiguration::xpos_gate = 0;
int TLisaConfiguration::ypos_gate = 0;

// ::: Set time ranges fro drift
int TLisaConfiguration::drift_min = 0;
int TLisaConfiguration::drift_max = 10;

std::set<std::tuple<int, int, int>> TLisaConfiguration::excluded = {};



TLisaConfiguration::TLisaConfiguration()
    :   num_layers(0)
    ,   num_detectors(0)
    ,   num_febex_boards(0)
{
    ReadMWDParameters();
    ReadMappingFile();
    ReadGeometryFile();
    ReadZCalibrationFile();
    ReadTrackingFile();
    ReadGMFile();
    ReadGMFileMWD();
    ReadGMFiledEdX();
    ReadLISAGateFebexFile();
    ReadLISAGateMWDFile();
    //ReadCalibrationCoefficients();

}


void TLisaConfiguration::ReadGMFiledEdX()
{
    if (!use_gain_matching_dEdX)
    {
        if (!gain_matching_file_dEdX.empty()) c4LOG(warn, "LISA dE/dx gain matching file not used: dE/dx is the gain-matched MWD energy over the thickness. Call TLisaConfiguration::UseGMFiledEdX() to use it. " << gain_matching_file_dEdX);
        return;
    }

    std::ifstream file(gain_matching_file_dEdX);
    if (file.fail()) throw std::runtime_error("Could not open the LISA dE/dx gain matching file: " + gain_matching_file_dEdX);

    std::string line;
    while (std::getline(file, line))
    {
        if (line.empty() || line[0] == '#') continue;

        std::istringstream iss(line);
        int layer, x, y;
        double slope, intercept;
        if (iss >> layer >> x >> y >> slope >> intercept) gain_matching_dEdX_coeffs.insert({{layer, {x, y}}, {slope, intercept}});
    }

    c4LOG(info, "Lisa Gain Matching dE/dx File: " + gain_matching_file_dEdX);
}

void TLisaConfiguration::ReadMWDParameters()
{       
    std::ifstream MWD_parameters_file(MWD_file);
    std::string line;

    if (MWD_parameters_file.fail()) c4LOG(warn, "Could not open LISA MWD parameters file.");

    std::cout << "::: Parameters MDW ::: " << "\n";        
    while (std::getline(MWD_parameters_file, line))
    {
        if (line.empty() || line[0] == '#') continue; 
        
        std::istringstream iss(line);
        std::string parameter;
        double value;

        if (!(iss >> parameter >> value)) 
        {
            c4LOG(warn, "Malformed line in MWD parameters file: " + line);
            continue;
        }

        //iss >> parameter >> value;

        if( parameter == "Smoothing_L[ns]")                         smoothing_L = value;
        else if( parameter == "Trapez_moving_window_length[ns]")    MWD_length = value;
        else if( parameter == "Decaytime_ch0[ns]")                  decay_time[0] = value;
        else if( parameter == "Decaytime_ch1[ns]")                  decay_time[1] = value;
        else if( parameter == "Trapez_amp_calc_window_0[ns]")       MWD_amp_start = value;
        else if( parameter == "Trapez_amp_calc_window_1[ns]")       MWD_amp_stop = value;
        else if( parameter == "Sampling[ns]")                       sampling = value;
        else if( parameter == "Trapez_sample_window_0[ns]")         MWD_trace_start = value;
        else if( parameter == "Trapez_sample_window_1[ns]")         MWD_trace_stop = value;
        else if( parameter == "Trapez_baseline_window_0[ns]")       MWD_baseline_start = value;
        else if( parameter == "Trapez_baseline_window_1[ns]")       MWD_baseline_stop = value;


    
        std::cout << parameter << " : " << value <<  "\n";
    }
    
    MWD_parameters_loaded = 1;
    MWD_parameters_file.close();

    c4LOG(info, "Lisa MWD Parameters: " + MWD_file);
    return;

}

namespace
{
// The rest of a line of the mapping file: "name", or "thickness name serial_number" with the thickness in um.
std::pair<float, std::pair<std::string, std::string>> ReadDetectorInfo(std::istringstream& line)
{
    std::string first, name, serial_number;
    line >> first;
    if (!(line >> name)) return {0, {first, ""}};

    std::size_t read = 0;
    float thickness = 0;
    try { thickness = std::stof(first, &read); }
    catch (const std::exception&) {}
    if (read != first.size()) return {0, {first, ""}}; // a name with a remark after it
    line >> serial_number;
    return {thickness, {name, serial_number}};
}
}

void TLisaConfiguration::ReadMappingFile()
{   
    std::set<int> febex_boards;
    std::set<int> layers;
    std::set<int> x_positions;
    std::set<int> y_positions;
    int detectors = 0;
    
    std::ifstream detector_map_file(mapping_file);
    std::string line;

    if (detector_map_file.fail()) c4LOG(warn, "Could not open Lisa mapping file"); //return;

    while (std::getline(detector_map_file, line))
    {
        if (line.empty() || line[0] == '#') continue;

        std::istringstream iss(line);
        std::string signal;
        int febex_board, febex_channel, layer_id, x_pos, y_pos;
        std::pair<int, int> xy;
        std::pair<int, std::pair<int, int>> layer_xy;
        std::pair<int, int> febex_bc;

        iss >> signal;
    

        if (isdigit(signal[0])) // detector
        {
            febex_board = std::stoi(signal);

            iss >> febex_channel >> layer_id >> x_pos >> y_pos;
            //std::cout << " Mapping : l "<< layer_id << " x " << x_pos << " y " << y_pos << "\n";


            // count only real layers, detectors
            layers.insert(layer_id);
            x_positions.insert(x_pos);
            y_positions.insert(y_pos);
            detectors++;

        }
        else
        {
            iss >> febex_board >> febex_channel >> layer_id >> x_pos >> y_pos;

            if (signal == "TimeMachineU") tm_undelayed = layer_id;
            else if (signal == "TimeMachineD") tm_delayed = layer_id;
            else if (signal == "SC41L_D") sc41l_d = layer_id;
            else if (signal == "SC41R_D") sc41r_d = layer_id;

            // looking for extra signals we check if layer_id is in extra_signals
            // so use unique layer_id for anything extra
            extra_signals.insert(layer_id);
        }
        
        // count all febex boards, useful scaler monitor?
        febex_boards.insert(febex_board);

        febex_bc = std::make_pair(febex_board, febex_channel);

        xy = std::make_pair(x_pos, y_pos);
        layer_xy = std::make_pair(layer_id, xy);
        detector_mapping.insert(std::make_pair(febex_bc, std::make_pair(layer_xy, ReadDetectorInfo(iss))));

    }

    num_layers = layers.size();
    xmax = x_positions.size();
    ymax = y_positions.size();
    num_detectors = detectors;
    num_febex_boards = febex_boards.size();
    std::cout<<"num layers:"<<num_layers<<std::endl;
    
    detector_mapping_loaded = 1;
    detector_map_file.close();

    //c4LOG(info, "Lisa Configuration File: " + mapping_file);
    return;

}

// One line per layer: layer, distance of its centre from the target (mm), angle of its centre to the beam (degrees),
// distance between detectors (mm), and the x and y position numbers at its centre. The layer faces the target.
void TLisaConfiguration::ReadGeometryFile()
{
    if (geometry_file.empty()) return;

    std::ifstream file(geometry_file);
    if (file.fail()) c4LOG(fatal, "Could not open the LISA geometry file: " + geometry_file);

    std::string line;
    while (std::getline(file, line))
    {
        const auto first = line.find_first_not_of(" \t\r");
        if (first == std::string::npos || line[first] == '#') continue;

        std::istringstream iss(line);
        int layer_id;
        LayerGeometry layer;
        if (!(iss >> layer_id >> layer.distance >> layer.angle >> layer.pitch >> layer.x_centre >> layer.y_centre))
            c4LOG(fatal, "Bad line in the LISA geometry file " + geometry_file + ": " + line);
        geometry[layer_id] = layer;
    }
    c4LOG(info, "Lisa Geometry File: " + geometry_file);
}

// One line per detector: layer, x, y, a1, a0
void TLisaConfiguration::ReadZCalibrationFile()
{
    if (z_calibration_file.empty()) return;

    std::ifstream file(z_calibration_file);
    if (file.fail()) c4LOG(fatal, "Could not open the LISA Z calibration file: " + z_calibration_file);

    std::string line;
    while (std::getline(file, line))
    {
        const auto first = line.find_first_not_of(" \t\r");
        if (first == std::string::npos || line[first] == '#') continue;

        std::istringstream iss(line);
        int layer_id, x, y;
        double slope, intercept;
        if (!(iss >> layer_id >> x >> y >> slope >> intercept))
            c4LOG(fatal, "Bad line in the LISA Z calibration file " + z_calibration_file + ": " + line);
        z_calibration_coeffs[{layer_id, {x, y}}] = {slope, intercept};
    }
    c4LOG(info, "Lisa Z Calibration File: " + z_calibration_file);
}

// One line per layer, see TrackingLayer
void TLisaConfiguration::ReadTrackingFile()
{
    if (tracking_file.empty()) return;

    std::ifstream file(tracking_file);
    if (file.fail()) c4LOG(fatal, "Could not open the LISA tracking file: " + tracking_file);

    std::string line;
    while (std::getline(file, line))
    {
        const auto first = line.find_first_not_of(" \t\r");
        if (first == std::string::npos || line[first] == '#') continue;

        std::istringstream iss(line);
        int layer_id;
        TrackingLayer layer;
        if (!(iss >> layer_id >> layer.distance >> layer.x_edge >> layer.y_edge >> layer.x_pitch >> layer.y_pitch)
            || layer.x_pitch <= 0 || layer.y_pitch <= 0)
            c4LOG(fatal, "Bad line in the LISA tracking file " + tracking_file + ": " + line);
        tracking[layer_id] = layer;
    }
    c4LOG(info, "Lisa Tracking File: " + tracking_file);
}

double TLisaConfiguration::LaboratoryAngle(int layer_id, int x, int y) const
{
    const auto found = geometry.find(layer_id);
    if (found == geometry.end()) return -1;

    // x goes up with the angle to the beam, and y is at right angles to both.
    const auto& layer = found->second;
    const double angle = layer.angle * TMath::DegToRad();
    const double u = (x - layer.x_centre) * layer.pitch;
    const double v = (y - layer.y_centre) * layer.pitch;
    const double along = layer.distance * std::cos(angle) - u * std::sin(angle);
    const double across = layer.distance * std::sin(angle) + u * std::cos(angle);
    return std::atan2(std::hypot(across, v), along) * TMath::RadToDeg();
}

void TLisaConfiguration::ReadGMFile()
{       
    std::ifstream gain_matching_coeff_file (gain_matching_file);
    std::string line;

    if (gain_matching_coeff_file.fail()) c4LOG(warn, "Could not open LISA GM - calibration coefficients file.");

    while (std::getline(gain_matching_coeff_file, line))
    {
        if (line.empty() || line[0] == '#') continue;

        std::istringstream iss(line);
        int layer_id, x_pos, y_pos;
        double slope, intercept;
        std::pair<int, int> xy;
        std::pair<int, std::pair<int, int>> layer_xy;
        std::pair<double, double> gm_coeff;

        iss >> layer_id >> x_pos >> y_pos >> slope >> intercept;

        gm_coeff = std::make_pair(slope, intercept);

        xy = std::make_pair(x_pos, y_pos);
        layer_xy = std::make_pair(layer_id, xy);

        gain_matching_coeffs.insert(std::make_pair(layer_xy, gm_coeff));

        //std::cout << " Febex GM -> lxy : "<< layer_id << x_pos << y_pos << " slope " << slope << " intercept " << intercept << "\n";
    }
    
    gain_matching_loaded = 1;
    gain_matching_coeff_file.close();

    c4LOG(info, "Lisa Gain Matching File: " + gain_matching_file);
    return;

}

void TLisaConfiguration::ReadGMFileMWD()
{   
    //std::cout<<"due elefanti"<<std::endl;
    //std::set<int> layers;
    //std::set<int> x_positions;
    //std::set<int> y_positions;
    
    std::ifstream gain_matching_coeff_file_MWD (gain_matching_file_MWD);
    std::string line;

    if (gain_matching_coeff_file_MWD.fail()) c4LOG(warn, "Could not open LISA MWD GM - calibration coefficients file.");

    while (std::getline(gain_matching_coeff_file_MWD, line))
    {
        if (line.empty() || line[0] == '#') continue;

        std::istringstream iss(line);
        int layer_id, x_pos, y_pos;
        double slope_MWD, intercept_MWD;
        std::pair<int, int> xy;
        std::pair<int, std::pair<int, int>> layer_xy;
        std::pair<double, double> gm_MWD_coeff;

        iss >> layer_id >> x_pos >> y_pos >> slope_MWD >> intercept_MWD;

        gm_MWD_coeff = std::make_pair(slope_MWD, intercept_MWD);

        xy = std::make_pair(x_pos, y_pos);
        layer_xy = std::make_pair(layer_id, xy);

        gain_matching_MWD_coeffs.insert(std::make_pair(layer_xy, gm_MWD_coeff));

        //std::cout << " MWD GM -> lxy : "<< layer_id << x_pos << y_pos << " slope " << slope_MWD << " intercept " << intercept_MWD << "\n";
    }
    
    gain_matching_MWD_loaded = 1;
    gain_matching_coeff_file_MWD.close();

    c4LOG(info, "Lisa Gain Matching MWD File: " + gain_matching_file_MWD);
    return;

}

void TLisaConfiguration::ReadLISAGateFebexFile()
{       
    gate_LISA_febex.clear(); 

    for (const auto& gate_file : gate_ranges_files)
    {
        std::ifstream gate_ranges(gate_file);
        std::string line;
        if (gate_ranges.fail()) 
        {
            c4LOG(warn, "Could not open LISA Febex Gates file: " + gate_file);
            continue;
        }
        while (std::getline(gate_ranges, line))
        {
            if (line.empty() || line[0] == '#') continue;

            std::istringstream iss(line);
            int layer_id;
            double gate_min, gate_max;

            iss >> layer_id >> gate_min >> gate_max;

            gate_LISA_febex[layer_id].emplace_back(gate_file, gate_min, gate_max);

            std::cout << "File: " << gate_file
                      << " | Layer ID: " << layer_id 
                      << " | Gate Min: " << gate_min 
                      << " | Gate Max: " << gate_max << "\n";
        }
        gate_ranges.close();
        c4LOG(info, "Loaded LISA Febex Gates from file: " + gate_file);  
    }
    gates_febex_loaded = 1;
    return;
}

void TLisaConfiguration::ReadLISAGateMWDFile()
{       
    gate_LISA_MWD.clear(); 

    for (const auto& gate_file : gate_ranges_MWD_files)
    {
        std::ifstream gate_ranges(gate_file);
        std::string line;
        if (gate_ranges.fail()) 
        {
            c4LOG(warn, "Could not open LISA MWD Gates file: " + gate_file);
            continue;
        }
        while (std::getline(gate_ranges, line))
        {
            if (line.empty() || line[0] == '#') continue;

            std::istringstream iss(line);
            int layer_id;
            double gate_min, gate_max;

            iss >> layer_id >> gate_min >> gate_max;

            gate_LISA_MWD[layer_id].emplace_back(gate_file, gate_min, gate_max);

            std::cout << "File MWD: " << gate_file
                      << " | Layer ID: " << layer_id 
                      << " | Gate MWD Min: " << gate_min 
                      << " | Gate MWD Max: " << gate_max << "\n";
        }
        gate_ranges.close();
        c4LOG(info, "Loaded LISA MWD Gates from file: " + gate_file);  
    }
    gates_MWD_loaded = 1;
    return;
}

void TLisaConfiguration::ReadCalibrationCoefficients()
{
    /*
    std::ifstream cal_map_file (calibration_file);
    if (cal_map_file.fail()) c4LOG(warn, "Could not open Lisa calibration coefficients"); return; 

    */
};
