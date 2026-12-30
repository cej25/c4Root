// Build the experiment_file_test target and run it in the configured c4Root environment.
// Checks that every experiment.yaml can be read, and that it chooses which digitisers FatimaReader reads.
#undef NDEBUG
#include <cassert>

#include "FairLogger.h"
#include "FairRootManager.h"
#include "FairRunOnline.h"
#include "FatimaRawData.h"
#include "FatimaReader.h"
#include "TExperimentConfiguration.h"
#include "TSystem.h"
#include "ext_data_struct_info.hh"

extern "C"
{
#include "ext_data_client.h"
#include "ext_h101_fatima.h"
#include "ext_h101_fatimavme.h"
}

#include <cstddef>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>

using Config = TExperimentConfiguration;

struct Banks
{
    EXT_STR_h101_fatima_onion_t fatima;
    EXT_STR_h101_fatimavme_onion_t fatimavme;
};

template<class Action>
std::string Error(Action action)
{
    try { action(); }
    catch (const std::runtime_error& error) { return error.what(); }
    return "";
}

std::string Write(const std::string& text)
{
    const auto path = std::filesystem::temp_directory_path() / "experiment_file_test.yaml";
    std::ofstream(path) << text;
    return path.string();
}

// Which banks the reader asks UCESB for: an unread bank is not cleared by Init().
void CheckReader(bool tamex, bool vme, int tamexProcid, int vmeProcid)
{
    auto banks = std::make_unique<Banks>();
    banks->fatima.fatima_ts_subsystem_id = banks->fatimavme.fatimavme_ts_subsystem_id = 1;
    FatimaReader reader({&banks->fatima, offsetof(Banks, fatima)}, {&banks->fatimavme, offsetof(Banks, fatimavme)});
    reader.SetOnline(true);
    reader.UseExperimentFile();
    ext_data_struct_info info;
    assert(reader.Init(&info));
    assert((banks->fatima.fatima_ts_subsystem_id == 0) == tamex);
    assert((banks->fatimavme.fatimavme_ts_subsystem_id == 0) == vme);
    if (tamex) assert(Config::FindDetector("FATIMA", "tamex")->procid == tamexProcid);
    if (vme) assert(Config::FindDetector("FATIMA", "vme")->procid == vmeProcid);
}

int main()
{
    fair::Logger::SetConsoleSeverity("error");
    const char* source = gSystem->Getenv("VMCWORKDIR");
    assert(source);
    const std::string config = std::string(source) + "/config/";
    FairRunOnline run;

    FatimaReader early({}, {});
    assert(Error([&] { early.UseExperimentFile(); }).find("No experiment file") != std::string::npos);

    int files = 0;
    for (const auto& folder : std::filesystem::directory_iterator(config))
    {
        const auto path = folder.path() / "experiment.yaml";
        if (std::filesystem::exists(path)) Config::SetExperimentFile(path.string()), ++files;
    }
    assert(files >= 15);

    Config::SetExperimentFile(config + "s181/experiment.yaml");
    CheckReader(true, true, 75, 70);
    Config::SetExperimentFile(config + "s143/experiment.yaml");
    CheckReader(true, false, 80, 0);
    Config::SetExperimentFile(config + "s452/experiment.yaml");
    CheckReader(false, true, 0, 70);
    // The digitiser can also be changed in the FATIMA entry itself.
    Config::SetExperimentFile(Write("FATIMA:\n  procid: 0x47\n  digitiser: vme\n"));
    CheckReader(false, true, 0, 71);

    // An input that the macro leaves out stays out.
    Config::SetExperimentFile(config + "s181/experiment.yaml");
    FatimaReader none({}, {});
    assert(!Error([&] { none.UseExperimentFile(); }).empty());
    // s115 has no FATIMA.
    Config::SetExperimentFile(config + "s115/experiment.yaml");
    assert(!Config::UsesDigitiser("FATIMA", "tamex") && Config::UsesDigitiser("bPlast", "tamex"));
    assert(!Error([&] { CheckReader(false, false, 0, 0); }).empty());

    // Mistakes in the file are reported with the detector, and the last good file stays in use.
    assert(!Error([&] { Config::SetExperimentFile(config + "missing.yaml"); }).empty());
    assert(!Error([&] { Config::SetExperimentFile(Write("just text")); }).empty());
    for (const char* procid : {"seventy", "-1", "70000"})
    {
        const auto error = Error([&] { Config::SetExperimentFile(Write(std::string("FATIMA:\n  digitiser: tamex\n  procid: ") + procid + "\n")); });
        assert(error.find("FATIMA") != std::string::npos);
    }
    assert(Config::UsesDigitiser("bPlast", "tamex"));
    Config::SetExperimentFile(Write("FATIMA:\n  digitiser: tamex\n"));
    assert(Error([&] { CheckReader(true, false, 0, 0); }).find("no procid") != std::string::npos);

    std::remove((std::filesystem::temp_directory_path() / "experiment_file_test.yaml").c_str());
    std::cout << "All experiment file checks passed (" << files << " files read)\n";
}
