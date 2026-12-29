#ifndef TBGOTwinpeaksConfiguration_H
#define TBGOTwinpeaksConfiguration_H

#include <iostream>
#include <map>
#include <string>
#include <vector>
#include <set>


//structs

class TBGOTwinpeaksConfiguration
{
    public:
        static TBGOTwinpeaksConfiguration const* GetInstance();
        static void Create();
        static void SetDetectorConfigurationFile(std::string fp) { configuration_file = fp; }
        //static void SetDetectorCoefficientFile(std::string fp) { calibration_file = fp; }

        const std::map<std::pair<int,int>,std::pair<int,int>>& Mapping() const;
        bool MappingLoaded() const;
        //bool CalibrationCoefficientsLoaded() const;
        //std::map<int,std::vector<double>> CalibrationCoefficients() const;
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

        int Window() const;
        int Offset() const;
        static void SetCoincidenceWindow(int value) { window = value; }
        static void SetCoincidenceOffset(int value) { offset = value; }

    private:

        static std::string configuration_file;
        //static std::string calibration_file;

        TBGOTwinpeaksConfiguration();
        void ReadConfiguration();
        //void ReadCalibrationCoefficients();

        static TBGOTwinpeaksConfiguration* instance;
        
        std::map<std::pair<int,int>,std::pair<int,int>> detector_mapping; // [board_id][channel_id] -> [detector_id][crystal_id]
        //std::map<int,std::vector<double>> calibration_coeffs; // key: [detector id] -> vector[a0 - a3] index is coefficient number 0 = offset +++ expects quadratic.


        std::set<int> extra_signals;

        int num_detectors;
        int num_tamex_boards;
        int num_tamex_channels;

        int tm_undelayed = -1;
        int tm_delayed = -1;
        int sc41l_d = -1;
        int sc41r_d = -1;
        int frs_accept;
        int bplast_accept;
        int bplast_free;

        static int window;
        static int offset;

        bool detector_map_loaded = 0;
        bool detector_calibrations_loaded = 0;
};

/*
inline std::map<int,std::vector<double>> TBGOTwinpeaksConfiguration::CalibrationCoefficients() const 
{
    return calibration_coeffs;
}

inline bool TBGOTwinpeaksConfiguration::CalibrationCoefficientsLoaded() const {
    return detector_calibrations_loaded;
}
*/

inline TBGOTwinpeaksConfiguration const* TBGOTwinpeaksConfiguration::GetInstance()
{
    if (!instance)
    {
        TBGOTwinpeaksConfiguration::Create();
    }
    return instance;
}

inline void TBGOTwinpeaksConfiguration::Create()
{
    delete instance;
    instance = new TBGOTwinpeaksConfiguration();
}

inline const std::map<std::pair<int,int>,std::pair<int,int>>& TBGOTwinpeaksConfiguration::Mapping() const
{
  return detector_mapping;
}

inline bool TBGOTwinpeaksConfiguration::MappingLoaded() const
{
    return detector_map_loaded;
}

inline int TBGOTwinpeaksConfiguration::NDetectors() const
{
    return num_detectors;
}

inline int TBGOTwinpeaksConfiguration::NTamexBoards() const
{
    return num_tamex_boards;
}

inline int TBGOTwinpeaksConfiguration::TM_Undelayed() const
{
    return tm_undelayed;
}

inline int TBGOTwinpeaksConfiguration::TM_Delayed() const
{
    return tm_delayed;
}

inline int TBGOTwinpeaksConfiguration::SC41L() const
{
    return sc41l_d;
}

inline int TBGOTwinpeaksConfiguration::SC41R() const
{
    return sc41r_d;
}

inline int TBGOTwinpeaksConfiguration::FRS_accept() const
{
    return frs_accept;
}

inline int TBGOTwinpeaksConfiguration::bPlast_accept() const
{
    return bplast_accept;
}

inline int TBGOTwinpeaksConfiguration::bPlast_free() const
{
    return bplast_free;
}

inline std::set<int> TBGOTwinpeaksConfiguration::ExtraSignals() const
{
    return extra_signals;
}

inline int TBGOTwinpeaksConfiguration::Window() const
{
    return window;
}

inline int TBGOTwinpeaksConfiguration::Offset() const
{
    return offset;
}

#endif