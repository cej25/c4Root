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

#include "TExperimentConfiguration.h"

#include "c4Logger.h"
#include "FairLogger.h"

#include <iostream>
#include <sstream>
#include <string>
#include <set>
#include <stdexcept>

#ifdef HAS_YAML_CPP
#include <yaml-cpp/yaml.h>
#endif

TExperimentConfiguration* TExperimentConfiguration::instance = nullptr;
uint64_t TExperimentConfiguration::exp_start_time = 1.5e19;
uint64_t TExperimentConfiguration::exp_end_time = 1.5e19;
Int_t TExperimentConfiguration::bos_trig = 12;
Int_t TExperimentConfiguration::eos_trig = 13;
std::string TExperimentConfiguration::experiment_file;
std::vector<TExperimentConfiguration::Detector> TExperimentConfiguration::detectors;

void TExperimentConfiguration::SetExperimentFile(const std::string& path)
{
#ifdef HAS_YAML_CPP
    std::vector<Detector> found;
    std::string summary;
    try
    {
        const YAML::Node file = YAML::LoadFile(path);
        if (!file.IsMap()) throw std::runtime_error("expected a list of detectors");
        for (const auto& entry : file)
        {
            const auto name = entry.first.as<std::string>();
            const YAML::Node& item = entry.second;
            if (!item.IsMap()) throw std::runtime_error(name + " has no settings");
            Detector detector;
            detector.name = name;
            try
            {
                if (item["digitiser"]) detector.digitiser = item["digitiser"].as<std::string>();
                if (item["procid"]) detector.procid = item["procid"].as<int>();
                if (item["traces"]) detector.traces = item["traces"].as<bool>();
                if (item["timestamp"]) detector.timestamp = item["timestamp"].as<std::string>();
            }
            catch (const YAML::Exception& error) { throw std::runtime_error(name + ": " + error.what()); }
            if (item["procid"] && (detector.procid < 0 || detector.procid > 0xffff)) throw std::runtime_error(name + ": procid must be between 0 and 65535");
            if (detector.timestamp != "whiterabbit" && detector.timestamp != "external" && detector.timestamp != "none") throw std::runtime_error(name + ": timestamp must be whiterabbit, external or none");
            summary += (summary.empty() ? "" : ", ") + name + (detector.digitiser.empty() ? "" : " (" + detector.digitiser + ")");
            found.push_back(detector);
        }
    }
    catch (const std::exception& error) { throw std::runtime_error("Experiment file " + path + ": " + error.what()); }
    detectors = found;
    experiment_file = path;
    c4LOG(info, "Experiment file " << path << ": " << summary);
#else
    throw std::runtime_error("Can't read " + path + ": c4Root was built without yaml-cpp. Install yaml-cpp and run CMake again.");
#endif
}

const TExperimentConfiguration::Detector* TExperimentConfiguration::FindDetector(const std::string& detector, const std::string& digitiser)
{
    if (!ExperimentFileLoaded()) throw std::runtime_error("No experiment file. Call TExperimentConfiguration::SetExperimentFile() first.");
    for (const auto& entry : detectors)
    {
        if (entry.digitiser == digitiser && (entry.name == detector || entry.name.rfind(detector + "_", 0) == 0)) return &entry;
    }
    return nullptr;
}

const TExperimentConfiguration::Detector& TExperimentConfiguration::RequireDetector(const std::string& detector, const std::string& digitiser)
{
    const auto* entry = FindDetector(detector, digitiser);
    if (!entry) throw std::runtime_error("The experiment file " + experiment_file + " lists no " + detector + " with digitiser " + digitiser);
    if (entry->procid < 0) throw std::runtime_error("The experiment file has no procid for " + entry->name);
    c4LOG(info, "Reading " << entry->name << " from " << digitiser << ", procid " << entry->procid);
    return *entry;
}


TExperimentConfiguration::TExperimentConfiguration()
{
    if(exp_start_time == 1.5e19)
    {
        c4LOG(warn, "Experiment start time not set.");
    }
    if(exp_end_time == 1.5e19)
    {
        c4LOG(warn, "Experiment end time not set.");
    }
}