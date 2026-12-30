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

#include "FairLogger.h"
#include "FairRootManager.h"

#include "FebexRawData.h"
#include "FebexReader.h"
#include "LisaReader.h"
#include "TExperimentConfiguration.h"
#include "TLisaConfiguration.h"
#include "TamexRawData.h"
#include "TamexReader.h"
#include "c4Logger.h"
#include "TVector.h"

#include <stdexcept>

#include "ext_data_struct_info.hh"

// This is the adjustment to use TVectors instead of std::vector
//This was to try to read vectors of vectors form external macro without sourcing c4. It does not work.
//template <typename T>
//using StdVector = std::vector<T>;

#define TRACE_SIZE 3000 // used for the trace_x vector

extern "C"
{
    #include "ext_data_client.h"
    #include "ext_h101_lisa.h"
    #include "ext_h101_lisaext.h"
    #include "ext_h101_lisafast.h"
}

namespace
{
struct FebexBoard
{
    FebexRawData summary;
    uint32_t reportedHits = 0;
    std::vector<std::vector<uint16_t>> traces; // one per summary hit
};

struct FebexEvent
{
    uint64_t wrTimestamp = 0;
    uint16_t wrId = 0;
    uint16_t procid = 0;
    std::vector<FebexBoard> boards;
};
}

LisaReader::LisaReader(EXT_STR_h101_lisa_onion* data, size_t offset)
    : LisaReader(WhiteRabbitInput{data, offset}, ExternalInput{})
{
}

LisaReader::LisaReader(EXT_STR_h101_lisaext_onion* data, size_t offset)
    : LisaReader(WhiteRabbitInput{}, ExternalInput{data, offset})
{
}

LisaReader::LisaReader(EXT_STR_h101_lisafast_onion* data, size_t offset)
    : LisaReader(WhiteRabbitInput{}, ExternalInput{}, TamexInput{data, offset})
{
}

LisaReader::LisaReader(WhiteRabbitInput whiterabbit, ExternalInput external)
    : LisaReader(whiterabbit, external, TamexInput{})
{
}

LisaReader::LisaReader(WhiteRabbitInput whiterabbit, ExternalInput external, TamexInput tamex)
    : c4Reader("LisaReader")
    , fNEvent(0)
    , fWhiteRabbit(whiterabbit)
    , fExternal(external)
    , fTamex(tamex)
    , fOnline(kFALSE)
    , lisaArray(new std::vector<LisaItem>)
    , tamexArray(new std::vector<TamexRawData>)
{
    // Tells the LISA-FRS tasks that there is no White Rabbit to match with.
    TLisaConfiguration::SetExternalTimestamps(!fWhiteRabbit.data && (fExternal.data || fTamex.data));
}

void LisaReader::UseExperimentFile()
{
    const auto* febex = TExperimentConfiguration::FindDetector("LISA", "febex");
    const auto* tamex = TExperimentConfiguration::FindDetector("LISA", "tamex");
    if (!febex && !tamex) throw std::runtime_error("The experiment file lists no LISA with digitiser febex or tamex");

    const bool external = febex && febex->timestamp == "external";
    if (!febex || external) fWhiteRabbit.data = nullptr;
    if (!external) fExternal.data = nullptr;
    if (!tamex) fTamex.data = nullptr;

    if (febex)
    {
        if (febex->timestamp == "none") throw std::runtime_error(febex->name + ": LISA's FEBEX data has whiterabbit or external timestamps");
        if (!fWhiteRabbit.data && !fExternal.data)
            throw std::runtime_error(std::string("The experiment file gives LISA ") + (external ? "external" : "White Rabbit") + " timestamps, but this macro has no input for them");
        c4LOG(info, "Reading " << febex->name << " from FEBEX with " << (external ? "external" : "White Rabbit") << " timestamps");
    }
    if (tamex)
    {
        if (!fTamex.data) throw std::runtime_error("The experiment file lists LISA with digitiser tamex, but this macro has no input for it");
        // The lisafast unpacker reads no timestamp, so it must not look as if there is one.
        if (tamex->timestamp != "none") throw std::runtime_error(tamex->name + ": LISA's TAMEX data is read without timestamps. Set timestamp: none");
        if (tamex->procid >= 0) fTamex.procid = tamex->procid;
        c4LOG(info, "Reading " << tamex->name << " from TAMEX, procid " << fTamex.procid);
    }
    TLisaConfiguration::SetExternalTimestamps(!fWhiteRabbit.data);
}

LisaReader::~LisaReader() 
{

}

Bool_t LisaReader::Init(ext_data_struct_info* a_struct_info)
{
    c4LOG(info, "");

    const bool febex = fWhiteRabbit.data || fExternal.data;
    if ((fWhiteRabbit.data && fExternal.data) || (!febex && !fTamex.data))
    {
        c4LOG(error, "Give LisaReader one FEBEX input, a TAMEX input or both, or call UseExperimentFile() to choose between them");
        return kFALSE;
    }

    Int_t ok = 1;
    if (fWhiteRabbit.data) EXT_STR_h101_lisa_ITEMS_INFO(ok, *a_struct_info, fWhiteRabbit.offset, EXT_STR_h101_lisa, 0)
    else if (fExternal.data) EXT_STR_h101_lisaext_ITEMS_INFO(ok, *a_struct_info, fExternal.offset, EXT_STR_h101_lisaext, 0)

    Int_t tamex_ok = 1;
    if (fTamex.data) EXT_STR_h101_lisafast_ITEMS_INFO(tamex_ok, *a_struct_info, fTamex.offset, EXT_STR_h101_lisafast, 0);

    if (!ok || !tamex_ok)
    {
        c4LOG(error, "Failed to setup structure information");
        return kFALSE;
    }

    // register output arrays in a tree
    if (febex) FairRootManager::Instance()->RegisterAny("LisaData", lisaArray, !fOnline);
    if (fTamex.data) FairRootManager::Instance()->RegisterAny("LisaTamexData", tamexArray, !fOnline);
    lisaArray->clear();
    tamexArray->clear();

    if (fWhiteRabbit.data) memset(fWhiteRabbit.data, 0, sizeof *fWhiteRabbit.data);
    if (fExternal.data) memset(fExternal.data, 0, sizeof *fExternal.data);
    if (fTamex.data) memset(fTamex.data, 0, sizeof *fTamex.data);

    return kTRUE;
}

Bool_t LisaReader::Read()
{
    lisaArray->clear();
    tamexArray->clear();
    // Reading is done in here on a per-event basis!

    if (fWhiteRabbit.data)
    {
        const auto& data = *fWhiteRabbit.data;
        //::::::::::::::White Rabbit::::::::::::::
        //WR time stamp
        const uint64_t wr_time = ((uint64_t)data.lisa_ts_t[3] << 48) + ((uint64_t)data.lisa_ts_t[2] << 32)
                               + ((uint64_t)data.lisa_ts_t[1] << 16) + (uint64_t)data.lisa_ts_t[0];

        //WR ID. It is 700 for lisa (= 1792 in decimal). From May 13 WR = 1200 for LISA
        ReadBoards(data, wr_time, data.lisa_ts_subsystem_id, 0);
    }
    else if (fExternal.data)
    {
        const auto& data = *fExternal.data;
        //::::::::::::::Black Rabbit::::::::::::::
        // The KINPEX firmware used outside GSI counts in units of 10 ns. It is kept in ns.
        const uint64_t br_time = (((uint64_t)data.lisa_ts_t[0] << 32) + (uint64_t)data.lisa_ts_t[1]) * 10;

        ReadBoards(data, br_time, data.lisa_ts_subsystem_id, data.lisa_ts_run);
    }

    if (fTamex.data)
    {
        static const std::string detector = "LISA";
        tamex::ReadBoards(fTamex.data->lisafast_tamex, fTamex.procid, detector, 0, 0,
                          [&]() -> TamexRawData& { return tamexArray->emplace_back(); });
    }

    return kTRUE;
}

template <typename Data>
void LisaReader::ReadBoards(const Data& data, uint64_t time, uint32_t time_id, uint32_t run_number)
{
    const int trace_size = TRACE_SIZE;

    std::vector<int16_t> trace_x(trace_size);
    for (int i = 0; i < trace_size; i++) {
        trace_x[i] = i;
    }
    
    // Data taken without White Rabbit can have a time of 0, for example on a test bench.
    FebexEvent event;
    event.wrTimestamp = time;
    event.wrId = time_id;
    febex::ReadTraceBoards(data.lisa_data, event, "LISA", false);

    for (const auto& board : event.boards)
    {
        for (size_t i = 0; i < board.summary.hits.size(); i++)
        {
            const auto& hit = board.summary.hits[i];
            const auto& samples = board.traces[i];
            auto & entry = lisaArray->emplace_back();
            //P.S: Febex card has a 100MHz, it samples data every 10 ns (hence the *10 multiplication).
            entry.SetAll(
                time,
                time_id,
                board.summary.card,
                board.summary.eventTicks * 10,
                hit.channel,
                hit.channelTicks * 10,
                hit.pileup,
                hit.overflow,
                hit.signedEnergy,
                hit.channel, // the trace is matched to the hit by channel
                std::vector<float>(samples.begin(), samples.end()),
                trace_x
            );
            entry.SetRunNumber(run_number);
        }
    }
}

// You must clear any arrays and vectors you use or things will get weird
void LisaReader::ZeroArrays()
{ 

}

void LisaReader::ClearVectors()
{

}

void LisaReader::Reset()
{
    ZeroArrays();
    ClearVectors();
}

ClassImp(LisaReader);
