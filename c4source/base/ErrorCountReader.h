#ifndef ErrorCountReader_H
#define ErrorCountReader_H 1

#include "ErrorCounts.h"
#include "c4Reader.h"

/* Gets the number of errors per detector from the unpacker, for ErrorCountSpectra.
 * Needs an unpacker built with 2cesb and started with --error-counts. With any
 * other unpacker there are no counts, and nothing else changes.
 */
class ErrorCountReader : public c4Reader
{
  public:
    ErrorCountReader(EXT_STR_h101_errcnt_t*, size_t);
    virtual ~ErrorCountReader();

    virtual Bool_t Init(ext_data_struct_info*) override;
    virtual Bool_t Read() override;
    virtual void Reset() override {}

    const ErrorCounts* GetCounts() const { return &fCounts; }

  private:
    void FindNames();

    EXT_STR_h101_errcnt_t* fData; //!
    size_t fOffset;               //!
    ext_data_struct_info* fInfo;  //!
    Bool_t fFirst;                //!
    ErrorCounts fCounts;          //!

  public:
    ClassDefOverride(ErrorCountReader, 0);
};

#endif /* ErrorCountReader_H */
