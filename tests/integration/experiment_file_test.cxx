// Build the experiment_file_test target and run it in the configured c4Root environment.
// Checks that every experiment.yaml can be read, and that it chooses which digitisers the detector readers read.
#undef NDEBUG
#include <cassert>

#include "BB7RawData.h"
#include "BB7Reader.h"
#include "BGOReader.h"
#include "DegasRawData.h"
#include "DegasReader.h"
#include "FairLogger.h"
#include "FairRootManager.h"
#include "FairRunOnline.h"
#include "FatimaRawData.h"
#include "FatimaReader.h"
#include "FimpReader.h"
#include "H10MCPReader.h"
#include "StefanReader.h"
#include "TExperimentConfiguration.h"
#include "TSystem.h"
#include "TamexRawData.h"
#include "bPlastReader.h"
#include "ext_data_struct_info.hh"

extern "C"
{
#include "ext_data_client.h"
#include "ext_h101_bb7vme.h"
#include "ext_h101_bbfebex.h"
#include "ext_h101_degas.h"
#include "ext_h101_degas_traces.h"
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
#include <vector>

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

struct OtherBanks
{
    EXT_STR_h101_bplast_onion_t bplast;
    EXT_STR_h101_bgo_onion_t bgo;
    EXT_STR_h101_mcp_onion_t mcp;
    EXT_STR_h101_stefan_onion_t stefan;
    EXT_STR_h101_fimp_onion_t fimp;
    EXT_STR_h101_degas_onion_t degas;
    EXT_STR_h101_degas_traces_onion_t degastrace;
    EXT_STR_h101_bbfebex_onion_t bbfebex;
    EXT_STR_h101_bb7vme_onion_t bb7vme;
};

// A detector read by TAMEX only: one board with an epoch word and an edge.
template <class Reader, class Bank, class Tamex>
void CheckTamexReader(Bank& bank, std::size_t offset, Tamex& tamex, const char* branch, int procid)
{
    Reader reader(&bank, offset);
    reader.SetOnline(true);
    reader.UseExperimentFile();
    ext_data_struct_info info;
    assert(reader.Init(&info));
    auto& board = tamex[1];
    board.event_size = 5 * 4;
    board.trig = 1;
    board.time_epoch = board.time_coarse = board.time_fine = board.time_channel = board.time_edge = 2;
    board.time_epochv[0] = 0x60000007;
    board.time_epochv[1] = 0;
    board.time_channelv[1] = 3;
    board.time_coarsev[1] = 100;
    board.time_finev[1] = 200;
    board.time_edgev[1] = 1;
    assert(reader.Read());
    const auto* raw = FairRootManager::Instance()->InitObjectAs<const std::vector<TamexRawData>*>(branch);
    assert(raw && raw->size() == 1);
    const auto& output = raw->front();
    assert(output.ProcId() == procid && output.Board() == 1 && output.Words().size() == 2);
    assert(output.Words()[1].epoch == 7 && output.Words()[1].channel == 3 && output.Words()[1].leading);

    Reader calibrating(&bank, offset);
    calibrating.UseExperimentFile();
    calibrating.DoFineTimeCalOnline("unused.root", 1);
    ext_data_struct_info unused;
    assert(!calibrating.Init(&unused)); // not made on this path, so it must not go unnoticed
}

void CheckOtherReaders(const std::string& config)
{
    auto banks = std::make_unique<OtherBanks>();
    auto* manager = FairRootManager::Instance();
    ext_data_struct_info info;

    Config::SetExperimentFile(config + "s181/experiment.yaml");
    CheckTamexReader<bPlastReader>(banks->bplast, offsetof(OtherBanks, bplast), banks->bplast.bplast_tamex, "bPlastRawData", 80);
    CheckTamexReader<BGOReader>(banks->bgo, offsetof(OtherBanks, bgo), banks->bgo.bgo_tamex, "BGORawData", 100);
    {
        BB7Reader both({&banks->bbfebex, offsetof(OtherBanks, bbfebex)}, {&banks->bb7vme, offsetof(OtherBanks, bb7vme)});
        assert(!both.Init(&info)); // two inputs and nothing to choose between them
        both.SetOnline(true);
        both.UseExperimentFile();
        assert(both.Init(&info) && both.Read());
        const auto* raw = manager->InitObjectAs<const BB7VmeRawData*>("BB7VmeRawData");
        assert(raw && raw->procid == 31);
        BB7Reader febex(&banks->bbfebex, offsetof(OtherBanks, bbfebex));
        assert(Error([&] { febex.UseExperimentFile(); }).find("no input") != std::string::npos);
    }

    Config::SetExperimentFile(Write("BB7_First:\n  digitiser: febex\n  procid: 45\nBB7_Second:\n  digitiser: febex\n  procid: 46\n"));
    {
        BB7Reader both({&banks->bbfebex, offsetof(OtherBanks, bbfebex)}, {&banks->bb7vme, offsetof(OtherBanks, bb7vme)});
        both.SetOnline(true);
        both.UseExperimentFile();
        assert(both.Init(&info) && both.Read());
        const auto* raw = manager->InitObjectAs<const BB7FebexRawData*>("BB7FebexRawData");
        assert(raw && raw->first.procid == 45 && raw->second.procid == 46);
    }

    // DEGAS: the same digitiser with or without traces.
    for (const bool traces : {false, true})
    {
        if (traces) Config::SetExperimentFile(Write("DEGAS:\n  digitiser: febex\n  procid: 60\n  traces: true\n"));
        else Config::SetExperimentFile(config + "s100/experiment.yaml");
        banks->degas.degas_ts_subsystem_id = banks->degastrace.degastrace_ts_subsystem_id = 1;
        DegasReader reader({&banks->degas, offsetof(OtherBanks, degas)}, {&banks->degastrace, offsetof(OtherBanks, degastrace)});
        assert(!reader.Init(&info));
        reader.SetOnline(true);
        reader.UseExperimentFile();
        assert(reader.Init(&info));
        assert((banks->degas.degas_ts_subsystem_id == 0) == !traces);
        assert((banks->degastrace.degastrace_ts_subsystem_id == 0) == traces);
        DegasReader wrong({traces ? &banks->degas : nullptr, 0}, {traces ? nullptr : &banks->degastrace, 0});
        assert(Error([&] { wrong.UseExperimentFile(); }).find("no input") != std::string::npos);
    }

    Config::SetExperimentFile(config + "hispec10/experiment.yaml");
    CheckTamexReader<H10MCPReader>(banks->mcp, offsetof(OtherBanks, mcp), banks->mcp.mcp_tamex, "H10MCPRawData", 50);
    StefanReader stefan(&banks->stefan, offsetof(OtherBanks, stefan));
    stefan.UseExperimentFile();
    FimpReader fimp(&banks->fimp, offsetof(OtherBanks, fimp));
    assert(Error([&] { fimp.UseExperimentFile(); }).find("lists no FIMP") != std::string::npos);
    Config::SetExperimentFile(config + "s143/experiment.yaml");
    fimp.UseExperimentFile();
    assert(!Error([&] { stefan.UseExperimentFile(); }).empty());
    Config::SetExperimentFile(Write("STEFAN:\n  digitiser: febex\n  procid: 70\n  traces: true\n"));
    assert(Error([&] { stefan.UseExperimentFile(); }).find("traces") != std::string::npos);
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

    CheckOtherReaders(config);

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
