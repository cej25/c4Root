#ifndef BB7Reader_H
#define BB7Reader_H

#include "c4Reader.h"

#include <cstddef>
#include <cstdint>

struct EXT_STR_h101_bbfebex_onion_t;
struct EXT_STR_h101_bb7vme_onion_t;
class BB7FebexRawData;
class BB7VmeRawData;

class BB7Reader : public c4Reader
{
    public:
        BB7Reader(EXT_STR_h101_bbfebex_onion_t*, std::size_t);
        BB7Reader(EXT_STR_h101_bb7vme_onion_t*, std::size_t);
        struct FebexInput
        {
            EXT_STR_h101_bbfebex_onion_t* bank = nullptr;
            std::size_t offset = 0;
        };
        struct VmeInput
        {
            EXT_STR_h101_bb7vme_onion_t* bank = nullptr;
            std::size_t offset = 0;
        };
        // Give both inputs, then call UseExperimentFile() to keep the right one.
        BB7Reader(FebexInput, VmeInput);
        ~BB7Reader() override;

        Bool_t Init(ext_data_struct_info*) override;
        Bool_t Read() override;
        void Reset() override;

        void SetOnline(Bool_t option) { fOnline = option; }

        // Read FEBEX (entries BB7_First and BB7_Second, digitiser febex) or VME (entry BB7, digitiser v775)
        // and take the procids, as listed in the experiment file (TExperimentConfiguration::SetExperimentFile).
        void UseExperimentFile();

    private:
        void ReadFebex();
        void ReadVme();

        FebexInput fFebex; //! Borrowed UCESB input
        VmeInput fVme; //! Borrowed UCESB input
        std::uint16_t fFirstProcId = 35;
        std::uint16_t fSecondProcId = 36;
        std::uint16_t fVmeProcId = 31;
        Bool_t fOnline = kFALSE;
        BB7FebexRawData* fFebexRaw = nullptr; //! Owned output
        BB7VmeRawData* fVmeRaw = nullptr; //! Owned output

    public:
        ClassDefOverride(BB7Reader, 4);
};

#endif
