#include "DegasReader.h"

#include "DegasRawData.h"
#include "FebexReader.h"
#include "TExperimentConfiguration.h"

#include "FairRootManager.h"
#include "c4Logger.h"
#include "ext_data_struct_info.hh"

#include <cstring>
#include <stdexcept>
#include <utility>

extern "C"
{
#include "ext_data_client.h"
#include "ext_h101_degas.h"
#include "ext_h101_degas_traces.h"
}

DegasReader::DegasReader(EXT_STR_h101_degas_onion_t* input, std::size_t offset,
                         std::uint16_t procid)
    : DegasReader(SummaryInput{input, offset}, TraceInput{})
{
    fProcId = procid;
}

DegasReader::DegasReader(EXT_STR_h101_degas_traces_onion_t* input, std::size_t offset,
                         std::uint16_t procid)
    : DegasReader(SummaryInput{}, TraceInput{input, offset})
{
    fProcId = procid;
}

DegasReader::DegasReader(SummaryInput summary, TraceInput traces)
    : c4Reader("DegasReader"), fSummary(summary), fTraces(traces),
      fOutput(new DegasRawData)
{
}

void DegasReader::UseExperimentFile()
{
    const auto& detector = TExperimentConfiguration::RequireDetector("DEGAS", "febex");
    if (detector.traces) fSummary.bank = nullptr;
    else fTraces.bank = nullptr;
    if (!fSummary.bank && !fTraces.bank)
        throw std::runtime_error("The experiment file lists " + detector.name + (detector.traces ? " with" : " without")
                                 + " traces, but this macro has no input for that");
    fProcId = detector.procid;
}

DegasReader::~DegasReader()
{
    delete fOutput;
}

Bool_t DegasReader::Init(ext_data_struct_info* info)
{
    auto* manager = FairRootManager::Instance();
    if (!info || !manager || (!fSummary.bank == !fTraces.bank))
    {
        c4LOG(error, "DegasReader requires one FEBEX bank, with or without traces, structure info, and FairRootManager");
        return kFALSE;
    }
    Int_t ok;
    if (fTraces.bank)
    {
        EXT_STR_h101_degas_traces_ITEMS_INFO(ok, *info, fTraces.offset, EXT_STR_h101_degas_traces, 0);
    }
    else
    {
        EXT_STR_h101_degas_ITEMS_INFO(ok, *info, fSummary.offset, EXT_STR_h101_degas, 0);
    }
    if (!ok)
    {
        c4LOG(error, "Failed to register DEGAS FEBEX structure");
        return kFALSE;
    }
    if (fTraces.bank) std::memset(fTraces.bank, 0, sizeof *fTraces.bank);
    else *fSummary.bank = {};

    manager->RegisterAny("DegasRawData", fOutput, !fOnline);
    return kTRUE;
}

namespace
{
struct TraceBoard
{
    FebexRawData summary;
    std::uint32_t reportedHits = 0;
    std::vector<std::vector<UShort_t>> traces;
};

struct TraceCrate
{
    std::uint64_t wrTimestamp;
    std::uint16_t wrId;
    std::uint16_t procid;
    std::vector<TraceBoard> boards;
};

template <typename Board, std::size_t N>
void ReadTraceBank(const Board (&boards)[N], const std::uint32_t (&wrWords)[4],
                   std::uint16_t wrId, std::uint16_t procid, DegasRawData& output)
{
    TraceCrate crate{febex::WhiteRabbitTimestamp(wrWords), wrId, procid, {}};
    febex::ReadTraceBoards<febex::TraceLayout::Nested>(boards, crate, "DEGAS");
    for (auto& board : crate.boards)
    {
        for (std::size_t i = 0; i < board.summary.hits.size(); ++i)
            board.summary.hits[i].trace = std::move(board.traces[i]);
        output.FEBEX.emplace_back(std::move(board.summary));
    }
}
}

Bool_t DegasReader::Read()
{
    if (fTraces.bank)
    {
        const auto& input = *fTraces.bank;
        ReadTraceBank(input.degastrace_data, input.degastrace_ts_t,
            input.degastrace_ts_subsystem_id, fProcId, *fOutput);
        return kTRUE;
    }

    const auto& input = *fSummary.bank;
    if (const auto badSlot = febex::ReadBoards(input.degas_data, input.degas_ts_t,
                                              input.degas_ts_subsystem_id, fProcId,
                                              "DEGAS", fOutput->FEBEX))
    {
        c4LOG(error, "Inconsistent FEBEX hit columns for DEGAS slot " << *badSlot);
        Reset();
        return kFALSE;
    }
    return kTRUE;
}

void DegasReader::Reset()
{
    fOutput->FEBEX.clear();
}
