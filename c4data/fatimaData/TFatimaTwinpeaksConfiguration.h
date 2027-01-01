#ifndef TFatimaTwinpeaksConfiguration_H
#define TFatimaTwinpeaksConfiguration_H

#include <iostream>
#include <map>
#include <string>
#include <vector>
#include <set>
#include "TCutG.h"
#include "GainShift.h"


//structs

class TFatimaTwinpeaksConfiguration
{
    public:
        static TFatimaTwinpeaksConfiguration const* GetInstance();
        static void Create();
        static void SetDetectorConfigurationFile(std::string fp) { configuration_file = fp; }
        static void SetDetectorCoefficientFile(std::string fp) { calibration_file = fp; }
        static void SetDetectorTimeshiftsFile(std::string fp) { timeshift_calibration_file = fp; }
        static void SetPromptFlashCutFile(std::string fp) {promptflash_cut_file = fp; }
        static void SetGainShiftFile(std::string fp) {gain_shifts_file = fp; }


        const std::map<std::pair<int,int>,int>& Mapping() const;
        bool MappingLoaded() const;
        
        bool CalibrationCoefficientsLoaded() const;
        const std::map<int,std::vector<double>>& CalibrationCoefficients() const;

        bool TimeshiftCalibrationCoefficientsLoaded() const;
        std::map<std::pair<int,int>,double> TimeshiftCalibrationCoefficients() const;
        inline double GetTimeshiftCoefficient(int detector_id1, int detector_id2) const;

        bool GainShiftsLoaded() const;
        inline double GetGainShift(int detector_id1, uint64_t wr_t) const;


        inline bool IsDetectorAuxilliary(int detector_id) const;



        inline bool IsInsidePromptFlashCut(double timediff, double energy) const{
            if (prompt_flash_cut != nullptr){
                return prompt_flash_cut->IsInside(timediff,energy);
            }else{
                return false;
            }
        }



        int NDetectors() const;
        int NTamexBoards() const;
        int TM_Undelayed() const;
        int TM_Delayed() const;
        int SC41L() const;
        int SC41R() const;
        int FRS_accept() const;
        int bPlast_accept() const;
        int bPlast_free() const;
        std::set<int> ExtraSignals() const;

    private:

        static std::string configuration_file;
        static std::string calibration_file;
        static std::string timeshift_calibration_file;
        static std::string promptflash_cut_file;
        static std::string gain_shifts_file;


        TFatimaTwinpeaksConfiguration();
        void ReadConfiguration();
        void ReadCalibrationCoefficients();
        void ReadTimeshiftCoefficients();
        void ReadPromptFlashCut();
        void ReadGainShifts();

        static TFatimaTwinpeaksConfiguration* instance;
        
        std::map<std::pair<int,int>,int> detector_mapping; // [board_id][channel_id] -> [detector_id]
        std::map<int,std::vector<double>> calibration_coeffs; // key: [detector id] -> vector[a0 - a3] index is coefficient number 0 = offset +++ expects quadratic.
        std::map<std::pair<int,int>,double> timeshift_calibration_coeffs;

        std::set<int> extra_signals;


        TCutG* prompt_flash_cut = nullptr;

        std::map<int, GainShift*> gain_shifts; // key: detector id


        int num_detectors;
        int num_tamex_boards;
        int num_tamex_channels;

        int tm_undelayed = -1;
        int tm_delayed = -1;
        int sc41l_d = -1;
        int sc41r_d = -1;

        int frs_accept = -1;
        int bplast_accept = -1;
        int bplast_free = -1;

        bool detector_map_loaded = 0;
        bool detector_calibrations_loaded = 0;
        bool timeshift_calibration_coeffs_loaded = 0;
        bool gain_shifts_loaded = 0;

};




inline bool TFatimaTwinpeaksConfiguration::IsDetectorAuxilliary(int detector_id) const{
    if (extra_signals.count(detector_id)>0){
        return true;
    }else{
        return false;
    }
};

inline const std::map<int,std::vector<double>>& TFatimaTwinpeaksConfiguration::CalibrationCoefficients() const 
{
    return calibration_coeffs;
}

inline bool TFatimaTwinpeaksConfiguration::CalibrationCoefficientsLoaded() const {
    return detector_calibrations_loaded;
}

inline bool TFatimaTwinpeaksConfiguration::GainShiftsLoaded() const {
    return gain_shifts_loaded;
}


inline std::map<std::pair<int,int>,double> TFatimaTwinpeaksConfiguration::TimeshiftCalibrationCoefficients() const
{
    return timeshift_calibration_coeffs;
}

inline double TFatimaTwinpeaksConfiguration::GetTimeshiftCoefficient(int detector_id1, int detector_id2) const
{
    // where t2 - t1:
    if (!timeshift_calibration_coeffs_loaded || detector_id1 == detector_id2) return 0;
    if (detector_id1 > detector_id2) return - GetTimeshiftCoefficient(detector_id2, detector_id1);

    const auto shift = timeshift_calibration_coeffs.find({detector_id1, detector_id2});
    if (shift != timeshift_calibration_coeffs.end()) return shift->second;

    // No entry for this pair: go through detector 1, if both are known relative to it.
    const auto first = timeshift_calibration_coeffs.find({1, detector_id1});
    const auto second = timeshift_calibration_coeffs.find({1, detector_id2});
    if (first == timeshift_calibration_coeffs.end() || second == timeshift_calibration_coeffs.end()) return 0;
    return second->second - first->second;
}

inline double TFatimaTwinpeaksConfiguration::GetGainShift(int detector_id1, uint64_t wr_t) const
{
    if (IsDetectorAuxilliary(detector_id1)) return 1;
    const auto shift = gain_shifts.find(detector_id1);
    return shift == gain_shifts.end() ? 1 : shift->second->GetGain(wr_t);
}

inline TFatimaTwinpeaksConfiguration const* TFatimaTwinpeaksConfiguration::GetInstance()
{
    if (!instance)
    {
        TFatimaTwinpeaksConfiguration::Create();
    }
    return instance;
}

inline void TFatimaTwinpeaksConfiguration::Create()
{
    delete instance;
    instance = new TFatimaTwinpeaksConfiguration();
}


inline bool TFatimaTwinpeaksConfiguration::TimeshiftCalibrationCoefficientsLoaded() const
{
    return timeshift_calibration_coeffs_loaded;
}


inline const std::map<std::pair<int,int>,int>& TFatimaTwinpeaksConfiguration::Mapping() const
{
  return detector_mapping;
}

inline bool TFatimaTwinpeaksConfiguration::MappingLoaded() const
{
    return detector_map_loaded;
}

inline int TFatimaTwinpeaksConfiguration::NDetectors() const
{
    return num_detectors;
}

inline int TFatimaTwinpeaksConfiguration::NTamexBoards() const
{
    return num_tamex_boards;
}

inline int TFatimaTwinpeaksConfiguration::TM_Undelayed() const
{
    return tm_undelayed;
}

inline int TFatimaTwinpeaksConfiguration::TM_Delayed() const
{
    return tm_delayed;
}

inline int TFatimaTwinpeaksConfiguration::SC41L() const
{
    return sc41l_d;
}

inline int TFatimaTwinpeaksConfiguration::SC41R() const
{
    return sc41r_d;
}

inline int TFatimaTwinpeaksConfiguration::FRS_accept() const
{
    return frs_accept;
}

inline int TFatimaTwinpeaksConfiguration::bPlast_accept() const
{
    return bplast_accept;
}

inline int TFatimaTwinpeaksConfiguration::bPlast_free() const
{
    return bplast_free;
}

inline std::set<int> TFatimaTwinpeaksConfiguration::ExtraSignals() const
{
    return extra_signals;
}

#endif