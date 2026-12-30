#ifndef LisaReader_H
#define LisaReader_H 

#include "LisaData.h"
#include "c4Reader.h"

#include "TClonesArray.h"
#include <Rtypes.h>
#include <vector>

extern "C"
{
    #include "ext_h101_lisa.h"
    #include "ext_h101_lisaext.h"
}

class TClonesArray;
class LisaItem;

class ext_data_struct_info;

// Reads LISA data taken at GSI (White Rabbit timestamps, unpackers such as lisa and shiyan)
// or elsewhere (external timestamps, "Black Rabbit", unpacker lisaext).
class LisaReader : public c4Reader
{
    public:
        struct WhiteRabbitInput
        {
            EXT_STR_h101_lisa_onion* data = nullptr;
            size_t offset = 0;
        };
        struct ExternalInput
        {
            EXT_STR_h101_lisaext_onion* data = nullptr;
            size_t offset = 0;
        };

        LisaReader(EXT_STR_h101_lisa_onion*, size_t);
        LisaReader(EXT_STR_h101_lisaext_onion*, size_t);
        // Give both inputs, then call UseExperimentFile() to keep the right one.
        LisaReader(WhiteRabbitInput, ExternalInput);

        virtual ~LisaReader();

        virtual Bool_t Init(ext_data_struct_info*) override;

        virtual Bool_t Read() override;

        // Read the timestamps that the LISA entry of the experiment file gives
        // (TExperimentConfiguration::SetExperimentFile), whiterabbit or external.
        void UseExperimentFile();

        void ZeroArrays();
        void ClearVectors();

        virtual void Reset() override;

        void SetOnline(Bool_t option) { fOnline = option; }

    private:
        unsigned fNEvent;

        WhiteRabbitInput fWhiteRabbit; //!
        ExternalInput fExternal; //!

        // The FEBEX boards are the same in both formats.
        template <typename Data>
        void ReadBoards(const Data& data, uint64_t time, uint32_t time_id, uint32_t run_number);

        Bool_t fOnline;

        int NBoards = 10;       //Max number of board over which loop to define real NBoards
        // 125 diamonds in 5x5 layers. 2 Boards per each layer (+ spare channels). Total of 10 boards.

        
        float energy;

        std::vector<LisaItem>* lisaArray;


    public:
        ClassDefOverride(LisaReader, 0);
};

#endif
