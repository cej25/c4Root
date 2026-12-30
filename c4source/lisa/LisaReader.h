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
    #include "ext_h101_lisafast.h"
}

class TClonesArray;
class LisaItem;
class TamexRawData;

class ext_data_struct_info;

// Reads LISA data taken at GSI (White Rabbit timestamps, unpackers such as lisa and shiyan)
// or elsewhere (external timestamps, "Black Rabbit", unpacker lisaext).
// The fast detectors (LaBr and diamond) are read by TAMEX (unpacker lisafast), which has no timestamp of its own.
// FEBEX hits go to the branch LisaData, TAMEX boards to LisaTamexData. Both can be read in one run.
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
        struct TamexInput
        {
            EXT_STR_h101_lisafast_onion* data = nullptr;
            size_t offset = 0;
            uint16_t procid = 100;
        };

        LisaReader(EXT_STR_h101_lisa_onion*, size_t);
        LisaReader(EXT_STR_h101_lisaext_onion*, size_t);
        LisaReader(EXT_STR_h101_lisafast_onion*, size_t);
        // Give all inputs, then call UseExperimentFile() to keep the right ones.
        LisaReader(WhiteRabbitInput, ExternalInput);
        LisaReader(WhiteRabbitInput, ExternalInput, TamexInput);

        virtual ~LisaReader();

        virtual Bool_t Init(ext_data_struct_info*) override;

        virtual Bool_t Read() override;

        // Read the digitisers that the experiment file lists for LISA (TExperimentConfiguration::SetExperimentFile):
        // febex with whiterabbit or external timestamps, tamex, or both.
        void UseExperimentFile();

        void ZeroArrays();
        void ClearVectors();

        virtual void Reset() override;

        void SetOnline(Bool_t option) { fOnline = option; }

    private:
        unsigned fNEvent;

        WhiteRabbitInput fWhiteRabbit; //!
        ExternalInput fExternal; //!
        TamexInput fTamex; //!

        // The FEBEX boards are the same in both formats.
        template <typename Data>
        void ReadBoards(const Data& data, uint64_t time, uint32_t time_id, uint32_t run_number);

        Bool_t fOnline;

        std::vector<LisaItem>* lisaArray;
        std::vector<TamexRawData>* tamexArray; //!

    public:
        ClassDefOverride(LisaReader, 0);
};

#endif
