#ifndef DEGAS_READER_H
#define DEGAS_READER_H

#include "c4Reader.h"

#include <cstddef>
#include <cstdint>

class DegasRawData;
class ext_data_struct_info;
struct EXT_STR_h101_degas_onion_t;
struct EXT_STR_h101_degas_traces_onion_t;

class DegasReader : public c4Reader
{
public:
    DegasReader(EXT_STR_h101_degas_onion_t* input, std::size_t offset,
                std::uint16_t procid);
    DegasReader(EXT_STR_h101_degas_traces_onion_t* input, std::size_t offset,
                std::uint16_t procid);
    struct SummaryInput
    {
        EXT_STR_h101_degas_onion_t* bank = nullptr;
        std::size_t offset = 0;
    };
    struct TraceInput
    {
        EXT_STR_h101_degas_traces_onion_t* bank = nullptr;
        std::size_t offset = 0;
    };
    // Give both inputs, then call UseExperimentFile() to keep the right one.
    DegasReader(SummaryInput summary, TraceInput traces);
    ~DegasReader() override;

    Bool_t Init(ext_data_struct_info*) override;
    Bool_t Read() override;
    void Reset() override;
    void SetOnline(Bool_t online) { fOnline = online; }

    // Read DEGAS with or without traces and take its procid, as listed in the
    // experiment file (TExperimentConfiguration::SetExperimentFile).
    void UseExperimentFile();

    ClassDefOverride(DegasReader, 0);

private:
    SummaryInput fSummary; //! Borrowed UCESB input
    TraceInput fTraces; //! Borrowed UCESB input
    std::uint16_t fProcId = 0;
    Bool_t fOnline = kFALSE;
    DegasRawData* fOutput; //! Owns detector data
};

#endif
