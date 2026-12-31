#ifndef TExperimentConfiguration_H
#define TExperimentConfiguration_H

#include "c4Logger.h"

#include <string>
#include <vector>

class TExperimentConfiguration
{
    public:
        static TExperimentConfiguration const* GetInstance();
        static void Create();

        //Setter
        static void SetExperimentStart(uint64_t st) { exp_start_time = st; }
        static void SetExperimentEnd(uint64_t et) {exp_end_time = et;}
        static void SetBOSTrig(Int_t bos) { bos_trig = bos; }
        static void SetEOSTrig(Int_t eos) { eos_trig = eos; }

        // The electronics of one detector, as listed in config/<experiment>/experiment.yaml.
        struct Detector
        {
            std::string name;
            std::string digitiser; // e.g. tamex, vme or febex. Empty if not given.
            int procid = -1;       // -1 if not given
            std::string timestamp = "whiterabbit"; // or external (another clock, for data taken without White Rabbit) or none
            bool traces = true; // false if the digitiser sends no traces
        };

        // Read the detectors and their digitisers from an experiment.yaml. Stops with an error if it can't be read.
        static void SetExperimentFile(const std::string& path);
        static bool ExperimentFileLoaded() { return !experiment_file.empty(); }

        // Whether the experiment file lists this detector with this digitiser, e.g. UsesDigitiser("FATIMA", "vme").
        // A detector with two digitisers has two entries, such as FATIMA and FATIMA_VME.
        static bool UsesDigitiser(const std::string& detector, const std::string& digitiser) { return FindDetector(detector, digitiser); }
        // The first such entry, or nullptr
        static const Detector* FindDetector(const std::string& detector, const std::string& digitiser);
        // The same entry, for a reader that needs it. Stops with an error if it, or its procid, is not in the file.
        static const Detector& RequireDetector(const std::string& detector, const std::string& digitiser);

        static uint64_t exp_start_time;
        static uint64_t exp_end_time;
        static Int_t bos_trig; // beginning of spill
        static Int_t eos_trig; // end of spill

    private:
        static std::string filepath;
        static std::string experiment_file;
        static std::vector<Detector> detectors;
        TExperimentConfiguration();
    
        static TExperimentConfiguration* instance;

        // contain list of subsystems used - mainly for WR correlations..

        // stuff
    
};

inline TExperimentConfiguration const* TExperimentConfiguration::GetInstance()
{
    if (!instance)
    {
        TExperimentConfiguration::Create();
    }
    return instance;
}

inline void TExperimentConfiguration::Create()
{
    delete instance;
    instance = new TExperimentConfiguration();
}



#endif
