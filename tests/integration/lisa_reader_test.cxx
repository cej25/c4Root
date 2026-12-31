// Build the lisa_reader_test target and run it in the configured c4Root environment.
// Checks that LisaReader reads made-up LISA data with White Rabbit and with external timestamps,
// that hits without a trace are kept when the experiment file says traces: false,
// that TAMEX pulses become calibrated LaBr and diamond hits, alone or next to FEBEX,
// that hits get the thickness, dE/dx and angle from the mapping and geometry files,
// that the experiment file chooses between them, and that LISA-FRS matching is off without White Rabbit.
#undef NDEBUG
#include <cassert>

#include "EventHeader.h"
#include "FairLogger.h"
#include "FairRootManager.h"
#include "FairRunOnline.h"
#include "FairTask.h"
#include "LisaAna2Cal.h"
#include "LisaAnaData.h"
#include "LisaCalData.h"
#include "LisaData.h"
#include "LisaFastCalData.h"
#include "LisaFastRaw2Cal.h"
#include "LisaFrsCorrelations.h"
#include "LisaFrsCorrelationsOnline.h"
#include "LisaRaw2Ana.h"
#include "LisaReader.h"
#include "TExperimentConfiguration.h"
#include "TClonesArray.h"
#include "TLisaConfiguration.h"
#include "TLisaFastConfiguration.h"
#include "TSystem.h"
#include "TamexRawData.h"
#include "ext_data_struct_info.hh"

extern "C"
{
#include "ext_data_client.h"
}

#include <cmath>
#include <cstddef>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>

using Config = TExperimentConfiguration;

struct Inputs
{
    EXT_STR_h101_lisa_onion_t lisa;
    EXT_STR_h101_lisaext_onion_t lisaext;
    EXT_STR_h101_lisafast_onion_t lisafast;
};

template<class Action>
std::string Error(Action action)
{
    try { action(); }
    catch (const std::runtime_error& error) { return error.what(); }
    return "";
}

std::string Write(const std::string& name, const std::string& text)
{
    const auto path = std::filesystem::temp_directory_path() / name;
    std::ofstream(path) << text;
    return path.string();
}

void UseFile(const std::string& text)
{
    Config::SetExperimentFile(Write("lisa_reader_test.yaml", text));
}

// One value of a zero-suppressed UCESB column: its channel, counted from 1, and the value
#define SET(column, position, channel, value) \
    (board.column = (position) + 1, board.column##I[position] = (channel) + 1, board.column##v[position] = (value))

// Board 3 with channels 4 and 5 fired, the second with a negative energy, pileup and overflow.
// Without firstTrace, channel 4 has no trace and channel 5 has to keep its own.
template<class Data>
void FillBoard(Data& data, bool firstTrace)
{
    auto& board = data.lisa_data[3];
    board = {};
    board.event_trigger_time_hi = 1;
    board.event_trigger_time_lo = 5;
    board.board_num = 3;
    board.num_channels_fired = 2;
    int traces = 0;
    for (int i = 0; i < 2; i++)
    {
        const int channel = 4 + i;
        SET(channel_id, i, channel, channel);
        SET(channel_trigger_time_hi, i, channel, 2);
        SET(channel_trigger_time_lo, i, channel, 7 + i);
        SET(channel_energy, i, channel, 1000 + i + (i ? 1 << 23 : 0));
        SET(pileup, i, channel, i);
        SET(overflow, i, channel, i);
        if (i == 0 && !firstTrace) continue;
        SET(trace_channel_id_traces, traces, channel, channel);
        traces++;
        auto& trace = board.trace_traces[channel];
        trace._ = 3;
        for (int l = 0; l < 3; l++) trace.I[l] = l + 1, trace.v[l] = 100 * channel + l;
    }
}

// Writes TAMEX words: an epoch word before every edge, as the boards do for each channel.
struct TamexWriter
{
    decltype(EXT_STR_h101_lisafast_onion_t::lisafast_tamex[0])& board;
    int words = 0;

    void Word(uint32_t epoch, uint32_t channel, uint32_t coarse, uint32_t fine, uint32_t leading)
    {
        board.time_epochv[words] = epoch;
        board.time_channelv[words] = channel;
        board.time_coarsev[words] = coarse;
        board.time_finev[words] = fine;
        board.time_edgev[words] = leading;
        words++;
        board.time_epoch = board.time_channel = board.time_coarse = board.time_fine = board.time_edge = words;
        board.event_size = (words + 3) * 4;
    }
    void Edge(int channel, uint32_t epoch, int coarse, bool leading, uint32_t fine = 512)
    {
        Word(epoch, 0, 0, 0, 0);
        Word(0, channel, coarse, fine, leading);
    }
    void Pulse(int channel, uint32_t epoch, int start, int length)
    {
        Edge(channel, epoch, start, true);
        Edge(channel, epoch, start + length, false);
    }
};

bool Near(double a, double b) { return std::abs(a - b) < 1e-6; }

void Check(LisaReader& reader, uint64_t time, int id, uint32_t run, const std::function<void(bool)>& fill)
{
    reader.SetOnline(true);
    ext_data_struct_info info;
    assert(reader.Init(&info));
    auto* items = FairRootManager::Instance()->InitObjectAs<std::vector<LisaItem> const*>("LisaData");
    for (const bool firstTrace : {true, false})
    {
        fill(firstTrace);
        assert(reader.Read());
        assert(items && items->size() == 2);
        for (int i = 0; i < 2; i++)
        {
            const auto& item = items->at(i);
            assert(item.Get_wr_t() == time && item.Get_wr_id() == id && item.Get_run_number() == run);
            assert(item.Get_board_id() == 3 && item.Get_board_event_time() == ((1ull << 32) + 5) * 10);
            assert(item.Get_channel_id() == 4 + i && item.Get_channel_id_traces() == 4 + i);
            assert(item.Get_channel_time() == ((2ull << 32) + 7 + i) * 10);
            assert(item.Get_channel_energy() == (i ? -1001 : 1000));
            assert(item.Get_pileup() == i && item.Get_overflow() == i);
            const std::vector<float> trace{400.f + 100 * i, 401.f + 100 * i, 402.f + 100 * i};
            assert(item.Get_trace() == (i || firstTrace ? trace : std::vector<float>{}));
        }
    }
}

int main(int argc, char** argv)
{
    fair::Logger::SetConsoleSeverity("error");
    const char* source = gSystem->Getenv("VMCWORKDIR");
    assert(source);
    const std::string config = std::string(source) + "/config/";
    // One output branch can be registered once per run, so each case runs on its own.
    if (argc < 2)
    {
        for (const char* mode : {"gsi", "external", "gsi-file", "external-file", "traces-on", "traces-off", "tamex", "tamex-febex", "dedx", "dedx-file", "mwd-sign", "faults"})
            assert(gSystem->Exec((std::string("\"") + argv[0] + "\" " + mode).c_str()) == 0);
        std::cout << "All LISA reader checks passed\n";
        return 0;
    }
    const std::string mode = argv[1];
    FairRunOnline run;
    auto inputs = std::make_unique<Inputs>();
    const LisaReader::WhiteRabbitInput whiterabbit{&inputs->lisa, offsetof(Inputs, lisa)};
    const LisaReader::ExternalInput external{&inputs->lisaext, offsetof(Inputs, lisaext)};
    const LisaReader::TamexInput tamex{&inputs->lisafast, offsetof(Inputs, lisafast)};
    const auto fillLisa = [&](bool firstTrace)
    {
        inputs->lisa.lisa_ts_subsystem_id = 0x400;
        for (int i = 0; i < 4; i++) inputs->lisa.lisa_ts_t[i] = 0x1111 * (i + 1);
        FillBoard(inputs->lisa, firstTrace);
    };
    const auto fillLisaext = [&](bool firstTrace)
    {
        inputs->lisaext.lisa_ts_subsystem_id = 0x300;
        inputs->lisaext.lisa_ts_run = 76;
        inputs->lisaext.lisa_ts_t[0] = 9;
        inputs->lisaext.lisa_ts_t[1] = 0xfffffff0;
        FillBoard(inputs->lisaext, firstTrace);
    };
    const uint64_t externalTime = ((9ull << 32) + 0xfffffff0) * 10;

    if (mode == "gsi")
    {
        LisaReader reader(whiterabbit.data, whiterabbit.offset);
        Check(reader, 0x4444333322221111, 0x400, 0, fillLisa);
        assert(TLisaConfiguration::HasWhiteRabbit());
        // Bench data without a White Rabbit time is read too.
        for (auto& word : inputs->lisa.lisa_ts_t) word = 0;
        assert(reader.Read());
        assert(FairRootManager::Instance()->InitObjectAs<std::vector<LisaItem> const*>("LisaData")->size() == 2);
    }
    else if (mode == "external")
    {
        LisaReader reader(external.data, external.offset);
        Check(reader, externalTime, 0x300, 76, fillLisaext);
        assert(!TLisaConfiguration::HasWhiteRabbit());

        LisaFrsCorrelations nearline;
        LisaFrsCorrelationsOnline online;
        for (FairTask* task : {static_cast<FairTask*>(&nearline), static_cast<FairTask*>(&online)})
        {
            task->InitTask();
            assert(!task->IsActive());
            task->FinishEvent();
            task->FinishTask();
        }
    }
    else if (mode == "gsi-file")
    {
        Config::SetExperimentFile(config + "lisa/experiment.yaml");
        LisaReader reader(whiterabbit, external);
        reader.UseExperimentFile();
        Check(reader, 0x4444333322221111, 0x400, 0, fillLisa);
        assert(TLisaConfiguration::HasWhiteRabbit());
    }
    else if (mode == "external-file")
    {
        Config::SetExperimentFile(config + "lisaext/experiment.yaml");
        assert(!TLisaConfiguration::HasWhiteRabbit()); // also when a saved tree is read, without a reader
        LisaReader reader(whiterabbit, external);
        reader.UseExperimentFile();
        Check(reader, externalTime, 0x300, 76, fillLisaext);
        assert(!TLisaConfiguration::HasWhiteRabbit());
    }
    else if (mode == "traces-on" || mode == "traces-off")
    {
        const bool traces = mode == "traces-on";
        UseFile(std::string("LISA:\n  digitiser: febex\n  traces: ") + (traces ? "true\n" : "false\n"));
        TLisaConfiguration::SetMWDParametersFile(config + "lisa/Lisa_MWD_Parameters.txt");
        TLisaConfiguration::SetMappingFile(Write("lisa_reader_test_map.txt", "3 4 1 0 0 A\n3 5 1 1 0 B\n"));
        TLisaConfiguration::SetGMFile(Write("lisa_reader_test_gm.txt", "1 0 0 2 10\n1 1 0 2 10\n"));
        TLisaConfiguration::SetGMFileMWD(Write("lisa_reader_test_gm.txt", "1 0 0 2 10\n1 1 0 2 10\n"));

        auto* manager = FairRootManager::Instance();
        manager->Register("EventHeader.", "", new EventHeader(), false);
        LisaReader reader(whiterabbit.data, whiterabbit.offset);
        reader.SetOnline(true);
        ext_data_struct_info info;
        assert(reader.Init(&info));
        // The tasks delete branches they share, so they are left to the end of the program.
        auto* raw2ana = new LisaRaw2Ana();
        auto* ana2cal = new LisaAna2Cal();
        raw2ana->SetOnline(true);
        ana2cal->SetOnline(true);
        raw2ana->InitTask();
        ana2cal->InitTask();

        fillLisa(false);
        for (auto& trace : inputs->lisa.lisa_data[3].trace_traces) trace._ = 0;
        assert(reader.Read());
        raw2ana->Exec("");
        ana2cal->Exec("");
        auto* items = manager->InitObjectAs<std::vector<LisaCalItem> const*>("LisaCalData");
        assert(items && items->size() == (traces ? 0 : 2)); // MWD leaves out hits without a trace
        for (std::size_t i = 0; i < items->size(); i++)
        {
            const auto& item = items->at(i);
            const float energy = i ? -1001 : 1000;
            assert(item.Get_layer_id() == 1 && item.Get_xposition() == int(i) && item.Get_yposition() == 0);
            assert(item.Get_energy() == energy && item.Get_energy_GM() == 2 * energy + 10);
            assert(item.Get_energy_MWD() == 0 && item.Get_energy_MWD_GM() == 0);
            assert(item.Get_trace_febex().empty());
        }
        for (const char* name : {"lisa_reader_test_map.txt", "lisa_reader_test_gm.txt"})
            std::remove((std::filesystem::temp_directory_path() / name).c_str());
    }
    else if (mode == "tamex")
    {
        Config::SetExperimentFile(config + "lisafast/experiment.yaml");
        assert(!TLisaConfiguration::HasWhiteRabbit());
        // LaBr 1 has a time shift, LaBr 2 no calibration. Board 1 has a diamond detector.
        TLisaFastConfiguration::SetDetectorConfigurationFile(Write("lisa_reader_test_map.txt",
            "[LaBr]\n0 1 1\n0 2 2\n0 3 -1\n[Diamond]\n1 1 2 3 4 500 name serial\n"));
        TLisaFastConfiguration::SetDetectorCoefficientFile(Write("lisa_reader_test_cal.txt", "[LaBr]\n1 10 2 0.5\n[Diamond]\n2 3 4 1 3 0\n"));
        TLisaFastConfiguration::SetDetectorTimeshiftsFile(Write("lisa_reader_test_shift.txt", "1 -1.5\n"));

        LisaReader reader(whiterabbit, external, tamex);
        reader.UseExperimentFile();
        reader.SetOnline(true);
        ext_data_struct_info info;
        assert(reader.Init(&info));
        auto* manager = FairRootManager::Instance();
        const auto* boards = manager->InitObjectAs<std::vector<TamexRawData> const*>("LisaTamexData");
        assert(boards && !manager->InitObjectAs<std::vector<LisaItem> const*>("LisaData"));

        const std::string fineTimes = Write("lisa_reader_test_fine.root", "");
        auto* raw2cal = new LisaFastRaw2Cal();
        raw2cal->SetOnline(true);
        raw2cal->DoFineTimeCalOnline(fineTimes, 1);
        raw2cal->InitTask();
        assert(raw2cal->IsActive());
        auto* hits = static_cast<TClonesArray*>(manager->GetObject("LisaFastCalData"));
        auto event = [&](auto fill)
        {
            raw2cal->FinishEvent();
            inputs->lisafast = {};
            fill();
            assert(reader.Read());
            raw2cal->Exec("");
        };
        const auto hit = [&](int i) { return static_cast<const LisaFastCalData*>(hits->At(i)); };
        auto& data = inputs->lisafast.lisafast_tamex;

        // The first event makes the fine-time calibration: one code only, which is then half a clock step (2.5 ns).
        event([&]
        {
            for (int b = 0; b < 2; b++)
            {
                TamexWriter board{data[b]};
                for (int channel = 1; channel <= 6; channel++) board.Pulse(channel, 100, 10, 10);
            }
        });
        assert(boards->size() == 2 && boards->at(1).ProcId() == 100 && hits->GetEntriesFast() == 0);

        // Epoch 0xffffffe is the last but one before the counter restarts.
        const uint32_t epoch = 0xffffffe;
        event([&]
        {
            TamexWriter first{data[0]}, second{data[1]};
            first.Edge(0, epoch, 5, true);
            first.Pulse(1, epoch, 100, 40);
            first.Pulse(1, epoch, 300, 50);
            first.Pulse(2, epoch, 110, 20);
            first.Pulse(2, epoch, 310, 30);
            first.Pulse(3, epoch, 200, 10); // LaBr 2
            first.Pulse(4, epoch, 210, 60);
            first.Pulse(5, epoch, 200, 10); // mapped to -1
            first.Pulse(6, epoch, 210, 60);
            second.Pulse(1, epoch, 150, 10); // diamond
            second.Pulse(2, epoch, 155, 100);
        });
        assert(hits->GetEntriesFast() == 4);
        const double start = -1.5; // LaBr 1 is the first pulse, moved by its time shift
        assert(hit(0)->Get_detector_type() == 0 && hit(0)->Get_detector_id() == 1 && Near(hit(0)->Get_run_time(), start));
        assert(Near(hit(0)->Get_slow_ToT(), 100) && Near(hit(0)->Get_fast_ToT(), 200) && Near(hit(0)->Get_energy(), 10 + 200 + 5000));
        assert(hit(0)->Get_fast_lead_epoch() == epoch * 10240ll && Near(hit(0)->Get_fast_lead_time(), 500 - 2.5 - 1.5));
        assert(Near(hit(0)->Get_slow_lead_time(), 550 - 2.5));
        assert(hit(1)->Get_detector_type() == 1 && hit(1)->Get_board_id() == 1 && Near(hit(1)->Get_run_time(), 250));
        assert(hit(1)->Get_layer() == 2 && hit(1)->Get_x() == 3 && hit(1)->Get_y() == 4 && Near(hit(1)->Get_energy(), 1 + 3 * 500));
        assert(hit(2)->Get_detector_id() == 2 && Near(hit(2)->Get_run_time(), 500) && Near(hit(2)->Get_energy(), 300));
        assert(hit(3)->Get_detector_id() == 1 && Near(hit(3)->Get_run_time(), 1000 + start) && Near(hit(3)->Get_slow_ToT(), 150));

        // Leading edges without a trailing edge, and edges without a fine time, give no hits.
        event([&]
        {
            TamexWriter board{data[0]};
            board.Edge(1, epoch, 100, true);
            board.Edge(2, epoch, 110, false);
            board.Edge(3, epoch, 100, true, 0x3ff);
            board.Edge(3, epoch, 110, false);
            board.Pulse(4, epoch, 110, 20);
        });
        assert(hits->GetEntriesFast() == 0);

        // A pulse during which the epoch counter restarts, and one after it
        event([&]
        {
            TamexWriter board{data[0]};
            for (int channel : {3, 4})
            {
                board.Edge(channel, 0xfffffff, 2040, true);
                board.Edge(channel, 1, 0, false);
                board.Pulse(channel, 2, 100, 10);
            }
        });
        assert(hits->GetEntriesFast() == 2);
        assert(Near(hit(0)->Get_slow_ToT(), 2 * 10240 - 2040 * 5) && Near(hit(0)->Get_run_time(), 10240 + (2040 - 100) * 5));
        assert(Near(hit(1)->Get_slow_ToT(), 50) && Near(hit(1)->Get_run_time(), 4 * 10240));

        // The saved calibration can be used in the next run. A missing one is an error.
        fair::Logger::SetConsoleSeverity("fatal");
        for (const bool saved : {true, false})
        {
            auto* next = new LisaFastRaw2Cal();
            next->SetOnline(true);
            next->SetInputFileFineTimeHistos(saved ? fineTimes : "/no/such/file.root");
            assert(next->Init() == (saved ? kSUCCESS : kFATAL));
        }
        assert((new LisaFastRaw2Cal())->Init() == kFATAL);
        for (const char* name : {"map.txt", "cal.txt", "shift.txt", "fine.root"})
            std::remove((std::filesystem::temp_directory_path() / (std::string("lisa_reader_test_") + name)).c_str());
    }
    else if (mode == "tamex-febex")
    {
        // FEBEX with White Rabbit and TAMEX in one run
        UseFile("LISA:\n  digitiser: febex\nLISA_FAST:\n  digitiser: tamex\n  procid: 101\n  timestamp: none\n");
        LisaReader reader(whiterabbit, external, tamex);
        reader.UseExperimentFile();
        Check(reader, 0x4444333322221111, 0x400, 0, fillLisa);
        assert(TLisaConfiguration::HasWhiteRabbit());
        TamexWriter{inputs->lisafast.lisafast_tamex[2]}.Pulse(1, 100, 10, 10);
        assert(reader.Read());
        const auto* boards = FairRootManager::Instance()->InitObjectAs<std::vector<TamexRawData> const*>("LisaTamexData");
        assert(boards && boards->size() == 1 && boards->at(0).Board() == 2 && boards->at(0).ProcId() == 101);
    }
    else if (mode == "mwd-sign")
    {
        // A pulse of each polarity: LISA's signals go down
        TLisaConfiguration::SetMWDParametersFile(config + "lisa/Lisa_MWD_Parameters.txt");
        auto* manager = FairRootManager::Instance();
        manager->Register("EventHeader.", "", new EventHeader(), false);
        auto* raw = new std::vector<LisaItem>;
        manager->RegisterAny("LisaData", raw, false);
        auto* raw2ana = new LisaRaw2Ana();
        raw2ana->SetOnline(true);
        raw2ana->InitTask();
        for (int step : {-1000, 1000})
        {
            std::vector<float> trace(500, 8000);
            for (std::size_t i = 240; i < trace.size(); i++) trace[i] += step;
            raw->emplace_back().SetAll(0, 0, 0, 0, 0, 0, 0, 0, 900, 0, trace, {});
        }
        const auto energies = [&]
        {
            raw2ana->Exec("");
            const auto& items = *manager->InitObjectAs<std::vector<LisaAnaItem> const*>("LisaAnaData");
            assert(items.size() == 2);
            return std::pair<float, float>(items[0].Get_channel_energy_MWD(), items[1].Get_channel_energy_MWD());
        };
        const auto [down, up] = energies();
        assert(std::abs(down - 125) < 5 && std::abs(up - 125) < 5); // 8 FEBEX units are 1 mV
        TLisaConfiguration::ReverseMWDSign();
        assert(energies() == std::pair(down, -up));
        TLisaConfiguration::ReverseMWDSign(false);
        assert(energies() == std::pair(down, up));
    }
    else if (mode == "dedx" || mode == "dedx-file")
    {
        // With its own gain matching file, dE/dx does not use the gain-matched MWD energy.
        const bool ownFile = mode == "dedx-file";
        TLisaConfiguration::SetGMFiledEdX(Write("lisa_reader_test_gm_dedx.txt", "# layer x y slope intercept\n1 2 2 3 0.5\n3 1 0 3 0.5\n"));
        TLisaConfiguration::UseGMFiledEdX(ownFile);
        // Three kinds of line in the mapping file. Only layers 1 and 2 are in the geometry file.
        TLisaConfiguration::SetMappingFile(Write("lisa_reader_test_map.txt",
            "0 1 1 2 2 500 Lima 483-02\n0 2 2 0 4 250.5 Asmara 779-01\n0 3 3 1 0 Tokyo\n0 4 4 0 0 200_Dublin remark\n"));
        TLisaConfiguration::SetGeometryFile(Write("lisa_reader_test_geometry.txt", "# layer\n1 200 30 5 2 2\n2 100 90 10 1 1\n"));
        TLisaConfiguration::SetMWDParametersFile(config + "lisa/Lisa_MWD_Parameters.txt");
        TLisaConfiguration::SetGMFile(Write("lisa_reader_test_gm.txt", "1 2 2 1 0\n"));
        TLisaConfiguration::SetGMFileMWD(Write("lisa_reader_test_gm_mwd.txt", "1 2 2 2 10\n3 1 0 2 10\n"));

        auto* manager = FairRootManager::Instance();
        manager->Register("EventHeader.", "", new EventHeader(), false);
        auto* raw = new std::vector<LisaItem>;
        auto* ana = new std::vector<LisaAnaItem>;
        manager->RegisterAny("LisaData", raw, false);
        manager->RegisterAny("LisaAnaData", ana, false);
        auto* ana2cal = new LisaAna2Cal();
        ana2cal->SetOnline(true);
        ana2cal->InitTask();
        for (int channel = 1; channel <= 4; channel++)
            ana->emplace_back().SetAll(0, 0, 0, 0, channel, 0, 0, 0, 900, 1000, channel, {}, {}, {}, {});
        ana2cal->Exec("");
        const auto& items = *manager->InitObjectAs<std::vector<LisaCalItem> const*>("LisaCalData");
        assert(items.size() == 4);
        assert(items[0].Get_city() == "Lima" && items[0].Get_thickness() == 500 && Near(items[0].Get_laboratory_angle(), 30));
        assert(Near(items[0].Get_de_dx(), 2) && Near(items[0].Get_de_dx_GM(), ownFile ? 3 * 2 + 0.5 : 2010 / 500.));
        // One step towards the beam and three steps sideways, at 90 degrees
        const double angle = std::atan2(std::hypot(100, 30), 10) * 180 / M_PI;
        assert(items[1].Get_city() == "Asmara" && items[1].Get_thickness() == 250.5f && Near(items[1].Get_laboratory_angle(), angle));
        assert(std::abs(items[1].Get_de_dx() - 1000 / 250.5) < 1e-5 && items[1].Get_de_dx_GM() == 0); // no gain matching
        assert(items[2].Get_city() == "Tokyo" && items[2].Get_layer_id() == 3 && items[2].Get_xposition() == 1 && items[2].Get_yposition() == 0);
        assert(items[3].Get_city() == "200_Dublin");
        for (int i : {2, 3})
        {
            assert(items[i].Get_thickness() == 0 && items[i].Get_laboratory_angle() == -1);
            assert(items[i].Get_de_dx() == 0 && items[i].Get_de_dx_GM() == 0);
        }
        assert(items[2].Get_energy_MWD_GM() == 2010);
        for (const char* name : {"map", "geometry", "gm", "gm_mwd", "gm_dedx"})
            std::remove((std::filesystem::temp_directory_path() / (std::string("lisa_reader_test_") + name + ".txt")).c_str());
    }
    else
    {
        // Both inputs and no choice made
        fair::Logger::SetConsoleSeverity("fatal");
        LisaReader undecided(whiterabbit, external);
        ext_data_struct_info info;
        assert(!undecided.Init(&info));

        assert(Error([&] { undecided.UseExperimentFile(); }).find("No experiment file") != std::string::npos);
        assert(Error([] { UseFile("LISA:\n  digitiser: febex\n  timestamp: black\n"); }).find("LISA: timestamp must be") != std::string::npos);
        assert(Error([] { UseFile("LISA:\n  digitiser: febex\n  traces: maybe\n"); }).find("LISA") != std::string::npos);
        UseFile("LISA:\n  digitiser: febex\n  timestamp: external\n");
        LisaReader wrongInput(whiterabbit.data, whiterabbit.offset);
        assert(Error([&] { wrongInput.UseExperimentFile(); }).find("no input") != std::string::npos);
        UseFile("LISA:\n  digitiser: tamex\n  timestamp: none\n");
        assert(Error([&] { LisaReader(whiterabbit, external).UseExperimentFile(); }).find("no input") != std::string::npos);
        UseFile("LISA:\n  digitiser: tamex\n");
        LisaReader fast(tamex.data, tamex.offset);
        assert(Error([&] { fast.UseExperimentFile(); }).find("timestamp: none") != std::string::npos);
        UseFile("LISA:\n  digitiser: febex\n  timestamp: none\n");
        assert(Error([&] { LisaReader(whiterabbit, external).UseExperimentFile(); }).find("whiterabbit or external") != std::string::npos);
        UseFile("FATIMA:\n  digitiser: tamex\n");
        assert(TLisaConfiguration::HasWhiteRabbit());
        assert(Error([&] { LisaReader(whiterabbit, external, tamex).UseExperimentFile(); }).find("lists no LISA") != std::string::npos);
        // Without a timestamp line the data has White Rabbit.
        UseFile("LISA:\n  digitiser: febex\n");
        undecided.UseExperimentFile();
        assert(TLisaConfiguration::HasWhiteRabbit());
        std::remove((std::filesystem::temp_directory_path() / "lisa_reader_test.yaml").c_str());
    }
}
