#ifndef FrsReader_H
#define FrsReader_H

#include "FrsData.h"
#include "c4Reader.h"
#include <Rtypes.h>
#include <vector>
#include "EventHeader.h"

extern "C"
{
    #include "ext_h101_frs.h"
}

class TClonesArray;

struct EXT_STR_h101_frs_t;
typedef struct EXT_STR_h101_frs_t EXT_STR_h101_frs;
typedef struct EXT_STR_h101_frs_onion_t EXT_STR_h101_frs_onion;
class ext_data_struct_info;

class FrsReader : public c4Reader
{
    public:
        FrsReader(EXT_STR_h101_frs_onion*, size_t);

        virtual ~FrsReader();

        virtual Bool_t Init(ext_data_struct_info*) override;

        virtual Bool_t Read() override;

        void ScalerReader();
        void ScintillatorReader();
        void MusicReader();
        void TpcReader();

        virtual void Reset() override;

        void SetOnline(Bool_t option) { fOnline = option; }
        void UseS100Layout() { fRawLayout = RawLayout::S100; }
        void UseS181Layout() { fRawLayout = RawLayout::S181; }

        // Store nothing for events without any FRS data. The FRS tasks then have nothing to do in them, which saves much time
        // when most events have no ion. By default every such event gets empty data, which is then analysed as if it were
        // an ion with all its signals at zero. So this also removes those entries from the FRS spectra and trees.
        // With the S2 position from SC21 or SC22 (x_s2_select in the setup file), also call FrsCal2Hit::UseCorrectedIds().
        // Otherwise some positions are read from unset memory, and that can change with this option.
        void SkipEmptyEvents() { fSkipEmptyEvents = true; }

    private:

        enum class RawLayout { Full, S100, S181 };

        bool HasData() const;

        unsigned int fNEvent;
        
        EXT_STR_h101_frs_onion* fData;

        size_t fOffset;

        Bool_t fOnline;
        bool fSkipEmptyEvents = false;
        RawLayout fRawLayout = RawLayout::Full; //! Select the UCESB RAW fields and capacities

        EventHeader* header;

        // Arrays
        std::vector<FrsTpatItem>* tpatArray;
        std::vector<FrsScalerItem>* scalerArray;
        std::vector<FrsSciItem>* sciArray;
        std::vector<FrsMusicItem>* musicArray;
        std::vector<FrsTpcItem>* tpcArray;
        
        // Dummies
        bool spill_flag = false;

        // should probably just make all of these 32
        uint32_t sciDE[32]; // ~18 -> 2025
        uint32_t sciDT[32]; // ~19 -> 2025
        std::vector<int32_t> sciMHTDC[32]; // ~24 -> 2025

        uint32_t musicE[5][8]; // 5 as of 2025
        uint32_t musicT[5][8];

        uint32_t adcData[7][8];
        std::vector<uint32_t> tdcData[128];
        
    
    public:
        ClassDefOverride(FrsReader, 1);
};

#endif