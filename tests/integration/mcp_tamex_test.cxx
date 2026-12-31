// Build the mcp_tamex_test target and run it in the configured c4Root environment.
// Checks that MCP gives the same calibrated hits through the shared TAMEX reader (UseTamexRawOutput) as without it,
// on made-up events, with real fine time histograms. Also checks that edges of different channels are never paired.
#undef NDEBUG
#include <cassert>

#include "EventHeader.h"
#include "FairLogger.h"
#include "FairRootManager.h"
#include "FairRunOnline.h"
#include "H10MCPRaw2Cal.h"
#include "H10MCPReader.h"
#include "H10MCPTwinpeaksCalData.h"
#include "TClonesArray.h"
#include "TH10MCPConfiguration.h"
#include "TSystem.h"
#include "ext_data_struct_info.hh"

#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <memory>
#include <random>
#include <string>

using Bank = EXT_STR_h101_mcp_onion_t;

// Epoch, edges of increasing channels, and now and then a missing edge, a lost fine time or an empty board.
void Fill(Bank& bank, std::mt19937& random)
{
    const auto upTo = [&](unsigned n) { return static_cast<uint32_t>(random() % n); };
    std::fill_n(reinterpret_cast<char*>(&bank), sizeof bank, 0);
    bank.mcp_ts_subsystem_id = 0x500;
    for (auto& word : bank.mcp_ts_t) word = upTo(0x10000);
    for (auto& board : bank.mcp_tamex)
    {
        if (upTo(10) == 0) continue;
        uint32_t words = 0;
        const auto add = [&](uint32_t epoch, uint32_t channel, uint32_t coarse, uint32_t fine, uint32_t edge) {
            board.time_epochv[words] = epoch;
            board.time_channelv[words] = channel;
            board.time_coarsev[words] = coarse;
            board.time_finev[words] = fine;
            board.time_edgev[words] = edge;
            ++words;
        };
        const auto fine = [&] { return upTo(30) == 0 ? 0x3ffu : upTo(600); };
        const uint32_t epoch = 1 + upTo(1000000);
        add(0x60000000 | epoch, 0, 0, 0, 0);
        if (upTo(20)) add(0, 0, upTo(2048), fine(), 1);
        for (uint32_t channel = 1; channel <= 32; ++channel)
        {
            if (upTo(3) == 0) continue;
            if (upTo(20)) add(0x60000000 | (epoch + upTo(3)), 0, 0, 0, 0);
            const auto hits = 1 + upTo(3);
            for (uint32_t hit = 0; hit < hits; ++hit)
            {
                if (upTo(10)) add(0, channel, upTo(2048), fine(), 1);
                if (upTo(10)) add(0, channel, upTo(2048), fine(), 0);
            }
        }
        board.trig = 1 + upTo(3);
        board.event_size = (words + 3) * 4;
        board.time_epoch = board.time_channel = board.time_coarse = board.time_fine = board.time_edge = words;
    }
}

// Channel 1 loses its trailing edge, and channel 2 its leading edge.
void FillUnpaired(Bank& bank)
{
    std::fill_n(reinterpret_cast<char*>(&bank), sizeof bank, 0);
    auto& board = bank.mcp_tamex[0];
    const uint32_t words = 4;
    board.event_size = (words + 3) * 4;
    board.time_epoch = board.time_channel = board.time_coarse = board.time_fine = board.time_edge = words;
    board.time_epochv[0] = board.time_epochv[2] = 0x60000007;
    for (const uint32_t channel : {1, 2})
    {
        const auto word = 2 * channel - 1;
        board.time_channelv[word] = channel;
        board.time_coarsev[word] = 100 * channel;
        board.time_finev[word] = 200;
        board.time_edgev[word] = channel == 1;
    }
}

int Run(const std::string& config, bool shared)
{
    fair::Logger::SetConsoleSeverity("error");
    const auto fineTimes = config + "/mcp/mcp_fine_time_1105.root";
    TH10MCPConfiguration::SetDetectorConfigurationFile(config + "/mcp/mcp_mapping_1105.txt");
    FairRunOnline run;
    static EventHeader header;
    auto* manager = FairRootManager::Instance();
    manager->Register("EventHeader.", "EventHeader", &header, false);

    auto bank = std::make_unique<Bank>();
    H10MCPReader reader(bank.get(), 0);
    H10MCPRaw2Cal task;
    reader.SetOnline(true);
    task.SetOnline(true);
    if (shared)
    {
        reader.UseTamexRawOutput(50);
        task.UseTamexRawInput(fineTimes);
    }
    else reader.SetInputFileFineTimeHistos(fineTimes);
    ext_data_struct_info info;
    assert(reader.Init(&info) && task.Init() == kSUCCESS);
    auto* cal = static_cast<TClonesArray*>(manager->GetObject("H10MCPTwinpeaksCalData"));
    assert(cal);

    FillUnpaired(*bank);
    assert(reader.Read());
    task.Exec("");
    if (cal->GetEntriesFast() != 0)
    {
        std::cerr << "A trailing edge was paired with a leading edge of another channel" << (shared ? " (shared reader)" : "") << '\n';
        return 1;
    }
    task.FinishEvent();
    reader.Reset();

    std::ofstream output(shared ? "mcp_shared.txt" : "mcp_old.txt");
    output << std::hexfloat;
    std::mt19937 random(1);
    for (int event = 0; event < 20000; ++event)
    {
        Fill(*bank, random);
        assert(reader.Read());
        task.Exec("");
        for (int i = 0; i < cal->GetEntriesFast(); ++i)
        {
            const auto& hit = *static_cast<H10MCPTwinpeaksCalData*>(cal->At(i));
            output << event << ' ' << hit.Get_trigger() << ' ' << hit.Get_board_id() << ' ' << hit.Get_ch_ID() << ' ' << hit.Get_mcp_id() << ' ' << hit.Get_type()
                   << ' ' << hit.Get_number() << ' ' << hit.Get_slow_lead_epoch() << ' ' << hit.Get_slow_lead_time() << ' ' << hit.Get_slow_trail_epoch() << ' ' << hit.Get_slow_trail_time()
                   << ' ' << hit.Get_fast_lead_epoch() << ' ' << hit.Get_fast_lead_time() << ' ' << hit.Get_fast_trail_epoch() << ' ' << hit.Get_fast_trail_time() << ' ' << hit.Get_fast_ToT()
                   << ' ' << hit.Get_slow_ToT() << ' ' << hit.Get_energy() << ' ' << hit.Get_wr_subsystem_id() << ' ' << hit.Get_wr_t() << ' ' << hit.Get_absolute_event_time() << '\n';
        }
        task.FinishEvent();
        reader.Reset();
    }
    return output ? 0 : 1;
}

std::string Read(const char* path)
{
    std::ifstream file(path);
    return {std::istreambuf_iterator<char>(file), {}};
}

int main(int argc, char** argv)
{
    const char* source = gSystem->Getenv("VMCWORKDIR");
    assert(source);
    const std::string config = std::string(source) + "/config/hispec10";
    if (argc > 1) return Run(config, std::string(argv[1]) == "shared");

    // FairRoot allows one run per process.
    for (const char* mode : {" old", " shared"}) assert(std::system((std::string(argv[0]) + mode).c_str()) == 0);
    const auto old = Read("mcp_old.txt");
    assert(old.size() > 1000000);
    assert(old == Read("mcp_shared.txt"));
    std::cout << "MCP: " << std::count(old.begin(), old.end(), '\n') << " calibrated hits are the same with the shared TAMEX reader\n";
}
